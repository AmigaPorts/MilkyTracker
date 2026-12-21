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
static ULONG unitMode(FILE *prefs)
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
		if (header[0]==0x41484955 && size>=8)
		{
			AHIUnitPrefs unit = {};
			if (fread(&unit,1,8,prefs)!=8) break;
			if (unit.ahiup_Unit==AHI_DEFAULT_UNIT) return unit.ahiup_AudioMode;
			skip -= 8;
		}
		if (fseek(prefs,skip,SEEK_CUR)) break;
	}
	return AHI_INVALID_ID;
}

static bool separateCard(struct Library *AHIBase)
{
	FILE *prefs = fopen("ENV:Sys/ahi.prefs","rb");
	if (!prefs) return false;
	ULONG mode = unitMode(prefs);
	fclose(prefs);
	if (mode==AHI_INVALID_ID || mode==AHI_DEFAULT_ID) return false;
	char driver[64] = {};
	struct TagItem attrs[] = {
		{AHIDB_BufferLen,sizeof(driver)}, {AHIDB_Driver,(ULONG)driver}, {TAG_DONE,0}
	};
	if (!AHI_GetAudioAttrsA(mode,NULL,attrs) || !driver[0]) return false;
	printf("AHI unit 0 driver %s (mode %08lx)\n",driver,mode);
	for (char &c : driver) c = std::tolower((unsigned char)c);
	return std::strcmp(driver,"paula")!=0;
}

bool AHIOutput::open(bool hybrid)
{
	close();
	port = CreateMsgPort();
	if (!port) return false;
	for (unsigned i=0; i<2; ++i)
	{
		request[i] = reinterpret_cast<AHIRequest *>(CreateIORequest(port,sizeof(AHIRequest)));
		if (!request[i]) { close(); return false; }
	}
	request[0]->ahir_Version = 4;
	if (OpenDevice(AHINAME, AHI_DEFAULT_UNIT, (IORequest *)request[0], 0))
	{
		close();
		return false;
	}
	opened = true;
	if (hybrid && !separateCard((struct Library *)request[0]->ahir_Std.io_Device))
	{
		printf("Hybrid mode requires a non-Paula sound card configured on AHI unit 0.\n");
		close();
		return false;
	}
	*request[1] = *request[0];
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
	next = filled = 0;
}

void AHIOutput::close()
{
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

void AHIOutput::pump(MasterMixer &mixer, MixerProxyMixDown *proxy, bool wait)
{
	if (!opened) return;
	AHIRequest *req = request[next];
	IORequest *io = (IORequest *)req;
	const unsigned count = wait || proxy ? Batch : 1;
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
	if (proxy)
	{
		// Each call also delivers the next 20 ms of Paula register changes.
		// Never mix two such blocks back to back in one vertical blank.
		proxy->setBuffer(MixerProxyMixDown::MixDownBuffer, samples[next]+filled*Frames*2);
		mixer.mixerHandler(NULL,proxy);
		if (++filled<count) return;
		filled=0;
	}
	else
	{
		for (unsigned i=0; i<count; ++i)
			mixer.mixerHandler(samples[next]+i*Frames*2);
	}

	req->ahir_Std.io_Command = CMD_WRITE;
	req->ahir_Std.io_Data = samples[next];
	req->ahir_Std.io_Length = count * Frames * 2 * sizeof(mp_sword);
	req->ahir_Std.io_Offset = 0;
	req->ahir_Frequency = Rate;
	req->ahir_Type = AHIST_S16S;
	req->ahir_Volume = 0x10000;
	req->ahir_Position = 0x8000;
	req->ahir_Link = pending[next^1] ? request[next^1] : NULL;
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
	if (!running || !isMixerActive()) return false;
	// Prime both requests, then wait for the oldest write to complete.
	// A separate WaitTOF here would lose an entire packet on a late frame.
	output.pump(*mixer,NULL,true);
	return true;
}

void AudioDriver_AHI::bufferAudio()
{
	if (running && isMixerActive()) output.pump(*mixer,NULL);
}

mp_sint32 AudioDriver_PaulaAHI::initDevice(mp_sint32, mp_uint32, MasterMixer *owner)
{
	// Open AHI before touching Paula. Unit 0 must be a separate sound card.
	if (!output.open(true)) return MP_DEVICE_ERROR;
	mp_sint32 result = AudioDriver_Amiga::initDevice(AHIOutput::Frames*2,AHIOutput::Rate,owner);
	if (result < 0) { output.close(); return result; }
	delete mixerProxy;
	mixerProxy = new MixerProxyPaulaAHI(this);
	return AHIOutput::Frames*2;
}

mp_sint32 AudioDriver_PaulaAHI::stop()
{
	output.drain();
	return AudioDriver_Amiga::stop();
}

mp_sint32 AudioDriver_PaulaAHI::closeDevice()
{
	output.close();
	return AudioDriver_Amiga::closeDevice();
}

void AudioDriver_PaulaAHI::bufferAudio()
{
	if (irqEnabled && isMixerActive())
		output.pump(*mixer,static_cast<MixerProxyMixDown *>(mixerProxy));
}
