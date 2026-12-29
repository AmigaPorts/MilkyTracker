/*
 * Copyright (c) 2009, The MilkyTracker Team.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * - Redistributions of source code must retain the above copyright notice,
 *   this list of conditions and the following disclaimer.
 * - Redistributions in binary form must reproduce the above copyright
 *   notice, this list of conditions and the following disclaimer in the
 *   documentation and/or other materials provided with the distribution.
 * - Neither the name of the <ORGANIZATION> nor the names of its contributors
 *   may be used to endorse or promote products derived from this software
 *   without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 *
 *  AudioDriver_AHI.cpp
 *  MilkyPlay
 *
 *  Created by Marlon Beijer on 2017-11-18.
 *
 */

#include "AudioDriver_AHI.h"

#include "MasterMixer.h"
#include <clib/alib_protos.h>

#include <proto/ahi.h>
#include <cstdio>
#include <cstring>
#include <cctype>

#ifdef MILKY_AUDIO_TRACE
extern unsigned int PPGetTickCount();
#endif

// ahi.device reads AHIU chunks from ENV:Sys/ahi.prefs when opening a unit.
// Never start direct DMA on top of AHI's Paula output. An unconfigured unit
// can also default to Paula, so hybrid mode requires an explicit card.
static ULONG unitMode(FILE *prefs,ULONG &rate)
{
	ULONG header[3];
	if (fread(header,4,3,prefs)!=3 || header[0]!=0x464f524d || header[2]!=0x50524546)
		return AHI_INVALID_ID;
	ULONG remaining = header[1] >= 4 ? header[1]-4 : 0;
	while (remaining>=8 && fread(header,4,2,prefs)==2)
	{
		ULONG size = header[1];
		if (size>remaining-8 || size>0x7ffffff0) break;
		ULONG skip = size+(size&1);
		if (skip>remaining-8) break;
		remaining -= 8+skip;
		if (header[0]==0x41484955 && size>=12)
		{
			AHIUnitPrefs unit = {};
			if (fread(&unit,1,12,prefs)!=12) break;
			if (unit.ahiup_Unit==AHI_DEFAULT_UNIT) {
				rate=unit.ahiup_Frequency;
				return unit.ahiup_AudioMode;
			}
			skip -= 12;
		}
		if (fseek(prefs,skip,SEEK_CUR)) break;
	}
	return AHI_INVALID_ID;
}

static ULONG separateCard(struct Library *AHIBase,ULONG &rate)
{
	FILE *prefs = fopen("ENV:Sys/ahi.prefs","rb");
	if (!prefs) return false;
	ULONG mode = unitMode(prefs,rate);
	fclose(prefs);
	if (mode==AHI_INVALID_ID || mode==AHI_DEFAULT_ID) return false;
	char driver[64] = {};
	struct TagItem attrs[] = {
		{AHIDB_BufferLen,sizeof(driver)}, {AHIDB_Driver,(ULONG)driver}, {TAG_DONE,0}
	};
	if (!AHI_GetAudioAttrsA(mode,NULL,attrs) || !driver[0]) return false;
	printf("AHI unit 0 driver %s (mode %08lx)\n",driver,mode);
	for (char &c : driver) c = std::tolower((unsigned char)c);
	if (strstr(driver,"paula") || strstr(driver,"arne") || strstr(driver,"saga")) return 0;
	return mode;
}

// AHI calls the hook immediately before mixing a card block. Publish only
// completed buffers. No allocation, I/O requests or song processing here.
ULONG AHIOutput::playBlock(register struct Hook *hook __asm("a0"),register struct AHIAudioCtrl *control __asm("a2"))
{
	AHIOutput *out=static_cast<AHIOutput *>(hook->h_Data);
	struct Library *AHIBase=(struct Library *)out->request[0]->ahir_Std.io_Device;
	if (++out->phase<Slices) return 0;
	out->phase=0;
	int sound=out->ready;
	if (sound<0) ++out->missed;
	AHI_SetSound(0,sound<0?AHI_NOSOUND:sound,0,0,control,AHISF_IMM);
	out->ready=-1;
	Signal((struct Task *)out->port->mp_SigTask,1UL<<out->port->mp_SigBit);
	return 0;
}

bool AHIOutput::openCard()
{
	struct Library *AHIBase=(struct Library *)request[0]->ahir_Std.io_Device;
	ULONG rate=AHI_DEFAULT_FREQ;
	const ULONG mode=separateCard(AHIBase,rate);
	if (!mode) return false;
	player.h_Entry=(HOOKFUNC)playBlock;
	player.h_Data=this;
	TagItem tags[]={{AHIA_AudioID,mode},{AHIA_MixFreq,rate},{AHIA_Channels,1},
		{AHIA_Sounds,2},{AHIA_PlayerFunc,(ULONG)&player},{AHIA_PlayerFreq,(REFRESHRATE*Slices)<<16},
		{AHIA_MinPlayerFreq,(REFRESHRATE*Slices)<<16},{AHIA_MaxPlayerFreq,(REFRESHRATE*Slices)<<16},{TAG_DONE,0}};
	control=AHI_AllocAudioA(tags);
	if (!control) return false;
	for (unsigned i=0;i<2;++i) {
		AHISampleInfo info={AHIST_S16S,samples[i],Frames};
		if (AHI_LoadSound(i,AHIST_DYNAMICSAMPLE,&info,control)!=AHIE_OK) return false;
	}
	AHI_SetVol(0,0x10000,0x8000,control,AHISF_IMM);
	AHI_SetFreq(0,Rate,control,AHISF_IMM);
	return true;
}

bool AHIOutput::playCard(bool play)
{
	if (!control) return false;
	struct Library *AHIBase=(struct Library *)request[0]->ahir_Std.io_Device;
	TagItem tags[]={{AHIC_Play,ULONG(play)},{TAG_DONE,0}};
	if (play) phase=0;
	return AHI_ControlAudioA(control,tags)==AHIE_OK;
}

namespace {
// Unit 0 is shared by the recorder and stereo playback. Both submit
// their requests on the application task. The hybrid card uses AHI_NO_UNIT.
AHIOutput *unitWriter=nullptr;
bool readingUnit=false;
}

bool AHIOutput::suspendForInput()
{
	if (readingUnit || !unitWriter || !unitWriter->opened) return false;
	// On half-duplex AHI devices draining CMD_WRITE does not clear
	// IsPlaying. Release the unit before the recorder retries CMD_READ.
	readingUnit=true;
	unitWriter->drain();
	CloseDevice((IORequest *)unitWriter->request[0]);
	unitWriter->opened=false;
	return true;
}

void AHIOutput::resumeAfterInput()
{
	if (!readingUnit) return;
	readingUnit=false;
	if (unitWriter && !unitWriter->openDevice(AHI_DEFAULT_UNIT))
		printf("Could not reopen AHI unit 0 after recording.\n");
}

bool AHIOutput::openDevice(ULONG unit)
{
	request[0]->ahir_Version=4;
	if (OpenDevice(AHINAME,unit,(IORequest *)request[0],0)) return false;
	*request[1]=*request[0];
	opened=true;
	return true;
}

bool AHIOutput::open(bool hybrid)
{
	close();
	if (!hybrid && (readingUnit || unitWriter)) return false;
	port = CreateMsgPort();
	if (!port) return false;
	for (unsigned i=0; i<2; ++i)
	{
		request[i] = reinterpret_cast<AHIRequest *>(CreateIORequest(port,sizeof(AHIRequest)));
		if (!request[i]) { close(); return false; }
	}
	if (!openDevice(hybrid ? AHI_NO_UNIT : AHI_DEFAULT_UNIT))
	{
		close();
		return false;
	}
	if (hybrid && !openCard())
	{
		printf("Hybrid mode requires a non-Paula sound card configured on AHI unit 0.\n");
		close();
		return false;
	}
	if (!hybrid) {
		// The first CMD_WRITE can spend several PAL frames starting the
		// AHI unit. Complete it before the song and MIDI clocks start.
		std::memset(samples[next],0,Frames*2*sizeof(mp_sword));
		prepareWrite(Frames);
		if (DoIO((IORequest *)request[next])) {
			close();
			return false;
		}
		unitWriter=this;
	}
	return true;
}

void AHIOutput::drain()
{
	for (unsigned i=0; i<2; ++i)
	{
		if (!pending[i]) continue;
		IORequest *io = (IORequest *)request[i];
		if (!CheckIO(io)) AbortIO(io);
		WaitIO(io);
		pending[i] = false;
	}
	if (control) {
		struct Library *AHIBase=(struct Library *)request[0]->ahir_Std.io_Device;
		Disable();
		if (ready>=0) next=ready;
		ready=-1;
		Enable();
		AHI_SetSound(0,AHI_NOSOUND,0,0,control,AHISF_IMM);
	} else next=0;
}

void AHIOutput::close()
{
	if (unitWriter==this) unitWriter=nullptr;
	if (control) {
		struct Library *AHIBase=(struct Library *)request[0]->ahir_Std.io_Device;
		AHI_FreeAudio(control);
		control=NULL;
	}
	drain();
	if (opened) CloseDevice((IORequest *)request[0]);
	opened = false;
	for (auto &req : request)
	{
		if (req) DeleteIORequest((IORequest *)req);
		req = NULL;
	}
	if (port) DeleteMsgPort(port);
	port = NULL;
}

void AHIOutput::prepareWrite(unsigned frames)
{
	AHIRequest *req=request[next];
	req->ahir_Std.io_Command = CMD_WRITE;
	req->ahir_Std.io_Data = samples[next];
	req->ahir_Std.io_Length = frames * 2 * sizeof(mp_sword);
	req->ahir_Std.io_Offset = 0;
	req->ahir_Frequency = Rate;
	req->ahir_Type = AHIST_S16S;
	req->ahir_Volume = 0x10000;
	req->ahir_Position = 0x8000;
	req->ahir_Link = pending[next^1] ? request[next^1] : NULL;
}

void AHIOutput::pump(MasterMixer &mixer, MixerProxyMixDown *proxy, bool wait)
{
	if (!opened) return;
	if (proxy) {
		while (ready>=0) {
			if (!wait) return;
			Wait(1UL<<port->mp_SigBit);
		}
		proxy->setBuffer(MixerProxyMixDown::MixDownBuffer,samples[next]);
		mixer.mixerHandler(NULL,proxy);
		ready=next;
		next^=1;
#ifdef MILKY_AUDIO_TRACE
		static unsigned n=0,last=0;
		if (++n%50==0) {
			unsigned now=PPGetTickCount();
			printf("AHI card %u elapsed %u missed %u DMA %lx\n",n,now-last,missed,ULONG(custom.dmaconr&15));
			last=now;
			fflush(stdout);
		}
#endif
		return;
	}
	AHIRequest *req = request[next];
	IORequest *io = (IORequest *)req;
	const unsigned count = wait ? Batch : 1;
	if (pending[next])
	{
		if (!wait && !CheckIO(io)) return;
		WaitIO(io);
		pending[next] = false;
#ifdef MILKY_AUDIO_TRACE
		static unsigned packets = 0, last = 0, empty = 0;
		const unsigned now = PPGetTickCount();
		if (!packets) last = now;
		if (!pending[next^1] || CheckIO((IORequest *)request[next^1])) ++empty;
		if (++packets % 25 == 0) {
			int peak = 0;
			for (unsigned i=0; i<count*Frames*2; ++i)
				if (abs(samples[next][i])>peak) peak=abs(samples[next][i]);
			printf("AHI packets %u error %d bytes %lu peak %d Paula DMA %lx elapsed %u ms empty %u\n",
			       packets,io->io_Error,req->ahir_Std.io_Actual,peak,ULONG(custom.dmaconr&15),now-last,empty);
			last = now;
			empty = 0;
			fflush(stdout);
		}
#endif
	}
	for (unsigned i=0; i<count; ++i)
		mixer.mixerHandler(samples[next]+i*Frames*2);

	prepareWrite(count*Frames);
	SendIO(io);
	pending[next] = true;
	next ^= 1;
}

mp_sint32 AudioDriver_AHI::initDevice(mp_sint32, mp_uint32, MasterMixer *owner)
{
	if (!output.open()) return MP_DEVICE_ERROR;
	AudioDriverBase::initDevice(AHIOutput::Frames*2,AHIOutput::Rate,owner);
	return AHIOutput::Frames*2;
}

mp_sint32 AudioDriver_AHI::stop()
{
	running = false;
	output.drain();
	return MP_OK;
}

mp_sint32 AudioDriver_AHI::closeDevice()
{
	stop();
	output.close();
	return MP_OK;
}

bool AudioDriver_AHI::serviceAudioFrame()
{
	if (!running || !output.isOpen() || !isMixerActive()) return false;
	// Prime both requests, then wait for the oldest write to complete.
	// A separate WaitTOF here would lose an entire packet on a late frame.
	output.pump(*mixer,NULL,true);
	return true;
}

void AudioDriver_AHI::bufferAudio()
{
	if (running && output.isOpen() && isMixerActive()) output.pump(*mixer,NULL);
}

void HybridDMA::clear()
{
	for (auto &frame : frames) frame.count=0;
	starts=stops=current=0;
	revision=SamplePool::revision;
}

void HybridDMA::apply(Frame &f)
{
	for (unsigned i=0;i<f.count;++i) {
		Voice *v=&f.voices[i];
		const unsigned bit=1u<<i;
		if (f.stops&bit) output.stopSample(v);
		else if (f.starts&bit) output.playSample(v);
		else {
			output.setChannelVolume(v);
			if (v->flags&ChannelMixer::MP_SAMPLE_PLAY) output.setChannelFrequency(v);
		}
	}
	if (f.count) output.tickDone(f.voices,f.count,f.filterOn);
}

void HybridDMA::tickDone(Voice *voices,mp_uint32 count,bool filterOn)
{
	if (revision!=SamplePool::revision) {
		for (auto &f : frames) f.count=0;
		revision=SamplePool::revision;
	}
	Frame &f=frames[current];
	if (delay) apply(f);
	for (unsigned i=0;i<count;++i) {
		Voice &v=f.voices[i], &src=voices[i];
		if (i<f.count && v.sample==src.sample && !(starts&(1u<<i))) src.smppos=v.smppos;
		v.index=i;
		v.flags=src.flags;
		v.sample=src.sample;
		v.smppos=src.smppos;
		v.loopstart=src.loopstart;
		v.loopend=src.loopend;
		v.loopendcopy=src.loopendcopy;
		// Convert the software voice's 16.16 step at 24 kHz to a PAL
		// period. Linear XM slides and frequency envelopes must agree.
		// 24000 / 65536 reduces to 375 / 1024.
		const ULONG hz=src.smpadd>0 ? ((ULONG)src.smpadd*375u+512u)>>10 : 0;
		v.period=hz>1 ? (PAULA_CLK*1024UL+hz/2)/hz : 0;
		v.finalvoll=src.finalvoll/100*level;
		v.finalvolr=src.finalvolr/100*level;
	}
	f.filterOn=filterOn;
	f.count=count;
	f.starts=starts;
	f.stops=stops;
	starts=stops=0;
	if (!delay) apply(f);
	else if (++current==delay) current=0;
}

template<class Hardware>
mp_sint32 AudioDriver_Hybrid<Hardware>::initDevice(mp_sint32, mp_uint32, MasterMixer *owner)
{
	// Reserve the separate card before enabling any DMA channels.
	if (!output.open(true)) return MP_DEVICE_ERROR;
	mp_sint32 result = AudioDriver_Amiga::initDevice(AHIOutput::Frames*2,AHIOutput::Rate,owner);
	if (result < 0) { output.close(); return result; }
	delete this->mixerProxy;
	this->mixerProxy = new MixerProxyHybrid(&dma,this->getChannels());
	return AHIOutput::Frames*2;
}

template<class Hardware>
mp_sint32 AudioDriver_Hybrid<Hardware>::start()
{
	if (!output.playCard(true)) return MP_DEVICE_ERROR;
	mp_sint32 result=AudioDriver_Amiga::start();
	if (result!=MP_OK) output.playCard(false);
	return result;
}

template<class Hardware>
mp_sint32 AudioDriver_Hybrid<Hardware>::stop()
{
	output.playCard(false);
	discardQueuedAudio();
	return AudioDriver_Amiga::stop();
}

template<class Hardware>
mp_sint32 AudioDriver_Hybrid<Hardware>::closeDevice()
{
	output.close();
	return AudioDriver_Amiga::closeDevice();
}

template<class Hardware>
void AudioDriver_Hybrid<Hardware>::bufferAudio()
{
	if (this->irqEnabled && this->isMixerActive())
		output.pump(*this->mixer,static_cast<MixerProxyMixDown *>(this->mixerProxy));
}


template<class Hardware>
bool AudioDriver_Hybrid<Hardware>::serviceAudioFrame()
{
	if (!this->irqEnabled || !this->isMixerActive()) return false;
	output.pump(*this->mixer,static_cast<MixerProxyMixDown *>(this->mixerProxy),true);
	return true;
}

template class AudioDriver_Hybrid<AudioDriver_Paula_ResampleHW>;
template class AudioDriver_Hybrid<AudioDriver_Arne_ResampleHW>;
