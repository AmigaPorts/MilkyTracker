// Self-contained fixtures. No copyrighted modules or Amiga runtime required.
#include "XModule.h"
#include "MEDSongList.h"
#include "XIInstrument.h"
#include "SampleLoaderGeneric.h"
#include "../src/tracker/AuditionChannels.h"
#include "../src/tracker/RecPosProvider.h"
#include "../src/tracker/BlockEditor.h"
#include "../src/tracker/OrderEditor.h"
#include "../src/tracker/PatternEditorTools.h"
#include "../src/tracker/MEDTranspose.h"
#include "../src/tracker/MEDRange.h"
#include "../src/tracker/MEDSampleTools.h"
#include "../src/tracker/MEDRecorder.h"
#include "../src/tracker/MEDLibrary.h"
#include "../src/tracker/MEDStaff.h"
#include "../src/tracker/MEDStaffPrint.h"
#include "../src/tracker/MEDTableEditor.h"
#include "../src/tracker/MEDMessageEditor.h"
#include "../src/tracker/MEDMapEditor.h"
#include "../src/tracker/MEDMappedCell.h"
#include "../src/tracker/MEDPageState.h"
#include "../src/tracker/MEDWaveEditor.h"
#include "../src/tracker/MEDWaveBank.h"
#include "../src/tracker/MEDKeyEditor.h"
#include "../src/tracker/MEDShortcuts.h"
#include "../src/tracker/MEDPalette.h"
#include "../src/tracker/amiga/ClassicPreferences.h"
#include "ChannelMixer.h"
#include "PlayerSTD.h"
#include "MidiStream.h"
#include "../src/tracker/MidiInputFilter.h"
#include "MidiBytes.h"
#include "NoteEvents.h"
#include "../src/tracker/ClassicMeters.h"
#include "PaulaSplit.h"
#include "MixerProxy.h"
#include "ProxyProcessor.h"
#include "MasterMixer.h"
#include "AudioDriver_NULL.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <algorithm>

int testPaulaSplitLoop();

#define CHECK(e) do { if (!(e)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #e); std::exit(1); } } while (0)

namespace {
// Exclusive creation keeps a manual test run from overwriting an existing file.
void reserveOutput(const char *name)
{
	FILE *file = std::fopen(name,"wbx");
	CHECK(file && !std::fclose(file));
}

struct Fixture : std::vector<mp_ubyte>
{
	void word(unsigned off, unsigned n) { at(off) = n>>8; at(off+1) = n; }
	void dword(unsigned off, unsigned n) { word(off,n>>16); word(off+2,n); }

	explicit Fixture(unsigned version) : std::vector<mp_ubyte>(1280)
	{
		auto &b = *this;
		memcpy(data(),"MMD0",4);
		b[3] += version;
		dword(4,size());
		const unsigned song = 64;
		dword(8,song);
		dword(16,864); dword(864,960);
		dword(24,868); dword(868,1200);
		b[song+6] = 64;
		b[song+7] = 0xff;
		word(song+504,1);
		word(song+506,1);
		if (version >= 2)
		{
			dword(song+508,880); dword(880,896);
			dword(song+512,884);
			word(song+520,4); word(song+522,1);
			word(896+40,1);
		}
		word(song+764,125);
		b[song+768] = 0x23;
		b[song+769] = 7;
		if (version>=2) { dword(song+516,888); b[888]=32; }
		else b[song+770]=32;
		b[song+786] = 64; b[song+787] = 1;
		if (version)
		{
			word(960,4);
			b[968] = 1; b[969] = 1; b[970] = 9; b[971] = 7;
		}
		else
		{
			b[960] = 4;
			b[962] = 1; b[963] = 0x19; b[964] = 7;
		}
		dword(1200,16);
		b[1206] = 42;
	}

	int load(XModule &module, unsigned index=0)
	{
		const char *file = "milkyplay-test.med";
		FILE *f = std::fopen(file,"wbx");
		CHECK(f && std::fwrite(data(),1,size(),f) == size());
		CHECK(!std::fclose(f));
		int result = module.loadModule(file,false,index);
		std::remove(file);
		return result;
	}
};

void testMEDCollection(unsigned v)
{
	Fixture b(v);
	b.resize(2560);
	b.dword(4,b.size());
	b[51]=1;
	b.dword(32,1280);
	b.dword(1280,1400);
	b.dword(1280+44,1370); b.dword(1280+48,6);
	memcpy(b.data()+1370,"First",6);
	b.dword(1280+12,1380); b.dword(1280+16,6);
	memcpy(b.data()+1380,"Notes",6);
	memcpy(b.data()+1400,"MCNT",4);
	if (v) b[1403]='0'+v;
	b.dword(1408,1460);
	memcpy(b.data()+1460,b.data()+64,788);
	b.word(1460+764,140);
	b[1460+769]=4;
	if (v<2) {
		b[1460+767]|=64;
		b[1280+38]=b[1280+39]=1;
	}
	// Deliberately omit the duplicate instrument table and smplarr.
	memset(b.data()+1460,0,504);
	b[1460+787]=0;
	b.dword(1416,2250); b.dword(2250,2260);
	memcpy(b.data()+2260,b.data()+960,24);
	b[2260+(v?8:2)]=3;
	b.dword(1432,2300);
	b.dword(2300+44,2400); b.dword(2300+48,7);
	memcpy(b.data()+2400,"Second",7);

	const char *file="milkyplay-collection.med";
	FILE *f=std::fopen(file,"wbx");
	CHECK(f && std::fwrite(b.data(),1,b.size(),f)==b.size() && !std::fclose(f));
	MEDSongList songs(file);
	CHECK(songs.multiple() && songs.labels.size()==2);
	CHECK(songs.labels[0]=="1. First" && songs.labels[1]=="2. Second");
	MEDCollection collection[2];
	for (unsigned i=0; i<2; ++i) CHECK(collection[i].capture(file,i));
	std::remove(file);

	// Siblings must survive the removal of a decompressor's temporary
	// file. Exercise both directions and changes to the shared bank.
	for (unsigned index=0; index<2; ++index) {
		XModule edit,check;
		CHECK(b.load(edit,index)==MP_OK);
		strcpy(edit.header.name,"Edited");
		edit.header.tempo=9;
		edit.phead[0].patternData[0]+=5;
		edit.smp[0].sample[0]=71;
		reserveOutput(file);
		CHECK(edit.saveMEDModule(file,true,false,&collection[index])==MP_OK);
		MEDSongList result(file);
		CHECK(result.labels.size()==2);
		CHECK(result.labels[0]==(index?"1. First":"1. Edited"));
		CHECK(result.labels[1]==(index?"2. Edited":"2. Second"));
		for (unsigned i=0; i<2; ++i) {
			CHECK(check.loadModule(file,false,i)==MP_OK);
			CHECK(check.header.tempo==(i==index?9:i?4:7));
			CHECK(check.header.speed==(i?140:125));
			if (v<2) CHECK(check.header.med.channels==(i?6:4));
			CHECK(check.phead[0].patternData[0]==(v==3?13:37)+2*i+(index==i?5:0));
			CHECK(check.smp[0].sample[0]==71 && check.smp[0].relnote==-1);
			CHECK(check.message && !strcmp(check.message,"Notes"));
		}
		MEDCollection again;
		CHECK(again.capture(file,1-index));
		std::remove(file);
	}

	if (v==3) {
		// Select the middle song. Preserve a named block, highlights,
		// extra effects, command extension and play sequence in both
		// adjacent songs, including shared input offsets.
		Fixture three=b;
		three.resize(4096);
		three.dword(4,three.size());
		three[51]=2;
		three.dword(2300,2600);
		memcpy(three.data()+2600,three.data(),52);
		memcpy(three.data()+2600,"MCN3",4);
		three.dword(2600+32,2700);
		three.dword(964,2800);
		three.dword(2800,2840); three.dword(2840,1);
		three.dword(2804,2850); three.dword(2808,5);
		memcpy(three.data()+2850,"Bass",5);
		three.dword(2812,2860); three.word(2860,1); three.dword(2864,2870);
		three[2870]=9; three[2871]=8;
		three.dword(2816,2880); three.dword(2880,2890);
		three[2890]=77;
		three.dword(928,2900); three.word(2900,0xffff);
		auto capture=[&](MEDCollection &result) {
			FILE *out=std::fopen(file,"wbx");
			CHECK(out && std::fwrite(three.data(),1,three.size(),out)==three.size() && !std::fclose(out));
			bool ok=result.capture(file,1);
			std::remove(file);
			return ok;
		};
		MEDCollection linked;
		CHECK(capture(linked));
		XModule middle,other;
		CHECK(three.load(middle,1)==MP_OK);
		reserveOutput(file);
		CHECK(middle.saveMEDModule(file,true,false,&linked)==MP_OK);
		CHECK(MEDSongList(file).labels.size()==3);
		for (unsigned i : {0u,2u}) {
			CHECK(other.loadModule(file,false,i)==MP_OK);
			CHECK(other.medHighlights[0][0]==1 && other.phead[0].effnum==2);
			CHECK(other.phead[0].patternData[4]==0x1c && other.phead[0].patternData[5]==8);
		}
		{
			XMFile saved(file);
			auto d=[&](unsigned off) {
				mp_ubyte p[4];
				saved.seek(off);
				CHECK(saved.read(p,1,4)==4);
				return (unsigned(p[0])<<24)|(p[1]<<16)|(p[2]<<8)|p[3];
			};
			unsigned second=d(d(32)), third=d(d(second+32));
			CHECK(second && third>second && d(d(third+32))==0);
			CHECK(d(24)==d(second+24) && d(24)==d(third+24));
			for (unsigned head : {0u,third}) {
				unsigned block=d(d(head+16));
				unsigned info=d(block+4);
				CHECK(d(d(info+4))==0x42617373 && d(info+8)==5);
				CHECK(d(d(d(info+16)))==0x4d000000);
				unsigned table=d(d(head+8)+508);
				unsigned commands=d(d(table)+32);
				CHECK(d(commands)>>16==0xffff);
			}
		}
		std::remove(file);
		three.dword(2864,4093);
		CHECK(!capture(linked) && linked.isLinked() && !linked.available());
		CHECK(middle.saveMEDModule(file,true,false,&linked)==MP_UNSUPPORTED && !XMFile::exists(file));
	}

	XModule m;
	CHECK(b.load(m)==MP_OK && m.header.speed==125 && !strcmp(m.header.name,"First"));
	CHECK(b.load(m,1)==MP_OK && m.header.speed==140 && m.header.tempo==4);
	CHECK(!strcmp(m.header.name,"Second") && m.message && !strcmp(m.message,"Notes"));
	CHECK(m.header.smpnum==1 && m.smp[0].relnote==-1 && m.smp[0].sample[0]==42);
	CHECK(m.phead[0].patternData[0]==(v==3?15:39));
	reserveOutput(file);
	CHECK(m.saveMEDModule(file)==MP_OK && !MEDSongList(file).multiple());
	CHECK(m.loadModule(file)==MP_OK && m.header.speed==140 && !strcmp(m.header.name,"Second"));
	std::remove(file);
	CHECK(b.load(m,2)!=MP_OK);
	b[51]=255;
	b.dword(2300,1400);
	CHECK(b.load(m,2)!=MP_OK);
	b.dword(1280,0xfffffff0);
	CHECK(b.load(m,1)!=MP_OK && b.load(m)==MP_OK);
	b.dword(1280,1400);
	b.dword(1432,b.size()-1);
	CHECK(b.load(m,1)!=MP_OK);
}

void testMED(unsigned v)
{
	Fixture b(v);
	XModule m;
	CHECK(b.load(m) == MP_OK);
	CHECK(m.header.ordnum == 1 && m.header.patnum == 1 && m.header.channum == 4);
	CHECK(m.header.trackGain[0]==33);
	CHECK(m.header.speed == 125 && m.header.tempo == 7);
	CHECK(m.header.smpnum == 1 && m.smp[0].relnote == -1 && m.smp[0].sample[0] == 42);
	const mp_ubyte *row = m.phead[0].patternData;
	CHECK(row[0] == (v==3 ? 13 : 37) && row[1]==1 && row[2]==0x1c && row[3]==7);
	const char *output="milkyplay-roundtrip.med";
	reserveOutput(output);
	CHECK(m.saveMEDModule(output)==MP_OK);
	XModule copy;
	CHECK(copy.loadModule(output)==MP_OK && copy.header.trackGain[0]==33);
	CHECK(!memcmp(copy.phead[0].patternData,row,4));
	CHECK(copy.smp[0].getSampleValue(0)==42);
	strcpy(m.instr[0].name,"DH0:Samples/Bass");
	CHECK(m.saveMEDModule(output,true,true)==MP_OK);
	CHECK(!strcmp(m.instr[0].name,"DH0:Samples/Bass"));
	CHECK(copy.loadModule(output)==MP_OK && !strcmp(copy.instr[0].name,"Bass"));
	CHECK(m.saveMEDModule(output)==MP_OK);
	CHECK(copy.loadModule(output)==MP_OK && !strcmp(copy.instr[0].name,"DH0:Samples/Bass"));
	// Reject an unsupported command before touching an existing destination.
	m.phead[0].patternData[2]=0xee;
	CHECK(m.saveMEDModule(output)==MP_UNSUPPORTED);
	CHECK(copy.loadModule(output)==MP_OK && copy.smp[0].getSampleValue(0)==42);
	m.phead[0].patternData[2]=0x1c;
	// Saving between the command and operand keystrokes must not
	// discard an unfinished 0900 command or turn it into a speed.
	m.phead[0].patternData[3]=0;
	CHECK(m.saveMEDModule(output)==MP_OK);
	CHECK(copy.loadModule(output)==MP_OK);
	CHECK(copy.phead[0].patternData[2]==0x1c && !copy.phead[0].patternData[3]);
	m.phead[0].patternData[3]=7;
	std::remove(output);

	// FILES can export both four-channel and extended Titan modules.
	const char *tmm="milkyplay-edit.tmm";
	for (int extended=0;extended<2;++extended) {
		reserveOutput(tmm);
		CHECK(m.saveMagicalModule(tmm,extended!=0)==MP_OK);
		CHECK(copy.loadModule(tmm)==MP_OK && copy.getType()==XModule::ModuleType_TMM);
		CHECK(copy.header.channum==4 && copy.header.ordnum==1);
		CHECK(copy.phead[0].patternData[1]==1 && copy.smp[0].sample);
		// ProTracker silences the first word of non-looping samples.
		CHECK(copy.smp[0].getSampleValue(0)==(extended ? 42 : 0));
		std::remove(tmm);
	}

	// Exercise the XM intermediate used by the editor's openSong path.
	const char *xm="milkyplay-edit.xm";
	reserveOutput(xm);
	CHECK(m.saveExtendedModule(xm)==MP_OK);
	CHECK(copy.loadModule(xm)==MP_OK);
	XModule playback(XModule::Storage::Playback);
	CHECK(!playback.instrumentCapacity() && !playback.sampleCapacity());
	CHECK(playback.loadModule(xm)==MP_OK);
	CHECK(playback.instrumentCapacity()==copy.header.insnum);
	CHECK(playback.sampleCapacity()==copy.header.insnum*16);
	CHECK(playback.header.smpnum==copy.header.smpnum);
	CHECK(playback.smp[0].getSampleValue(0)==copy.smp[0].getSampleValue(0));
	CHECK(copy.instrumentCapacity()==256 && copy.sampleCapacity()==MP_MAXSAMPLES);
	std::remove(xm);
	reserveOutput(output);
	CHECK(copy.saveMEDModule(output)==MP_OK);
	CHECK(copy.loadModule(output)==MP_OK && copy.smp[0].getSampleValue(0)==42);
	std::remove(output);
	b.word(1204,0x70); // 16-bit stereo delta, separate left and right planes
	b.word(1206,1000); b.word(1222,2000);
	CHECK(b.load(m)==MP_OK);
	CHECK(m.smp[0].samplen==8 && m.smp[0].getSampleValue(1)==1500);
	reserveOutput(output);
	CHECK(m.saveMEDModule(output)==MP_OK);
	CHECK(copy.loadModule(output)==MP_OK && copy.smp[0].getSampleValue(1)==1500);
	CHECK(!memcmp(copy.header.sig,"MMD3",4));
	std::remove(output);

	// CLEAR SONG ONLY must leave a genuinely unallocated first block.
	// ModuleEditor uses that null pointer to create its 64-row replacement.
	const auto flags=copy.header.flags;
	const auto sample=copy.smp[0].sample;
	copy.createEmptySong(true,false);
	CHECK(copy.header.flags==flags && copy.header.insnum==1 && copy.header.patnum==0);
	CHECK(copy.header.ordnum==1 && copy.header.ord[0]==0 && copy.header.restart==0);
	CHECK(!copy.phead[0].patternData && !copy.phead[0].medTracks && !copy.phead[0].rows);
	CHECK(copy.smp[0].sample==sample && copy.smp[0].getSampleValue(1)==1500);
	b.resize(1223);
	CHECK(b.load(m)!=MP_OK);
	b.dword(4,b.size());
	CHECK(b.load(m)!=MP_OK);
	b.dword(864,0xfffffffe);
	CHECK(b.load(m)!=MP_OK);
}

void testMEDEditorSlots()
{
	// Reproduce a fresh desktop song after ModuleEditor builds its sample
	// table. Keep the highest MED slot, including its MIDI routing.
	XModule m;
	m.createEmptySong();
	auto &h=m.header;
	h.patnum=1;
	h.trackGain[1]=38;
	h.mainvol=XModule::vol64to255(42);
	h.med.midi[62].channel=4;
	for (unsigned i=0;i<h.insnum;++i) {
		m.instr[i].samp=16;
		for (int n=0;n<96;++n) m.instr[i].snum[n]=i*16;
		for (int n=0;n<16;++n) m.smp[16*i+n].volfade=TXMSample::EditorFadeout;
	}
	TEnvelope env={};
	env.num=2;
	env.loope=1;
	env.env[1][0]=32;
	env.env[0][1]=env.env[1][1]=256;
	CHECK(m.addVolumeEnvelope(env));
	m.smp[63*16].venvnum=1;
	auto &p=m.phead[0];
	p.rows=64; p.channum=h.channum; p.effnum=2;
	p.patternData=new mp_ubyte[p.rows*p.channum*6]();
	p.patternData[0]=49;
	p.patternData[1]=63;
	const char *out="milkyplay-editor-slots.med";
	reserveOutput(out);
	CHECK(m.saveMEDModule(out)==MP_OK);
	CHECK(h.insnum==128 && h.smpnum==2048);
	// Unsupported edits must fail before touching the previous file.
	m.instr[63].name[0]='X';
	CHECK(m.saveMEDModule(out,false)==MP_UNSUPPORTED);
	m.instr[63].name[0]=0;
	m.venvs[0].type=1;
	CHECK(m.saveMEDModule(out)==MP_UNSUPPORTED);
	m.venvs[0].type=0;
	m.smp[h.smpnum-1].name[0]='X';
	CHECK(m.saveMEDModule(out)==MP_UNSUPPORTED);
	m.smp[h.smpnum-1].name[0]=0;
	m.smp[h.smpnum-1].samplen=1;
	CHECK(m.saveMEDModule(out)==MP_UNSUPPORTED);
	m.smp[h.smpnum-1].samplen=0;
	m.instr[64].snum[95]++;
	CHECK(m.saveMEDModule(out)==MP_UNSUPPORTED);
	m.instr[64].snum[95]--;
	p.patternData[1]=64;
	CHECK(m.saveMEDModule(out)==MP_UNSUPPORTED);
	XModule saved;
	CHECK(saved.loadModule(out)==MP_OK);
	CHECK(saved.header.insnum==63 && saved.header.med.midi[62].channel==4 &&
	      saved.header.trackVolume(1)==37 && XModule::vol255to64(saved.header.mainvol)==42);
	CHECK(saved.phead[0].patternData[1]==63);
	std::remove(out);
}

void testMEDTiming()
{
	Fixture b(2);
	// Amorel's Stop! uses 190 BPM and eight rows per beat.
	b.word(64+764,190);
	b[64+768]=0x27;
	b[970]=0x0f; b[971]=0xfd;
	b[974]=0x0f; b[975]=0xfe;
	b[976]=1; b[978]=0x0f; b[979]=0xff;
	XModule m;
	CHECK(b.load(m)==MP_OK && m.header.speed==380);
	CHECK(m.header.flags & XModule::MODULE_MEDTIMING);
	CHECK(m.header.medBPM==190 && m.header.medRowsPerBeat==8 && m.header.tempo==7);
	{
		PlayerSTD player(48000);
		player.setBufferSize(960);
		CHECK(player.startPlaying(&m)==MP_OK);
		player.setTempo(380);
		CHECK(player.isPlaying() && !player.isIdle());
		CHECK(player.getTempo()==380 && player.getSpeed()==7);
		player.stopPlaying();
	}
	auto *row=m.phead[0].patternData;
	CHECK(row[2]==3 && row[3]==255);
	CHECK(row[6]==15 && row[7]==0);
	CHECK(row[8]==XModule::NOTE_CUT);
	b.word(64+764,400);
	CHECK(b.load(m)==MP_OK && m.header.speed==XModule::MED_MAX_BPM);
}

struct Paula : ProxyProcessor
{
	const mp_sbyte *last = nullptr;
	mp_uint32 flags = 0;
	unsigned voices = 0, frames = 0, count = 0;
	void playSample(ChannelMixer::TMixerChannel *c) override
	{
		CHECK(c->index < 16);
		if (!c->index) { last=SamplePool::pcm(c->sample); flags=c->flags; }
		voices |= 1u << c->index;
	}
	bool filter=false;
	void tickDone(ChannelMixer::TMixerChannel *, mp_uint32 channels, bool enabled) override
	{
		filter=enabled;
		count = channels;
		++frames;
	}
};

void testWaveSwitch(XModule &m)
{
	Paula paula;
	MixerProxyHybrid proxy(&paula,4);
	PlayerSTD player(24000);
	player.setBufferSize(480);
	CHECK(player.startPlaying(&m)==MP_OK);
	mp_sword out[960];
	proxy.setBuffer(MixerProxyMixDown::MixDownBuffer,out);
	for (int i=0; i<4; ++i)
	{
		CHECK(proxy.lock(480,8));
		player.mix(&proxy);
		proxy.unlock(NULL);
		// 0E01 starts on wave one. JMP 0 alternates between waves.
		if (!i) { CHECK(!paula.last); continue; }
		const auto *wave=m.medBank->programs[0]->wave(m.smp[0],i&1);
		CHECK(paula.last==wave->sample);
		CHECK(bool(paula.flags & ChannelMixer::MP_SAMPLE_RESTART)==(i==1));
		CHECK(bool(paula.flags & ChannelMixer::MP_SAMPLE_WAVECHANGE)==(i>1 && (wave->type&1)));
	}
	player.stopPlaying();
}

void testMEDNativeEditor()
{
	// An odd number of tracks, four command columns, a gap in one row,
	// notes outside XM's range and an unsequenced block with a line mark.
	Fixture f(3);
	f.resize(14000);
	f.dword(4,f.size());
	f.word(64+520,5);
	f.word(64+504,2);
	f.dword(16,944); f.dword(944,960); f.dword(948,1300);
	f.dword(964,1000); f.dword(1012,1040);
	f.word(1040,3);
	for (int i=0;i<3;++i) f.dword(1044+4*i,1060+16*i);
	f[968]=108;
	f[1060]=12; f[1061]=0x20;
	f[1076]=15; f[1077]=140;
	f[1092]=0x19; f[1093]=1;
	f[972]=1; f[973]=1;
	f[1094]=9; f[1095]=3;
	f.word(1300,1); f.word(1302,2999);
	f.dword(1304,13400); f.dword(13400,13500);
	f.dword(13500+4*93,1<<23);
	XModule m;
	CHECK(f.load(m)==MP_OK);
	CHECK(!m.prepareMEDEditor(4));
	CHECK(m.prepareMEDEditor(32));
	auto &p=m.phead[0];
	CHECK(m.header.channum==5 && p.channum==32 && p.medTracks==4 && p.effnum==4);
	CHECK(m.header.patnum==2 && m.header.ordnum==1 && m.highlighted(1,2999));
	CHECK(m.phead[1].rows==3000 && m.phead[1].medTracks==1 && m.phead[1].effnum==2);
	const auto *cell=p.patternData;
	CHECK(cell[0]==120 && cell[10]==13 && cell[18]==0x1c && cell[19]==3);
	for (unsigned i=20;i<32*10;++i) CHECK(!cell[i]);
	const char *out="milkyplay-pages.med";
	reserveOutput(out);
	XModule saved;
	CHECK(m.saveMEDModule(out)==MP_OK && saved.loadModule(out)==MP_OK);
	std::remove(out);
	CHECK(saved.header.channum==5 && saved.phead[0].effnum==4);
	CHECK(saved.phead[0].channum==4 && !memcmp(saved.phead[0].patternData,cell,40));
	CHECK(saved.phead[1].rows==3000 && saved.highlighted(1,2999));

	const char *xm="milkyplay-pages.xm";
	reserveOutput(xm);
	m.header.ord[0]=1;
	CHECK(m.saveExtendedModule(xm)==MP_UNSUPPORTED);
	m.header.ord[0]=0;
	CHECK(m.saveExtendedModule(xm)==MP_OK);
	std::remove(xm);
	CHECK(!memcmp(cell,saved.phead[0].patternData,40));

	// Whole-cell movement includes all pages. Partial selections leave
	// the hidden columns alone, even at a nonzero selection origin.
	PatternEditorTools tools(&p);
	CHECK(tools.moveSelection({0,0,0},{1,0,7},2,0,true));
	CHECK(!memcmp(cell+20,saved.phead[0].patternData,20));
	for (int i=0;i<20;++i) CHECK(!cell[i]);
	tools.clearSelection({2,0,5},{3,0,2});
	CHECK(cell[20]==120 && !cell[24] && cell[28]==9 && !cell[30] && cell[39]==3);
	mp_ubyte narrow[6]={}, wide[10]={};
	PatternEditorTools::slotCopy(narrow,p.patternData+20,0,7,6,10);
	PatternEditorTools::slotCopy(wide,p.patternData+20,0,7,10,10);
	PatternEditorTools::slotCopy(wide,narrow,0,7,10,6,true);
	CHECK(wide[8]==9 && wide[9]==1);
	PatternEditorTools::slotCopy(wide,narrow,0,7,10,6);
	CHECK(!wide[8] && !wide[9]);

	// There is no room in this row for three extra speed commands
	// per track. XM export must never push them to the next row.
	Fixture dense(3);
	dense.word(962,1);
	dense.dword(964,1000); dense.dword(1012,1040);
	dense.word(1040,3);
	for (int page=0;page<3;++page) {
		dense.dword(1044+4*page,1060+16*page);
		for (int c=0;c<4;++c) {
			dense[970+4*c]=9; dense[971+4*c]=6;
			dense[1060+16*page+2*c]=9;
			dense[1061+16*page+2*c]=page+1;
		}
	}
	CHECK(dense.load(m)==MP_OK && m.prepareMEDEditor(32));
	reserveOutput(xm);
	CHECK(m.saveExtendedModule(xm)==MP_OK && saved.loadModule(xm)==MP_OK);
	std::remove(xm);
	CHECK(saved.phead[0].rows==2 && saved.phead[0].channum==4);
	for (unsigned i=24;i<48;++i) CHECK(!saved.phead[0].patternData[i]);

	// The second instrument is empty. The third maps different octaves
	// to two waveforms. The PCM addresses and all 120 mappings survive.
	Fixture bank(1);
	bank[64+787]=3;
	bank.dword(876,1230); bank.dword(1230,24); bank.word(1234,3);
	bank[1236]=12; bank[1244]=34;
	// Force growth beyond one descriptor per instrument, then promote
	// the song to full editor storage without relocating the PCM.
	XModule playback(XModule::Storage::Playback);
	bank.dword(872,1230);
	CHECK(bank.load(playback)==MP_OK && playback.header.smpnum==5);
	CHECK(playback.instrumentCapacity()==3 && playback.sampleCapacity()>=5);
	CHECK(playback.sampleCapacity()<MP_MAXSAMPLES);
	const auto *wave=playback.smp[4].sample;
	CHECK(wave && wave[0]==34 && playback.smp[0].sample[0]==42);
	{
		// An instrument-only event and a keyboard preview can both
		// refer to an unused slot beyond this song's instrument table.
		playback.phead[0].patternData[0]=0;
		playback.phead[0].patternData[1]=63;
		Paula paula;
		MixerProxyHardwareOut proxy(4,&paula);
		PlayerSTD player(22050,nullptr,4,512);
		CHECK(player.getMixBufferSize()==512 && player.getNumAllocatedChannels()==4);
		CHECK(player.startPlaying(&playback)==MP_OK);
		CHECK(proxy.lock(512,8));
		player.mix(&proxy);
		proxy.unlock(NULL);
		player.playNote(0,49,63);
		player.stopPlaying();
	}
	CHECK(playback.prepareMEDEditor(32));
	CHECK(playback.instrumentCapacity()==256 && playback.sampleCapacity()==MP_MAXSAMPLES);
	CHECK(playback.smp[33].sample==wave && playback.instr[2].snum[0]==33);
	bank.dword(872,0);
	CHECK(bank.load(m)==MP_OK && m.header.smpnum==3);
	const auto *first=m.smp[1].sample, *second=m.smp[2].sample;
	CHECK(m.prepareMEDEditor(32) && m.header.smpnum==48);
	CHECK(!m.smp[1].sample && !m.smp[2].sample && !m.smp[16].sample);
	CHECK(m.smp[32].sample==first && m.smp[33].sample==second);
	CHECK(m.instr[2].snum[0]==33 && m.instr[2].snum[119]==32);
	CHECK(m.instr[1].snum[0]==16 && m.smp[0].sample[0]==42);
	const auto gate=m.smp[0].venvnum, octaves=m.smp[32].venvnum;
	CHECK(gate && octaves && gate!=octaves && octaves==m.smp[33].venvnum);
	CHECK(m.header.volenvnum==m.numVEnvs && !(m.venvs[gate-1].type&1));
	MEDHoldDecay{5,7}.apply(m.venvs[gate-1]);
	CHECK((m.venvs[gate-1].type&1) && !(m.venvs[octaves-1].type&1));
}

void testMMDC()
{
	// Three-byte events can straddle packets and a run can cross rows.
	Fixture packed(0), plain(0);
	packed[3]='C';
	packed[961]=plain[961]=1;
	const mp_ubyte stream[]={0,1,1,0x19,7,0xee,0,2,0,0x10,0xff};
	memcpy(packed.data()+962,stream,sizeof(stream));
	plain[983]=2;
	plain[984]=0x10;
	XModule m, reference;
	CHECK(plain.load(reference)==MP_OK && packed.load(m)==MP_OK);
	CHECK(!memcmp(m.header.sig,"MMDC",4));
	CHECK(m.phead[0].rows==2 && m.phead[0].channum==4);
	CHECK(!memcmp(m.phead[0].patternData,reference.phead[0].patternData,32));
	CHECK(m.smp[0].samplen==16 && m.smp[0].getSampleValue(0)==42);
	CHECK(m.prepareMEDEditor(m.header.channum));
	const char *out="milkyplay-mmdc.med";
	reserveOutput(out);
	CHECK(m.saveMEDModule(out)==MP_OK && m.loadModule(out)==MP_OK);
	CHECK(!memcmp(m.header.sig,"MMD1",4));
	CHECK(!memcmp(m.phead[0].patternData,reference.phead[0].patternData,32));
	std::remove(out);

	// Blocks can be stored in reverse order. A literal may not borrow
	// even one byte from the next block's header.
	Fixture pair(0);
	pair[3]='C';
	pair.word(64+504,2);
	pair.dword(16,880);
	pair.dword(880,974);
	pair.dword(884,960);
	pair[974]=4;
	pair[976]=0xf4;
	pair[962]=0xf4;
	CHECK(pair.load(m)==MP_OK && m.header.patnum==2);
	pair[962]=11;
	CHECK(pair.load(m)!=MP_OK);
	pair[962]=0xf3;
	CHECK(pair.load(m)!=MP_OK);
	pair[962]=0xf4;
	pair.dword(32,896);
	pair.dword(896+44,976);
	pair.dword(896+48,1);
	CHECK(pair.load(m)!=MP_OK); // packet would start inside the title

	// Maximum literal and zero runs, followed by eight more bytes.
	Fixture large(0);
	large[3]='C';
	large[961]=21;
	large[962]=127;
	large[963]=1;
	large[964]=0x10;
	large[1091]=0x80;
	large[1092]=0xf8;
	CHECK(large.load(m)==MP_OK && m.phead[0].rows==22);
	CHECK(m.phead[0].patternData[0]==37 && m.phead[0].patternData[1]==1);
	large[1092]=8; // literal extends beyond the decoded pattern
	CHECK(large.load(m)!=MP_OK);
	large[1092]=0xf9; // final byte missing at end of file
	large[64+787]=0;
	large.dword(24,0);
	large.resize(1093);
	large.dword(4,large.size());
	CHECK(large.load(m)!=MP_OK);
	large[1092]=0xf8;
	CHECK(large.load(m)==MP_OK);

	// MED Packer can count the header in the last sample's length.
	packed.resize(1222);
	packed.dword(4,packed.size());
	packed.dword(1200,22);
	CHECK(packed.load(m)==MP_OK && m.smp[0].samplen==16);
	packed.dword(1200,23);
	CHECK(packed.load(m)!=MP_OK);
	packed.dword(1200,22);
	packed.word(1204,0x10);
	CHECK(packed.load(m)!=MP_OK);
	packed.word(1204,0);
	packed[3]='0';
	CHECK(packed.load(m)!=MP_OK);
}

void testMEDVolumes()
{
	for (unsigned version=0;version<=3;++version) {
		Fixture b(version);
		b[64+786]=37;
		if (version<2) b[64+785]=54; // Track 15, unused by this four-track block
		XModule m;
		CHECK(b.load(m)==MP_OK);
		CHECK(m.prepareMEDEditor(m.header.channum));
		CHECK(m.header.mainvol==XModule::vol64to255(37));
		CHECK(m.header.trackVolume(0)==32 && m.header.trackVolume(1)==0);
		CHECK(m.header.trackVolume(15)==(version<2 ? 54 : 64));
		const char *out="milkyplay-volumes.med";
		reserveOutput(out);
		CHECK(m.saveMEDModule(out,false)==MP_OK);
		CHECK(m.loadModule(out)==MP_OK);
		std::remove(out);
		CHECK(m.header.mainvol==XModule::vol64to255(37));
		CHECK(m.header.trackVolume(0)==32 && m.header.trackVolume(1)==0);
		CHECK(m.header.trackVolume(15)==(version<2 ? 54 : 64));
	}
}

void testMEDTranspose()
{
	Fixture b(1);
	b.word(962,1);
	XModule m;
	CHECK(b.load(m)==MP_OK);
	auto &p=m.phead[0];
	auto cell=[&](int row,int track) { return p.patternData+(row*4+track)*BlockEditor::slotSize(p); };
	for (int r=0;r<2;++r) for (int c=0;c<4;++c) {
		cell(r,c)[0]=c==0 ? 1 : c==1 ? 120 : c==2 ? 0 : XModule::NOTE_CUT;
		cell(r,c)[1]=c+1;
		cell(r,c)[2]=9;
		cell(r,c)[3]=7;
	}
	MEDTranspose op;
	op.amount=1;
	m.header.ordnum=2;
	m.header.ord[1]=0;
	CHECK(op.applySong(m));
	CHECK(cell(0,0)[0]==2 && cell(1,1)[0]==109);
	CHECK(cell(0,2)[0]==0 && cell(1,3)[0]==XModule::NOTE_CUT);
	op.firstRow=1;
	op.instrument=1;
	op.amount=-12;
	CHECK(!op.apply(p));
	op.amount=12;
	CHECK(op.apply(p) && cell(0,0)[0]==2 && cell(1,0)[0]==14 && cell(1,1)[0]==109);
	op.operation=MEDTranspose::ExchangePitch;
	op.from=14; op.to=109;
	CHECK(op.apply(p) && cell(1,0)[0]==109 && cell(1,1)[0]==109);
	op.operation=MEDTranspose::ReplacePitch;
	op.from=109; op.to=27;
	CHECK(op.apply(p) && cell(1,0)[0]==27 && cell(1,1)[0]==109);
	op.operation=MEDTranspose::ExchangeID;
	op.from=1; op.to=2;
	CHECK(op.apply(p) && cell(1,0)[1]==2 && cell(1,1)[1]==1);
	op.operation=MEDTranspose::ReplaceID;
	op.from=3; op.to=2;
	CHECK(!op.apply(p)); // instrument only
	op.firstTrack=op.lastTrack=1;
	op.operation=MEDTranspose::DeleteID;
	op.from=1;
	CHECK(op.apply(p) && !cell(1,1)[0] && !cell(1,1)[1]);
	CHECK(cell(1,1)[2]==9 && cell(1,1)[3]==7 && cell(0,1)[1]==2 && cell(1,0)[1]==2);
}

void testMEDRange()
{
	using namespace MEDRange;
	Fixture b(1);
	b.word(962,9);
	XModule m;
	CHECK(b.load(m)==MP_OK);
	CHECK(m.prepareMEDEditor(m.header.channum));
	auto &p=m.phead[0];
	CHECK(p.channum>=4 && p.rows==10 && p.effnum>=2);
	auto at=[&](int x,int y){return cell(p,x,y);};
	const Selection whole={0,0,3,9};
	CHECK(clear(p,whole));
	CHECK(!clear(p,{-1,0,0,9}) && !clear(p,{0,0,3,10}));
	MEDTrackMask mask;
	mask.set(0); mask.set(2); mask.set(65);
	CHECK(nextTrack(mask,4,0,0)==2 && nextTrack(mask,4,2,0)==0);
	CHECK(nextTrack(mask,80,2,0)==65);
	for (int c=0;c<4;++c) at(c,0)[0]=37+c;
	MEDTranspose op;
	op.amount=1;
	op.selected=&mask;
	CHECK(op.apply(p));
	CHECK(at(0,0)[0]==38 && at(1,0)[0]==38 && at(2,0)[0]==40 && at(3,0)[0]==40);
	BlockEditor::Clipboard clip;
	CHECK(clip.capture(p,0,0,3,1));
	CHECK(clip.place(p,0,2,4,false,&mask));
	CHECK(at(0,2)[0]==38 && !at(1,2)[0] && at(2,2)[0]==38 && !at(3,2)[0]);
	CHECK(clip.place(p,1,3,4,false,&mask));
	CHECK(!at(1,3)[0] && at(2,3)[0]==38);
	CHECK(clear(p,whole));
	for (int y=0;y<10;++y) at(1,y)[0]=37+y;
	CHECK(spread(p,{1,0,1,8},4,4));
	for (int y=0;y<=8;++y) CHECK(at(1+y%3,y)[0]==37+y);
	CHECK(at(1,9)[0]==46 && !at(1,7)[0]);
	CHECK(clear(p,whole));
	at(0,0)[0]=37; at(0,0)[1]=1;
	at(0,6)[2]=9; at(0,6)[3]=2;
	at(1,0)[0]=42;
	setVolume(p,at(1,0),24);
	CHECK(!echo(m,p,whole,0,1));
	CHECK(echo(m,p,whole,2,5));
	CHECK(at(0,2)[0]==37 && at(0,2)[1]==1 && volume(p,at(0,2))==32);
	CHECK(volume(p,at(0,4))==16 && !at(0,6)[0] && at(0,6)[2]==9 && !at(0,8)[0]);
	CHECK(volume(p,at(1,2))==12 && volume(p,at(1,4))==6 && !at(1,6)[0]);
	CHECK(clear(p,whole));
	setVolume(p,at(1,0),64);
	setVolume(p,at(1,4),16);
	CHECK(slide(m,p,1,2,1,Volume));
	for (int y=0;y<=4;++y) CHECK(volume(p,at(1,y))==64-12*y);
	at(0,0)[0]=37; at(0,4)[0]=49;
	CHECK(!slide(m,p,0,0,1,Tone));
	CHECK(slide(m,p,0,0,1,Pitch));
	for (int y=0;y<4;++y) CHECK(at(0,y)[2*p.effnum]==1 && at(0,y)[2*p.effnum+1]);
	CHECK(at(0,4)[0]==49 && !at(0,4)[2*p.effnum]);
	CHECK(slide(m,p,0,1,1,Tone));
	CHECK(at(0,1)[0]==49 && !at(0,4)[0] && at(0,1)[2*p.effnum]==3);
	CHECK(!slide(m,p,0,8,1,Pitch));
}

void testOrderEditor()
{
	using namespace OrderEditor;
	Fixture b(1);
	XModule m;
	CHECK(b.load(m)==MP_OK && m.prepareMEDEditor(m.header.channum));
	auto &h=m.header;
	auto &first=m.phead[0];
	BlockEditor::highlight(m,0,0,1);
	CHECK(BlockEditor::insert(m,1,first,12,2));
	m.phead[1].patternData[0]=33;
	BlockEditor::highlight(m,1,7,12);
	CHECK(!insertAfter(m,-1,Insert::Duplicate) && !insertAfter(m,1,Insert::Clone));
	CHECK(!shorten(h,-1) && !shorten(h,0));
	CHECK(insertAfter(m,0,Insert::Duplicate));
	CHECK(insertAfter(m,0,Insert::Clone));
	CHECK(h.ordnum==3 && h.ord[0]==0 && h.ord[1]==2 && h.ord[2]==0 && h.patnum==3);
	const auto &copy=m.phead[2];
	CHECK(copy.patternData!=first.patternData && copy.medTracks==first.medTracks &&
	      copy.medPages==first.medPages && copy.rows==first.rows && copy.effnum==first.effnum);
	CHECK(!memcmp(copy.patternData,first.patternData,first.rows*BlockEditor::stride(first)));
	m.clearHighlights(0);
	CHECK(m.highlighted(2,0) && m.highlighted(1,7) && m.phead[1].patternData[0]==33);
	h.restart=2;
	CHECK(shorten(h,1) && h.restart==1 && h.ordnum==2 && h.ord[1]==0);
	CHECK(insertAfter(m,1,Insert::Sequence) && h.ord[2]==1 && h.patnum==3);
	CHECK(m.phead[1].patternData[0]==33 && m.highlighted(1,7));

	h.ord[2]=255;
	CHECK(!insertAfter(m,0,Insert::Sequence) && !insertAfter(m,0,Insert::Clone));
	CHECK(h.ordnum==3 && h.ord[2]==255 && h.patnum==3);
	h.ord[2]=0;
	h.ordnum=255;
	CHECK(!insertAfter(m,0,Insert::Clone) && h.patnum==3 && !m.phead[3].patternData);
	h.ordnum=3;
	h.patnum=255;
	CHECK(insertAfter(m,0,Insert::Clone) && h.ord[1]==255 && h.patnum==256);
	CHECK(shorten(h,1) && !insertAfter(m,0,Insert::Clone) && h.ordnum==3);
}

void testBlockEditor()
{
	using namespace BlockEditor;
	TXMPattern narrow={};
	narrow.channum=32;
	CHECK(trackCount(narrow,16)==16);
	narrow.medTracks=4;
	CHECK(trackCount(narrow,16)==4 && trackCount(narrow,2)==2);
	narrow.medTracks=16;
	narrow.channum=8;
	CHECK(trackCount(narrow,16)==8);
	Fixture b(1);
	b.dword(964,1024);
	b.dword(1024,1096);
	b.dword(1096,1);
	XModule m;
	CHECK(b.load(m)==MP_OK && m.highlighted(0,0));
	CHECK(m.prepareMEDEditor(m.header.channum));
	CHECK(m.highlighted(0,0));
	auto &p=m.phead[0];
	CHECK(changeRows(p,Resize,0,64));
	m.clearHighlights(0);
	// Toggling the only mark in one word must preserve the next word.
	for (unsigned r:{31u,32u,31u}) highlight(m,0,r,64);
	CHECK(!m.highlighted(0,31) && m.highlighted(0,32));
	highlight(m,0,32,64);
	CHECK(m.medHighlights[0].empty());
	const char *out="milkyplay-block.med";
	reserveOutput(out);
	CHECK(m.saveMEDModule(out)==MP_OK);
	XModule unmarked;
	CHECK(unmarked.loadModule(out)==MP_OK && unmarked.medHighlights.empty());
	std::remove(out);
	highlight(m,0,0,4);
	highlight(m,0,0,8);
	highlight(m,0,31,64);
	highlight(m,0,63,64);
	CHECK(!m.highlighted(0,0) && m.highlighted(0,4) && !m.highlighted(0,32));
	reserveOutput(out);
	CHECK(m.saveMEDModule(out)==MP_OK);
	XModule copy;
	CHECK(copy.loadModule(out)==MP_OK);
	std::remove(out);
	for (unsigned r=0;r<64;++r)
		CHECK(copy.highlighted(0,r)==(r%8==4 || r==31 || r==63));
	b.dword(1024,b.size()-2);
	XModule bad;
	CHECK(b.load(bad)==MP_LOADER_FAILED);

	const unsigned size=slotSize(p), line=stride(p);
	auto at=[&](unsigned r,unsigned c)->mp_ubyte& { return p.patternData[line*r+c*size]; };
	at(0,0)=10; at(0,1)=20; at(63,0)=30;
	Clipboard clip;
	CHECK(clip.transfer(p,0,1,Clipboard::Cut) && !at(0,0) && !at(63,0) && at(0,1)==20);
	CHECK(clip.transfer(p,1,1,Clipboard::Swap) && at(0,1)==10 && at(63,1)==30);
	CHECK(clip.transfer(p,0,4,Clipboard::Paste) && at(0,0)==20 && at(0,1)==10);
	CHECK(clip.transfer(p,0,4,Clipboard::Copy));
	CHECK(clip.transfer(p,3,1,Clipboard::Paste) && at(0,3)==20 && at(0,1)==10);
	CHECK(clip.transfer(p,2,1,Clipboard::Swap) && at(0,2)==20);
	at(0,1)=0;
	CHECK(clip.transfer(p,0,4,Clipboard::Paste) && at(0,0)==0 && at(0,1)==10);
	at(0,0)=20;
	clip.clear();
	CHECK(!clip.transfer(p,2,1,Clipboard::Paste));
	CHECK(shiftTrack(p,1,4,true) && !at(0,1) && at(0,2)==10 && at(63,2)==30);
	CHECK(shiftTrack(p,1,4,false) && at(0,1)==10 && !at(0,3));
	CHECK(changeRows(p,InsertRow,0,0) && p.rows==65 && !at(0,0) && at(1,0)==20);
	CHECK(changeRows(p,RemoveRow,0,0) && p.rows==64 && at(0,0)==20);
	CHECK(!changeRows(p,ShrinkRows,0,3) && !changeRows(p,ExpandRows,0,5));
	CHECK(changeRows(p,ExpandRows,0,3) && p.rows==192 && at(189,1)==30);
	CHECK(changeRows(p,ShrinkRows,0,3) && p.rows==64 && at(63,1)==30);
	CHECK(!split(m,0,0) && !split(m,0,64) && !BlockEditor::remove(m,0));
	CHECK(insert(m,0,p,32,4) && p.rows==32 && m.header.ord[0]==1 && m.highlighted(1,4));
	CHECK(BlockEditor::remove(m,0) && at(0,0)==20 && m.header.ord[0]==0 && m.highlighted(0,4));
	CHECK(split(m,0,17) && p.rows==17 && m.phead[1].rows==47 && m.header.ord[0]==1);
	CHECK(!m.highlighted(0,4) && !m.highlighted(1,4));
	CHECK(join(m,0) && p.rows==64 && at(63,1)==30 && m.header.ord[0]==0);
	CHECK(!join(m,0) && !changeRows(p,Resize,0,257));
	CHECK(insert(m,1,p,37,4));
	highlight(m,1,36,37);
	reserveOutput(out);
	CHECK(m.saveMEDModule(out)==MP_OK && m.loadModule(out)==MP_OK);
	std::remove(out);
	CHECK(m.prepareMEDEditor(m.header.channum));
	CHECK(m.header.patnum==2 && m.phead[1].rows==37 && m.highlighted(1,36));
}

void testProgramKeys()
{
	Fixture b(1);
	XModule m;
	CHECK(b.load(m)==MP_OK);
	auto &p=m.phead[0];
	CHECK(BlockEditor::changeRows(p,BlockEditor::Resize,0,8));
	auto note=[&](unsigned r,unsigned c) {
		return p.patternData+r*BlockEditor::stride(p)+c*BlockEditor::slotSize(p);
	};
	MEDKeyEditor bank;
	CHECK(bank.key().empty() && !bank.apply(p,0,0,0,4));
	bank.cycle(-1);
	CHECK(bank.current()==9 && bank.pick(p,0,0,0,0));
	CHECK(bank.apply(p,9,2,7,4));
	CHECK(!memcmp(note(7,2),note(0,0),BlockEditor::slotSize(p)));
	bank.select(10);
	CHECK(bank.pick(p,0,0,0,0));
	note(7,1)[0]=64; note(7,1)[1]=3;
	CHECK(bank.apply(p,10,1,7,4));
	CHECK(note(7,1)[0]==64 && note(7,1)[1]==3 && note(7,1)[2]==note(0,0)[2] && note(7,1)[3]==7);
	bank.cycle(1);
	CHECK(bank.current()==0 && !bank.pick(p,-1,0,0,0));
	note(0,1)[0]=12; note(1,0)[0]=13; note(1,1)[0]=14;
	CHECK(bank.pick(p,1,1,0,0));
	CHECK(bank.apply(p,0,2,3,4));
	CHECK(note(3,3)[0]==12 && note(4,2)[0]==13 && note(4,3)[0]==14);
	CHECK(bank.apply(p,0,3,7,4) && note(7,3)[0]==note(0,0)[0]);
	BlockEditor::Clipboard clipboard;
	CHECK(clipboard.capture(p,1,0,1,2));
	bank.pickBuffer(clipboard);
	clipboard.clear();
	CHECK(bank.apply(p,0,2,4,4) && note(4,2)[0]==12 && note(5,2)[0]==14);
	bank.clear();
	CHECK(!bank.apply(p,0,2,4,4) && bank.apply(p,9,0,4,4));
	for (int i=0;i<8;++i) note(i,1)[1]=0;
	note(6,1)[1]=9;
	note(5,0)[1]=3;
	CHECK(MEDKeyEditor::nearestInstrument(p,1,5)==0);
	note(0,1)[1]=42;
	CHECK(MEDKeyEditor::nearestInstrument(p,1,5)==42);
	CHECK(MEDKeyEditor::nearestInstrument(p,1,6)==9);
	CHECK(MEDKeyEditor::nearestInstrument(p,1,7)==9);
	CHECK(!MEDKeyEditor::nearestInstrument(p,-1,0) && !MEDKeyEditor::nearestInstrument(p,p.channum,0));
	CHECK(!MEDKeyEditor::nearestInstrument(p,1,-1) && !MEDKeyEditor::nearestInstrument(p,1,p.rows));
	CHECK(MEDAdvance::advanceRow(5,64,1,4,true)==8);
	CHECK(MEDAdvance::advanceRow(5,64,-1,4,true)==4);
	CHECK(MEDAdvance::advanceRow(0,64,-1,4,true)==60);
	CHECK(MEDAdvance::advanceRow(63,64,1,4,true)==0);
	CHECK(MEDAdvance::advanceRow(63,64,1,4,false)==63);
	CHECK(MEDAdvance::advanceRow(7,8,0,2,true)==7);
	for (int instruments:{31,63,64,255}) {
		using namespace TrackerActions;
		MEDFields fields(instruments);
		CHECK(fields.count==(instruments>63 ? 7 : 6));
		int channel=0,column=0;
		auto move=[&](Action action) { return fields.move(action,channel,column,5,4); };
		CHECK(!move(CursorUp));
		for (int i=0;i<5;++i) {
			CHECK(channel==i && fields.offset(column)==0);
			if (instruments>63) CHECK(move(FieldRight) && fields.offset(column)==3);
			for (int offset=4;offset<=8;++offset)
				CHECK(move(FieldRight) && fields.offset(column)==offset);
			CHECK(move(FieldRight));
		}
		CHECK(!channel && !column);
		CHECK(move(FieldLeft) && channel==4 && fields.offset(column)==8);
		CHECK(move(CursorLeft) && channel==4 && !column);
		CHECK(move(CursorRight) && !channel && !column);
		CHECK(move(CursorLeft) && channel==4);
		CHECK(move(ScreenLeft) && !channel && move(ScreenLeft) && !channel);
		CHECK(move(ScreenRight) && channel==4 && move(ScreenRight) && channel==4);
	}
	for (int columns:{6,7,8}) {
		using namespace TrackerActions;
		MEDAdvance advance;
		CHECK(advance.selected(2) && !advance.selected(1));
		CHECK(advance.toggle(AuditionRow) && advance.audition);
		CHECK(advance.toggle(AdvanceUp) && advance.vertical==-1);
		CHECK(advance.toggle(AdvanceTrackRight) && advance.track==1);
		CHECK(advance.toggle(AdvanceFieldRight) && advance.field==1);
		struct Cursor { int channel,row,column; } pos={3,5,columns-1};
		advance.step(pos,pos.column,columns,4,64,4,true);
		CHECK(pos.channel==0 && pos.column==0 && pos.row==5);
		advance.step(pos,pos.column,columns,4,64,4,true);
		CHECK(pos.channel==1 && pos.row==4 && pos.column==0);
		CHECK(advance.toggle(AdvanceTrackLeft) && advance.track==-1);
		CHECK(advance.toggle(AdvanceFieldLeft) && advance.field==-1);
		CHECK(advance.toggle(AdvanceUp) && !advance.vertical);
		pos.column=1;
		advance.step(pos,pos.column,columns,4,64,4,true);
		CHECK(pos.channel==1 && !pos.column && pos.row==4);
		advance.step(pos,pos.column,columns,4,64,4,true);
		CHECK(pos.channel==0 && !pos.column && pos.row==4);
	}

}

void testMEDHoldDecay()
{
	const char *out="milkyplay-gate.med";
	for (unsigned hold : {1u,15u,127u})
	for (unsigned decay : {0u,3u,95u,127u}) {
		Fixture b(1);
		b.dword(32,1024);
		b.dword(1028,1120);
		b.word(1032,1);
		b.word(1034,4);
		b[1120]=hold;
		b[1121]=decay;
		XModule m;
		CHECK(b.load(m)==MP_OK && m.smp[0].venvnum);
		CHECK(m.prepareMEDEditor(m.header.channum));
		CHECK(m.smp[0].venvnum);
		auto &env=m.venvs[m.smp[0].venvnum-1];
		CHECK(m.header.med.sampleGate[0].matches(env));
		CHECK(env.env[env.num-1][0]==hold+(decay ? 64/decay : 0));
		reserveOutput(out);
		CHECK(m.saveMEDModule(out)==MP_OK);
		// Editing the generated curve must never silently discard the new shape.
		env.env[0][1]=128;
		CHECK(m.saveMEDModule(out)==MP_UNSUPPORTED);
		CHECK(m.loadModule(out)==MP_OK);
		CHECK(m.header.med.sampleGate[0].hold==hold && m.header.med.sampleGate[0].decay==decay);
		std::remove(out);
	}
}

void testClassicTempo()
{
	for (unsigned value=1; value<=240; ++value) {
		TXMHeader h={};
		h.med.spd=true;
		unsigned speed=h.medTempo(value);
		CHECK(speed && speed<=XModule::MED_MAX_BPM);
		CHECK(h.medTempo(h.medSpeedFor(speed))==speed);
	}
	CHECK(MEDSettings::ciaBPM(9)==83);
	CHECK(MEDSettings::ciaBPM(33)==125);
	CHECK(MEDSettings::ciaBPM(125)==472);
	for (unsigned beat : {0u,4u,8u}) {
		Fixture b(1);
		b.word(64+764,33);
		b[64+768]=beat ? 0x20|(beat-1) : 7;
		b[970]=15; b[971]=190;
		b[974]=15; b[975]=2;
		b.word(962,3);
		XModule m;
		CHECK(b.load(m)==MP_OK);
		CHECK(m.header.speed==(beat ? 33*beat/4 : 125));
		CHECK(m.header.med.spd==!beat);
		if (!beat) CHECK(m.header.med.savedBeat==8);
		CHECK(m.prepareMEDEditor(m.header.channum));
		const char *out="milkyplay-rate.med";
		reserveOutput(out);
		CHECK(m.saveMEDModule(out)==MP_OK);
		CHECK(m.loadModule(out)==MP_OK);
		std::remove(out);
		CHECK(m.header.med.spd==!beat && m.header.medRowsPerBeat==beat);
		CHECK(m.header.med.rawSpeed==33 && m.header.tempo==7);
		if (!beat) CHECK(m.header.med.savedBeat==8);
		auto row=m.phead[0].patternData;
		CHECK(row[2]==XModule::MEDTempo && row[3]==190);
		CHECK(row[6]==XModule::MEDTempo && row[7]==2);
		XModule xm;
		const char *path="milkyplay-rate.xm";
		reserveOutput(path);
		CHECK(m.saveExtendedModule(path)==MP_OK && xm.loadModule(path)==MP_OK);
		std::remove(path);
		CHECK(xm.phead[0].patternData[5]==(beat==4 ? 190 : 255));
		CHECK(xm.phead[0].patternData[11]==(beat ? 32 : 255));
		struct Trace : Paula {
			BlockTiming beginBlock(const TXMHeader *,unsigned,mp_uint32 &) override { return {1,true}; }
		} trace;
		MixerProxyHardwareOut proxy(4,&trace);
		PlayerSTD player(22050);
		player.setBufferSize(512);
		CHECK(player.startPlaying(&m)==MP_OK);
		CHECK(proxy.lock(512,8));
		player.mix(&proxy);
		proxy.unlock(NULL);
		CHECK(proxy.lock(512,8));
		player.mix(&proxy);
		proxy.unlock(NULL);
		CHECK(player.getTempo()==(beat ? int(beat/2) : 367));
		player.stopPlaying();
		m.header.setMEDTempo(33,8);
		CHECK(m.header.speed==66 && m.header.tempo==7 && m.header.medTempo(row[3])==380);
		m.header.setMEDTempo(33,0);
		CHECK(m.header.speed==125 && m.header.tempo==7 && m.header.med.savedBeat==8);
		CHECK(m.header.medTempo(row[7])==367);
	}
}

void testSynthEditor()
{
	MEDProgram::Table vol={6,1,{64,0xfe,3,0xfa,1,0xff}};
	MEDProgram::Table wav={6,3,{0,4,0xfa,4,0xfe,0}};
	MEDTableEditor volume(vol,wav,false),wave(vol,wav,true);
	CHECK(!volume.insert(6) && !volume.remove(5));
	CHECK(volume.insert(3));
	CHECK(vol.bytes[2]==4 && !vol.bytes[3] && vol.bytes[4]==0xfa && wav.bytes[3]==5);
	CHECK(volume.remove(3));
	CHECK(vol.length==6 && vol.bytes[2]==3 && wav.bytes[3]==4);
	CHECK(wave.transition(1));
	CHECK(wav.length==9 && wav.bytes[1]==1 && wav.bytes[2]==2 && wav.bytes[3]==3 && wav.bytes[4]==4);
	CHECK(vol.bytes[4]==4 && !wave.transition(0) && !wave.transition(5));
	wav.bytes[0]=6;
	CHECK(wave.transition(1) && wav.bytes[1]==5 && wav.bytes[5]==1);
	wav.length=128;
	CHECK(!wave.insert(0) && !wave.remove(127));
	CHECK(!strcmp(MEDTableEditor::mnemonic(true,0xfc),"ARP"));
	CHECK(!strcmp(MEDTableEditor::mnemonic(false,0xf4),"EN1"));
	CHECK(!MEDTableEditor::mnemonic(false,0xfc));
	MEDWave ramp={8,{0,20,40,60,80,100,120,-100}};
	CHECK(!ramp.stretch(2,-3) && !ramp.stretch(2,6));
	CHECK(ramp.stretch(2,2));
	const signed char expected[]={0,10,20,30,40,60,90,120};
	CHECK(!memcmp(expected,ramp.points,8));
	ramp.volume(1,6,-200);
	CHECK(ramp.points[1]==-20 && ramp.points[6]==-128 && ramp.points[7]==120);
	ramp.volume(6,6,-100);
	CHECK(ramp.points[6]==127);
	MEDWave work={},target={8,{}};
	work.copyRange(ramp,5,7);
	CHECK(work.size==3 && work.points[1]==127 && work.points[2]==120);
	target.paste(work,6);
	CHECK(!target.points[5] && target.points[6]==ramp.points[5] && target.points[7]==127);
	CHECK(work.size==3 && work.points[2]==120);
	MEDWave a={8,{}},b={8,{}};
	unsigned seed=1;
	a.generate(MEDWave::Sine,seed);
	CHECK(a.points[0]==0 && a.points[2]==127 && a.points[6]==-127);
	b.generate(MEDWave::Square,seed);
	a.mix(b,true);
	CHECK(a.points[2]==127 && a.points[6]==-128);
	a.mix(b,false);
	CHECK(a.points[0]==127 && a.points[6]==-128);
	a.points[0]=0;
	a.line(0,4,100);
	CHECK(a.points[1]==25 && a.points[3]==75 && a.points[4]==100);
	a.line(4,0,-100);
	CHECK(a.points[0]==-100 && a.points[1]==-50 && a.points[3]==50);
	a.doubleCycle(0,7);
	CHECK(a.points[0]==-100 && a.points[4]==-100 && a.points[2]==100 && a.points[6]==100);
}

void testScorePrinting()
{
	using namespace MEDScore;
	Settings s={};
	s.notation.reset();
	auto &p=s.print;
	p.toFile=true;
	CHECK(!p.valid(2));
	p.header=true;
	CHECK(p.valid(0));
	CHECK(p.destination("song.med")=="song.med.txt");
	CHECK(p.destination("song.TXT")=="song.TXT");
	p.notes=true;
	CHECK(p.destination("song.med")=="song.med.html");
	CHECK(p.destination("").empty());
	p.first=1;
	p.last=0;
	CHECK(!p.valid(2));
	p.last=1;
	CHECK(p.valid(2) && !p.valid(1));
	p.all=true;
	CHECK(p.valid(1) && !p.valid(0));
	char cell[10]="OFF 00000";
	const mp_ubyte cut[]={XModule::NOTE_CUT,0,0,0};
	printEffect(cell,cut,1,false);
	CHECK(!strcmp(cell,"--- 00FFF"));
	const mp_ubyte level[]={0,0,0x0c,255,0,0};
	printEffect(cell,level,2,false);
	CHECK(!strcmp(cell+5,"0C40"));
	printEffect(cell,level,2,true);
	CHECK(!strcmp(cell+5,"0C64"));

	Fixture song(1);
	XModule module;
	CHECK(song.load(module)==MP_OK);
	s.notation.setVisibility(0,0,MEDNotation::Ghost);
	FILE *out=std::tmpfile();
	CHECK(out);
	StaffPrint printer(out);
	printer.begin(true);
	printer.block(s,module,0);
	CHECK(!ferror(out));
	std::rewind(out);
	std::string html;
	char line[256];
	while (fgets(line,sizeof(line),out)) html+=line;
	CHECK(!fclose(out));
	CHECK(html.find("section+section{break-before:page}")!=std::string::npos);
	CHECK(html.find("<section><h2>Block #0</h2>")!=std::string::npos);
	CHECK(html.find("viewBox=\"0 77 640 76\"")!=std::string::npos);
	// The one-row note uses the masked sixteenth strike.
	CHECK(html.find("<use href=\"#g"+std::to_string(GlyphCount+4)+"\"")!=std::string::npos);
}

void testScoreVoices()
{
	using namespace MEDScore;
	XModule module;
	Settings settings={};
	auto &n=settings.notation;
	n.reset();
	TXMPattern pattern={};
	mp_ubyte data[32][2][4]={};
	pattern.patternData=data[0][0];
	pattern.channum=2;
	pattern.effnum=1;
	pattern.rows=32;
	auto pair=[&](int row,int low,int high) {
		for (int ch=0;ch<2;++ch) {
			data[row][ch][0]=base(module.header)+(ch?high:low);
			data[row][ch][1]=ch+1;
			data[row+2][ch][0]=XModule::NOTE_CUT;
		}
	};
	Bar bar;
	// The second track leads, including on unisons and after an
	// instrument transpose reverses the order on the staff.
	auto lower=[&](int row) {
		read(bar,settings,pattern,row,2,module);
		int seen=0;
		Event result={};
		visitVoices(settings,bar,[&](int j,int ch,const Event &written,bool ghost) {
			if (bar.first+j!=row) return;
			CHECK(ch==1-seen);
			CHECK(ghost==(n.visibility(0,ch)==MEDNotation::Ghost));
			if (ch==0) result=written;
			++seen;
		});
		CHECK(seen==2);
		return result;
	};
	pair(0,1,5);
	CHECK(lower(0).length==4);
	CHECK(bar.notes[0][0].length==2 && data[2][0][0]==XModule::NOTE_CUT);
	n.setVisibility(0,1,MEDNotation::Ghost);
	CHECK(lower(0).length==2);
	n.setVisibility(0,0,MEDNotation::Ghost);
	CHECK(lower(0).length==4);
	n.reset();
	pair(0,1,8);
	CHECK(lower(0).length==2);
	pair(0,1,1);
	CHECK(lower(0).length==4);
	pair(0,1,5);
	n.setInstrument(1,24,false);
	CHECK(lower(0).note==25);
	n.reset();
	// The first downward stem inhibits flag suppression until the next bar.
	pair(0,11,15);
	pair(4,1,5);
	pair(16,1,5);
	CHECK(lower(0).length==2 && lower(4).length==2);
	CHECK(lower(16).length==4);
	std::memset(data,0,sizeof data);
	pair(14,1,5);
	CHECK(lower(14).ties==Event::TieOut);
	CHECK(!bar.notes[0][14].ties);
	data[16][1][0]=0;
	data[18][1][0]=XModule::NOTE_CUT;
	CHECK(!lower(14).ties); // The other note lasts four rows across the bar.

	n.setFlag(MEDNotation::Flats,true);
	Accidentals marks(n);
	CHECK(marks.apply(52)==Accidentals::Flat);
	CHECK(marks.apply(52)==Accidentals::None);
	SymbolBits normal={},ghost={};
	makeSymbols(normal);
	makeGhostSymbols(ghost,normal);
	for (int i=0;i<GlyphCount;++i)
		for (int y=0;y<14;++y) {
			CHECK(!(normal[y][i]&(0xffffu>>symbolWidth(i))));
			const unsigned mask=((y+(i==0))%2) ? 0x5555 : 0xaaaa;
			CHECK(ghost[y][i]==(normal[y][i]&mask));
		}
}

void testScoreWindow()
{
	using namespace MEDScore;
	Settings settings={};
	auto &n=settings.notation;
	n.reset();
	n.setSignature(6);
	Bar bar={};
	for (bool compact:{true,false}) for (bool triple:{true,false}) {
		n.setFlag(MEDNotation::ThreeFour,triple);
		bar.count=n.rows();
		for (int i=0;i<bar.count;++i) {
			auto &event=bar.notes[0][i];
			event.note=25+i;
			event.length=1;
			event.instrument=1;
		}
		for (int i=0;i<bar.count;++i) {
			const MEDScore::Window view={n.rows(),bar.count+i,compact};
			CHECK(view.point(view.left()-1,38)==-1 && view.point(view.left()+32*view.columns(),38)==-1);
			for (int k:{0,16,31}) {
				const int hit=view.point(view.cursor()+k,38);
				CHECK(column(n.rows(),hit&1023)==i && (hit>>10)==115);
			}
			const int width=compact ? 292 : 620;
			int notes=0;
			auto bounds=[&](int x,int,int r,int) { CHECK(x>=0 && r>=0 && x<width && r<width); };
			drawBar(settings,bar,bounds,[&](Face face,int x,int y,const char *label) {
				if (face==Symbol && *label-'A'<NaturalGlyph && x>=view.left() && (x-view.left())%32==16) ++notes;
				bounds(x,y,x+(face==Symbol ? symbolWidth(*label-'A') : 8)-1,y);
			},bounds,[](bool){},&view);
			CHECK(notes==view.columns());
		}
	}
}

void testScoreTies()
{
	using namespace MEDScore;
	Fixture song(1);
	XModule module;
	CHECK(song.load(module)==MP_OK);
	Settings settings={};
	auto &n=settings.notation;
	n.reset();
	TXMPattern pattern={};
	mp_ubyte data[48][4]={};
	pattern.patternData=data[0];
	pattern.channum=pattern.effnum=1;
	pattern.rows=48;
	data[12][0]=61;
	data[12][1]=1;
	data[22][0]=XModule::NOTE_CUT;
	Bar bar;
	auto readAt=[&](int row) { read(bar,settings,pattern,row,1,module); };
	auto &start=bar.notes[0][0];
	auto &attack=bar.notes[0][12];
	// Reference coordinates from v4 hunk 36+$73e for a ten-row C-3.
	auto checkTie=[&](int from,int to) {
		int ties=0;
		drawBar(settings,bar,[&](int x,int y,int x2,int y2) {
			if (y==118 && y2==118) {
				CHECK(x==from && x2==to);
				++ties;
			}
		},[](Face,int,int,const char *){},[](int,int,int,int){},[](bool){});
		CHECK(ties==1);
	};
	readAt(15);
	CHECK(!start.note && start.length==12);
	CHECK(attack.note==25 && attack.length==4 && attack.ties==Event::TieOut);
	checkTie(518,624);
	readAt(16);
	CHECK(start.note==25 && start.length==6 && start.ties==Event::TieIn);
	checkTie(112,132);
	readAt(32);
	CHECK(!start.note && !start.ties);
	data[22][0]=0;
	readAt(16);
	CHECK(start.length==16 && start.ties==(Event::TieIn|Event::TieOut));
	n.setInstrument(1,-12,false);
	readAt(32);
	CHECK(start.note==13 && start.ties==Event::TieIn && start.length==16);
	n.setInstrument(1,0,true);
	readAt(16);
	CHECK(!start.note && !start.ties);
	n.setInstrument(1,0,false);
	n.setFlag(MEDNotation::ThreeFour,true);
	readAt(0);
	CHECK(start.length==12 && !start.ties);
	readAt(12);
	CHECK(start.note==25 && start.ties==Event::TieOut);
	checkTie(166,624);
	readAt(24);
	CHECK(start.ties==(Event::TieIn|Event::TieOut));
	data[24][0]=XModule::NOTE_CUT;
	readAt(12);
	CHECK(!start.ties);
	readAt(24);
	CHECK(start.note==XModule::NOTE_CUT && !start.ties);

	// Sustain a Hold instrument with instrument-only cells, then release.
	auto &gate=module.header.med.sampleGate[0];
	gate={3,2};
	TEnvelope env={};
	gate.apply(env);
	CHECK(module.addVolumeEnvelope(env));
	module.smp[module.instr[0].snum[0]].venvnum=module.numVEnvs;
	n.setFlag(MEDNotation::ThreeFour,false);
	readAt(12);
	CHECK(attack.length==1 && !attack.ties);
	readAt(16);
	CHECK(!start.note);
	for (int r=13;r<=17;++r) data[r][1]=1;
	readAt(12);
	CHECK(attack.length==4 && attack.ties==Event::TieOut);
	readAt(16);
	CHECK(start.note==25 && start.length==2 && start.ties==Event::TieIn);
	CHECK(!bar.notes[0][2].note && bar.notes[0][2].length==6);
	CHECK(!data[16][0] && data[16][1]==1);
	CHECK(figure(7).dots==2 && figure(7).glyph==2);
	CHECK(figure(15).rows==12 && figure(3).dots==1 && figure(3).glyph==3);
}

void testScore()
{
	using namespace MEDScore;
	CHECK(pitch(143)==1 && pitch(142)==2 && pitch(115)==25 && !pitch(84));
	CHECK(column(12,151)==-1 && column(12,152)==0 && column(12,535)==11 && column(12,536)==-1);
	CHECK(column(16,119)==-1 && column(16,631)==15 && column(16,632)==-1);
	for (int y=85;y<=143;y+=2) CHECK(ordinate(pitch(y),false)==y && ordinate(pitch(y),true)==y);
	CHECK(ordinate(2,false)==143 && ordinate(2,true)==141);
	Fixture b(1);
	b.word(962,11);
	XModule m;
	CHECK(b.load(m)==MP_OK);
	CHECK(m.prepareMEDEditor(m.header.channum));
	auto &p=m.phead[0];
	auto cell=[&](int row,int ch){return p.patternData+row*BlockEditor::stride(p)+ch*BlockEditor::slotSize(p);};
	const unsigned baseNote=cell(0,0)[0];
	CHECK(write(p,2,1,61,1,4,Replace));
	CHECK(cell(2,1)[0]==61 && cell(2,1)[1]==1 && cell(6,1)[0]==XModule::NOTE_CUT);
	CHECK(write(p,1,1,60,1,2,Insert));
	CHECK(cell(3,1)[0]==XModule::NOTE_CUT && cell(4,1)[0]==61 && cell(8,1)[0]==XModule::NOTE_CUT);
	CHECK(write(p,1,1,60,1,2,Delete));
	CHECK(cell(2,1)[0]==61 && cell(6,1)[0]==XModule::NOTE_CUT);
	CHECK(!write(p,12,1,61,1,1,Replace) && !write(p,2,p.channum,61,1,2,Insert));
	CHECK(write(p,11,2,49,1,4,Replace));
	CHECK(write(p,3,2,51,1,2,Replace));
	cell(3,2)[2]=0x0c;
	cell(3,2)[3]=32;
	CHECK(write(p,2,2,53,1,5,Replace));
	CHECK(!cell(3,2)[0] && !cell(3,2)[1] && !cell(5,2)[0]);
	CHECK(cell(3,2)[2]==0x0c && cell(3,2)[3]==32 && cell(7,2)[0]==XModule::NOTE_CUT);
	CHECK(write(p,4,2,XModule::NOTE_CUT,0,1,Replace));
	CHECK(cell(4,2)[0]==XModule::NOTE_CUT && !cell(7,2)[0] && cell(11,2)[0]==49);
	CHECK(write(p,4,2,XModule::NOTE_CUT,0,1,Replace) && cell(4,2)[0]==XModule::NOTE_CUT);
	CHECK(write(p,6,2,XModule::NOTE_CUT,0,1,Replace));
	CHECK(!cell(6,2)[0] && cell(11,2)[0]==49);
	CHECK(write(p,11,2,49,1,1,Delete) && cell(11,2)[0]==XModule::NOTE_CUT);
	Settings settings={};
	auto &n=settings.notation;
	n.reset();
	n.setFlag(MEDNotation::ThreeFour,true);
	n.setSignature(1);
	Accidentals sharps(n);
	CHECK(sharps.apply(7)==Accidentals::None && sharps.apply(6)==Accidentals::Natural);
	CHECK(sharps.apply(6)==Accidentals::None && sharps.apply(7)==Accidentals::Sharp);
	CHECK(sharps.apply(19)==Accidentals::None);
	n.setFlag(MEDNotation::Flats,true);
	Accidentals flats(n);
	CHECK(flats.apply(11)==Accidentals::None && flats.apply(12)==Accidentals::Natural);
	CHECK(flats.apply(11)==Accidentals::Flat && flats.apply(11)==Accidentals::None);
	n.setInstrument(1,-12,false);
	Bar bar;
	read(bar,settings,p,2,4,m);
	CHECK(bar.count==12 && bar.notes[1][2].note==13 && bar.notes[1][2].length==4);
	n.setInstrument(1,-12,true);
	read(bar,settings,p,2,4,m);
	CHECK(!bar.notes[1][2].note && cell(2,1)[0]==61 && cell(0,0)[0]==baseNote);
	const char *out="milkyplay-score.med";
	reserveOutput(out);
	CHECK(m.saveMEDModule(out)==MP_OK);
	FILE *f=std::fopen(out,"rb");
	CHECK(f);
	auto dword=[&](unsigned pos) {
		mp_ubyte data[4];
		CHECK(std::fseek(f,pos,SEEK_SET)==0 && std::fread(data,1,4,f)==4);
		return (unsigned(data[0])<<24)|(data[1]<<16)|(data[2]<<8)|data[3];
	};
	CHECK(dword(dword(dword(16))+8+(6*4+1)*4)==0xfff);
	std::fclose(f);
	CHECK(m.loadModule(out)==MP_OK && m.phead[0].patternData[(6*4+1)*4]==XModule::NOTE_CUT);
	std::remove(out);
}

void testNotation()
{
	MEDNotation n={};
	n.reset();
	CHECK(n.initialized && !n.save && n.rows()==16);
	for (int i=0;i<5;++i) {
		CHECK(n.selected(i)==-1);
		for (int j=0;j<16;++j)
			CHECK(n.visibility(i,j)==(i ? MEDNotation::Hidden : MEDNotation::Shown));
	}
	n.setVisibility(0,7,MEDNotation::Hidden);
	n.select(0,3);
	n.select(4,15);
	CHECK(n.selected(0)==3 && n.selected(4)==15);
	CHECK(n.visibility(0,7)==MEDNotation::Hidden && n.visibility(0,3)==MEDNotation::Shown);
	CHECK(n.visibility(0,0)==MEDNotation::Ghost && n.visibility(4,15)==MEDNotation::Shown);
	n.clear(0);
	CHECK(n.selected(0)==-1 && n.selected(4)==15);
	for (int shift=-24;shift<=24;++shift) {
		for (int hidden=0;hidden<=1;++hidden) {
			n.setInstrument(63,shift,hidden);
			CHECK(n.hidden(63)==bool(hidden) && n.transpose(63)==shift);
		}
	}
	for (int v=0;v<=3;++v) {
		Fixture b(v);
		b.resize(1408);
		b.dword(4,b.size());
		b.dword(32,1024);
		b.dword(1064,1300);
		b[1300]=6;
		b[1301]=0x83;
		b.word(1302,15);
		for (int i=1;i<5;++i) b.word(1302+i*2,0xffff);
		b[1312+15]=0x81;
		b[1328+14]=0x11;
		b[1344]=0xa8; // -24, hidden
		b[1345]=0xe8; // -24, visible
		b[1406]=0x58; // +24, hidden
		b[1407]=0x5a;
		XModule m;
		CHECK(b.load(m)==MP_OK);
		CHECK(m.prepareMEDEditor(m.header.channum));
		auto &score=m.header.med.notation;
		CHECK(score.save && score.signature()==6 && score.flag(MEDNotation::Flats) && score.rows()==12);
		CHECK(score.selected(0)==15 && score.selected(1)==-1);
		CHECK(score.visibility(4,14)==MEDNotation::Ghost);
		CHECK(score.hidden(1) && score.transpose(1)==-24 && score.transpose(2)==-24 && !score.hidden(2));
		CHECK(score.hidden(63) && score.transpose(63)==24);
		const char *out="milkyplay-notation.med";
		reserveOutput(out);
		CHECK(m.saveMEDModule(out)==MP_OK && m.loadModule(out)==MP_OK);
		std::remove(out);
		CHECK(score.save && !memcmp(score.data,b.data()+1300,108));
		score.save=v%2;
		reserveOutput(out);
		CHECK(m.saveMEDModule(out,!score.save)==MP_OK && m.loadModule(out)==MP_OK);
		std::remove(out);
		CHECK(!score.initialized && !score.save);
		b.dword(1064,1301);
		CHECK(b.load(m)!=MP_OK);
	}
}

void testClassicSettings()
{
	Fixture b(1);
	b.dword(32,1024);
	b.dword(1056,1120);
	for (int i=0;i<8;++i) b.word(1120+i*2,i*0x111);
	b[64+767]=0x40;
	b[64+768]=0;
	b.word(64+764,1);
	b[970]=15; b[971]=2;
	b.word(960,12);
	XModule m;
	for (unsigned n=5;n<=8;++n) {
		for (unsigned i=0;i<4;++i) b[1060+i]=i<n-4 ? 0 : (i==1 ? 1 : 255);
		CHECK(b.load(m)==MP_OK);
		CHECK(m.header.med.channels==n && m.phead[0].medTracks==12);
		CHECK(m.header.speed==178 && m.phead[0].patternData[2]==XModule::MEDTempo && m.phead[0].patternData[3]==2);
		CHECK(m.prepareMEDEditor(m.header.channum));
		CHECK(m.header.med.hasPalette && m.header.med.channels==n);
		CHECK(m.phead[0].medTracks==12);
		const char *out="milkyplay-colors.med";
		reserveOutput(out);
		CHECK(m.saveMEDModule(out)==MP_OK);
		CHECK(m.loadModule(out)==MP_OK);
		std::remove(out);
		CHECK(m.header.med.channels==n && m.header.channum==12 && m.header.med.rawSpeed==1);
		CHECK(!memcmp(m.header.sig,"MMD1",4));
		CHECK(m.header.med.hasPalette && m.header.med.colors[7]==0x777);
		reserveOutput(out);
		CHECK(m.saveMEDModule(out,false)==MP_OK);
		CHECK(m.header.med.hasPalette && m.loadModule(out)==MP_OK);
		std::remove(out);
		CHECK(!m.header.med.hasPalette && m.header.med.channels==n);
		CHECK(m.phead[0].patternData[2]==XModule::MEDTempo && m.phead[0].patternData[3]==2);
	}
	// An editor may expand storage to more columns than the original
	// block. Empty trailing columns disappear, new notes must survive.
	m.phead[0].medTracks=4;
	m.phead[0].patternData[9*4]=40;
	const char *out="milkyplay-wide.med";
	reserveOutput(out);
	CHECK(m.saveMEDModule(out)==MP_OK && m.loadModule(out)==MP_OK);
	std::remove(out);
	CHECK(m.phead[0].medTracks==10 && m.phead[0].patternData[9*4]==40);
	b.dword(1056,b.size()-15);
	CHECK(b.load(m)!=MP_OK);
}

void testRecordingPosition()
{
	TXMHeader song={};
	song.ordnum=3;
	song.ord[0]=song.ord[2]=1;
	song.ord[1]=0;
	RecPosProvider::Position pos={0,0,0,false};
	CHECK(pos.sameCell(song,0,0));
	CHECK(!pos.sameCell(song,0,1));
	pos.order=1;
	CHECK(!pos.sameCell(song,0,0));
	pos.order=2;
	CHECK(pos.sameCell(song,0,0));
	CHECK(!pos.sameCell(song,-1,0) && !pos.sameCell(song,3,0));
	pos.order=-1;
	CHECK(pos.sameCell(song,-1,0) && !pos.sameCell(song,0,0));
}

void testAuditionChannels()
{
	using namespace AuditionChannels;
	MidiKeys keys;
	bool first=true;
	bool armed[]={false,true,false,true,false,true};
	CHECK(nextRecording(0,4,armed,first,keys.occupied())==1);
	keys.assign(60,1,1,8);
	CHECK(nextRecording(1,4,armed,first,keys.occupied())==3);
	keys.assign(64,3,1,9,255);
	// A full bank rotates. A stolen key cannot release its replacement.
	CHECK(nextRecording(3,4,armed,first,keys.occupied())==1);
	keys.assign(67,1,2,10);
	CHECK(!keys.release(60).instrument);
	const auto songKey=keys.release(64);
	CHECK(songKey.channel==3 && songKey.row==9 && songKey.order==255);
	CHECK(nextRecording(3,4,armed,first,keys.occupied())==3);
	const auto blockKey=keys.release(67);
	CHECK(blockKey.row==10 && blockKey.order==-1);
	first=true;
	CHECK(nextRecording(3,4,armed,first,keys.occupied())==3);
	CHECK(nextRecording(3,2,armed,first,keys.occupied())==1);
	CHECK(nextRecording(0,1,armed,first,keys.occupied())==0);
	CHECK(nextRecording(3,1,armed,first,keys.occupied())==-1);
	CHECK(nextRecording(0,0,armed,first,keys.occupied())==-1);
	int cursor=0;
	// Resetting to a song track must never select the final song voice.
	CHECK(next(32,3,0,2,cursor,keys.occupied())==32);
	keys.assign(60,32,1);
	keys.assign(61,33,2);
	keys.assign(62,34,3);
	CHECK(keys.release(62).instrument==3);
	CHECK(next(32,3,0,2,cursor,keys.occupied())==34);
	keys.assign(63,34,4);
	CHECK(next(32,3,0,2,cursor,keys.occupied())==32);
	keys.assign(64,32,5);
	CHECK(!keys.release(60).instrument && keys.occupied()[32]);
	auto old=keys.release(64);
	CHECK(old.channel==32 && old.instrument==5 && old.row==-1);
	CHECK(!keys.release(64).instrument);
	keys.clear();
	CHECK(!keys.occupied().any() && !keys.release(61).instrument);

	// Direct Paula follows the cursor first. Wrap through all four
	// physical voices, then take the newly available slot before stealing.
	cursor=32;
	for (int i=0;i<4;i++) {
		int channel=next(32,32,4,6,cursor,keys.occupied());
		CHECK(channel==(2+i)%4);
		keys.assign(60+i,channel,1);
	}
	CHECK(keys.release(62).channel==0);
	CHECK(next(32,32,4,6,cursor,keys.occupied())==0);
	keys.assign(64,0,2);
	CHECK(next(32,32,4,6,cursor,keys.occupied())==1);
	keys.assign(65,1,3);
	CHECK(!keys.release(63).instrument && keys.occupied().count()==4);
	keys.displace(1);
	CHECK(!keys.release(65).instrument && keys.occupied().count()==3);
	keys.clear();

	// Arne has sixteen hardware voices. AHI and hybrid can use the
	// virtual bank even if the song has only four channels.
	CHECK(next(32,32,16,15,cursor,keys.occupied())==15);
	CHECK(next(32,32,0,15,cursor,keys.occupied())==32);
	cursor=39;
	CHECK(next(32,4,64,0,cursor,keys.occupied())==0);
	CHECK(next(32,4,64,39,cursor,keys.occupied())==3);
	CHECK(next(32,0,0,0,cursor,keys.occupied())==-1);
	CHECK(next(254,3,0,0,cursor,keys.occupied())==-1);
	keys.assign(127,255,1);
	keys.assign(127,32,2);
	CHECK(!keys.occupied()[255] && keys.release(127).instrument==2);
	CHECK(!keys.release(128).instrument && !keys.occupied().any());
}

void testPaulaSplit()
{
	PaulaSplit mix;
	TXMHeader h={};
	CHECK(PaulaSplit::voiceCount(h)==4);
	h.channum=80;
	CHECK(PaulaSplit::voiceCount(h)==64);
	h.med.channels=7;
	CHECK(PaulaSplit::voiceCount(h)==7);
	h.med.channels=h.channum=0;
	ChannelMixer::TMixerChannel v[16];
	mp_sbyte wave[16][4], out[PaulaSplit::Capacity];
	SamplePool::Entry entries[16]={};
	for (unsigned i=0;i<16;++i) {
		entries[i].source=wave[i];
		memset(wave[i],(i+1)*4,4);
		v[i].sample=&entries[i];
		v[i].flags=ChannelMixer::MP_SAMPLE_PLAY|1;
		v[i].smplen=v[i].loopend=4;
		v[i].finalvoll=1<<30;
		v[i].period=227<<10;
	}
	for (unsigned n=4;n<=8;++n) {
		mp_uint32 count=64;
		h.channum=16;
		h.med.channels=n;
		h.med.rawSpeed=1;
		mix.configure(&h,MEDSettings::bpm(h.med.rawSpeed),count);
		CHECK(count==n && mix.pairs==n-4);
		for (unsigned i=0;i<mix.pairs;++i) {
			mix.render(i,v,count,out);
			CHECK(mix.frames==220 && mix.period==227);
			CHECK(out[0]==int(i*4+12) && out[219]==out[0]);
		}
	}
	mp_uint32 count=32;
	h.med.channels=0;
	mix.configure(&h,MEDSettings::bpm(h.med.rawSpeed),count);
	CHECK(mix.pairs==4 && count==16);
	mix.render(3,v,count,out);
	CHECK(out[0]==40);
	count=5;
	mix.configure(&h,MEDSettings::bpm(h.med.rawSpeed),count);
	v[0].flags|=ChannelMixer::MP_SAMPLE_MUTE;
	mix.render(0,v,count,out);
	CHECK(out[0]==10);
	v[0].flags=0;
	v[4].flags=ChannelMixer::MP_SAMPLE_PLAY;
	v[4].smppos=0;
	mix.render(0,v,count,out);
	CHECK(out[3]==10 && out[4]==0 && !(v[4].flags&ChannelMixer::MP_SAMPLE_PLAY));
	h.med.channels=5; h.med.highQuality=true; h.med.rawSpeed=33;
	mix.configure(&h,MEDSettings::bpm(h.med.rawSpeed),count);
	CHECK(mix.frames==800 && mix.period==124);
	for (bool hq : {false,true}) {
		h.med.highQuality=hq;
		for (unsigned speed=1;speed<=10;++speed) {
			auto block=mix.configure(&h,MEDSettings::bpm(speed),count);
			CHECK(block.songTick && block.packets==1);
			CHECK(mix.frames==(100+10*speed)*(hq ? 4 : 2));
		}
	}
	// Changing to BPM in eight-channel mode must keep the independent
	// clock even when the tempo coincides with a split DMA speed.
	h.med.channels=8;
	h.setMEDTempo(MEDSettings::bpm(6),4);
	CHECK(h.speed==MEDSettings::bpm(6));
	CHECK(!mix.configure(&h,h.speed,count).songTick);
	h.medRowsPerBeat=0;
	mix=PaulaSplit();
	// Automatic XM routing still uses the fractional 250 Hz timer,
	// even when the song happens to have the same BPM as a MED rate.
	h.med.channels=0;
	unsigned ticks=0;
	for (unsigned j=0;j<1000;++j) {
		auto block=mix.configure(&h,MEDSettings::bpm(6),count);
		CHECK(!block.songTick);
		ticks+=block.packets;
	}
	CHECK(ticks==unsigned(572ULL*124*250*1000/3546895));

	// A coalesced AUD0 interrupt covers two DMA periods. Charge the
	// repeated period once, including fractional 250 Hz timer packets.
	for (bool spd:{false,true}) {
		TXMHeader song={};
		song.channum=8;
		song.med.channels=spd ? 8 : 0;
		song.med.rawSpeed=6;
		mp_uint32 voices=8;
		PaulaSplit reference(PaulaSplit::Rate::M68000), delayed(PaulaSplit::Rate::M68000);
		const auto tempo=spd ? MEDSettings::bpm(6) : 125;
		for (unsigned i=0;i<200;++i) {
			unsigned expected=0,repeat=0;
			if (i%7==1) {
				expected=reference.configure(&song,tempo,voices).packets;
				repeat=reference.frames*reference.period;
			}
			expected+=reference.configure(&song,tempo,voices).packets;
			auto actual=delayed.configure(&song,tempo,voices,repeat);
			CHECK(actual.songTick==spd && actual.packets==expected);
			CHECK(delayed.frames==reference.frames && delayed.period==reference.period);
		}
	}

	for (unsigned n=5;n<=8;++n) for (bool hq : {false,true}) {
		PaulaSplit normal, slow(PaulaSplit::Rate::M68000);
		TXMHeader song={};
		song.med.highQuality=hq;
		song.channum=n;
		for (unsigned speed=0;speed<=10;++speed) {
			song.med.channels=speed ? n : 0;
			const auto tempo=speed ? MEDSettings::bpm(speed) : 125;
			mp_uint32 voices=n;
			const auto a=normal.configure(&song,tempo,voices);
			const auto b=slow.configure(&song,tempo,voices);
			CHECK(a.packets==b.packets && a.songTick==b.songTick);
			CHECK(normal.frames*normal.period==slow.frames*slow.period);
			CHECK(slow.frames && !(slow.frames&1) && slow.frames<normal.frames);
			v[0].flags=ChannelMixer::MP_SAMPLE_PLAY|1;
			v[0].smppos=v[0].smpposfrac=0;
			v[0].period=428<<10;
			slow.render(0,v,voices,out);
			const unsigned step=unsigned((mp_int64(slow.period)<<24)/v[0].period)<<2;
			CHECK(v[0].smpposfrac==int((slow.frames*step)&65535));
			CHECK((v[0].smppos&3)==int(((slow.frames*step)>>16)&3));
		}
	}
}

void testMidiBytes()
{
	MidiBytes parser;
	using Bytes=std::vector<unsigned char>;
	std::vector<Bytes> messages;
	auto dispatch=[&](const unsigned char *bytes,unsigned count) {
		if (!count) messages.emplace_back();
		else messages.emplace_back(bytes,bytes+count);
	};
	auto feed=[&](Bytes bytes) {
		for (auto b:bytes) parser.feed(b,dispatch);
	};
	// Running status across packet boundaries and interleaved clock.
	feed({0xfa,0x92,60,0xf8});
	feed({127,61,0,0xc0,7,9,0xf0,0x7d,4,0xf8});
	feed({5,0xf7,1,2,0xf2,1,2,3,4,0xfc});
	const std::vector<Bytes> expected={{0xfa},{0xf8},{0x92,60,127},{0x92,61,0},
		{0xc0,7},{0xc0,9},{0xf8},{0xf0,0x7d,4,5,0xf7},{0xf2,1,2},{0xfc}};
	CHECK(messages==expected);
	for (const auto &m:messages)
		if (m[0]!=0xf0) CHECK(MidiBytes::length(m[0])==m.size());
	messages.clear();
	feed({0xf0});
	feed(Bytes(65534,42));
	feed({0xf7,0xf0});
	feed(Bytes(65535,42));
	feed({0xf7,0xfb});
	CHECK(messages.size()==3 && messages[0].size()==65536 && messages[1].empty() &&
	      messages[2]==Bytes{0xfb});
}

void testMidi()
{
	XIInstrument slot;
	slot.midi={16,128,1,0,false};
	XIInstrument copied(slot);
	slot=XIInstrument();
	CHECK(!slot.midi.channel && copied.midi.channel==16);
	slot=copied;
	CHECK(slot.midi.preset==128 && slot.midi.suppressOff);

	unsigned msg;
	MidiRoute route[63]={};
	route[0]={16,128,0,0,false};
	// One signal per batch. A background consumer may deliver clocks and
	// notes up to a dump, but must never bypass the document-owned request.
	static unsigned signals;
	signals=0;
	MidiStream queued(false,true,1,[] { ++signals; });
	queued.start();
	queued.tick();
	queued.requestDump(4);
	queued.tick();
	CHECK(signals==1 && queued.pendingOutput());
	CHECK(queued.pop(msg,false) && msg==0xfa000000);
	CHECK(queued.pop(msg,false) && msg==0xf8000000);
	CHECK(!queued.pop(msg,false) && queued.pendingOutput());
	CHECK(queued.pop(msg) && msg==(MidiStream::DumpRequest<<24|4<<16));
	CHECK(queued.pop(msg) && msg==0xf8000000 && !queued.pendingOutput());
	for (unsigned i=0;i<512;++i) {
		queued.tick();
		CHECK(queued.pop(msg,false) && msg==0xf8000000);
	}
	CHECK(signals==513);
	queued.stop();
	CHECK(signals==514 && queued.pop(msg,false) && msg==0xfc000000);
	CHECK(queued.pop(msg,false) && msg==MidiStream::EndDumps<<24);
	CHECK(!queued.pendingOutput());

	MidiStream stream(true,true,2);
	auto expect=[&](unsigned word) { CHECK(stream.pop(msg) && msg==word); };
	stream.start();
	expect(0xfa000000);
	for (int i=0;i<48;++i) {
		CHECK(!stream.due(true));
		stream.pulse();
		CHECK(stream.due(false));
		stream.tick();
		if (!(i%2)) expect(0xf8000000);
		CHECK(!stream.pop(msg));
	}
	stream.note(0,route,1,49,193,false);
	expect(0xcf7f0000);
	expect(0x9f3c6000);
	stream.note(0,route,0,50,255,false);
	expect(0x8f3c0000);
	expect(0x9f3d7f00);
	stream.note(0,route,0,51,255,true);
	expect(0x8f3d0000);
	stream.stop();
	expect(0xfc000000);
	stream.configure(false,1);
	stream.start(true);
	expect(0xfb000000);
	CHECK(!stream.due(false) && stream.due(true));
	for (int i=0;i<300;++i) stream.tick();
	CHECK(stream.overflowed() && !stream.overflowed());
	for (int i=0;i<256;++i) expect(0xf8000000);
	CHECK(!stream.pop(msg));

	// With note-off suppression, ending the song still silences every key.
	route[0]={1,0,1,0,false};
	stream.note(0,route,1,49,255,false);
	stream.note(0,route,0,50,255,false);
	expect(0x903c7f00);
	expect(0x903d7f00);
	stream.stop();
	expect(0xfc000000);
	expect(0x803d0000);
	expect(0);
	CHECK(!stream.pop(msg));

	MidiStream inputOnly(true,false,2);
	inputOnly.start();
	inputOnly.pulse();
	inputOnly.stop();
	inputOnly.pulse();
	inputOnly.start(true);
	CHECK(!inputOnly.due(true));
	inputOnly.pulse();
	CHECK(inputOnly.due(false));
	inputOnly.tick();
	CHECK(!inputOnly.pop(msg));

	// A MIDI-only instrument can keep its PCM. Exercise a legacy
	// hybrid, a MIDI slot with no PCM, and a routed sample with PCM off.
	for (int mode : {0,1,2}) {
		const bool externalOnly=mode==1;
		Fixture b(1);
		b[68]=3; b[69]=8;
		if (externalOnly) b.dword(868,0);
		XModule m;
		CHECK(b.load(m)==MP_OK);
		CHECK(m.header.med.midi[0].channel==3 && m.header.med.midi[0].preset==8);
		CHECK(m.header.med.midiOnly(1)==externalOnly);
		if (mode==2) m.header.med.midi[0].midiOnly=true;
		m.header.med.midi[0].suppressOff=1;
		CHECK(m.prepareMEDEditor(m.header.channum));
		const char *out="milkyplay-midi.med";
		reserveOutput(out);
		CHECK(m.saveMEDModule(out)==MP_OK);
		CHECK(m.loadModule(out)==MP_OK);
		std::remove(out);
		auto &r=m.header.med.midi[0];
		CHECK(r.channel==3 && r.preset==8 && r.suppressOff==1);
		CHECK((m.header.smpnum==0)==externalOnly);
		CHECK(r.externalOnly()==(mode!=0));
		if (!externalOnly) CHECK(m.smp[0].getSampleValue(0)==42);
		r.suppressOff=0;
		struct Output : Paula {
			BlockTiming beginBlock(const TXMHeader *,unsigned,mp_uint32 &) override { return {1,true}; }
		} output;
		MixerProxyHardwareOut proxy(4,&output);
		MidiStream midi(true,true,1);
		PlayerSTD player(22050);
		player.setMidiStream(&midi);
		player.setBufferSize(512);
		CHECK(player.startPlaying(&m)==MP_OK);
		midi.start();
		auto mix=[&]() {
			CHECK(proxy.lock(512,8));
			player.mix(&proxy);
			proxy.unlock(NULL);
		};
		mix();
		CHECK(midi.pop(msg) && msg==0xfa000000 && !midi.pop(msg));
		midi.pulse();
		mix();
		CHECK(midi.pop(msg) && msg==0xf8000000);
		CHECK(midi.pop(msg) && msg==0xc2070000);
		CHECK(midi.pop(msg) && (msg>>16)==0x9230);
		CHECK(bool(output.voices&1)==(mode==0));
		mix();
		CHECK(!midi.pop(msg));
		// Keyboard auditions use the same route as the pattern.
		player.playNote(1,49,1,255);
		CHECK(midi.pop(msg) && msg==0x923c7f00);
		CHECK(player.isChannelPlaying(1)==(mode==0));
		player.playNote(1,XModule::NOTE_OFF,1);
		CHECK(midi.pop(msg) && msg==0x823c0000 && !midi.pop(msg));
		if (mode==2) {
			r.midiOnly=false;
			player.playNote(1,50,1,255);
			CHECK(player.isChannelPlaying(1) && midi.pop(msg) && msg==0x923d7f00);
			r.midiOnly=true;
			player.playNote(1,51,1,255);
			mix(); // Consume the mixer fade-off on the reused voice.
			CHECK(!player.isChannelPlaying(1));
			CHECK(midi.pop(msg) && msg==0x823d0000);
			CHECK(midi.pop(msg) && msg==0x923e7f00);
			player.playNote(1,XModule::NOTE_OFF,1);
			CHECK(midi.pop(msg) && msg==0x823e0000);
			player.setMidiStream(nullptr);
			player.playNote(1,49,1,255);
			CHECK(!player.isChannelPlaying(1));
			r.channel=0;
			player.playNote(1,49,1,255);
			CHECK(player.isChannelPlaying(1));
		}
		player.stopPlaying();
	}

	// Exercise both masks, including the boundary between slots 32
	// and 33. Saving without song info still preserves playback.
	Fixture many(1);
	many.resize(1600,0);
	many.dword(4,many.size());
	many.dword(24,1280);
	many[64+787]=63;
	for (unsigned i=0;i<63;++i) {
		many.dword(1280+4*i,1200);
		many[64+8*i+4]=3;
		many[64+8*i+6]=64;
	}
	XModule bank;
	CHECK(many.load(bank)==MP_OK);
	CHECK(bank.prepareMEDEditor(bank.header.channum));
	for (int i:{0,31,32,62}) bank.header.med.midi[i].midiOnly=true;
	const char *file="milkyplay-midi-bank.med";
	reserveOutput(file);
	CHECK(bank.saveMEDModule(file,false)==MP_OK);
	CHECK(bank.loadModule(file)==MP_OK);
	std::remove(file);
	CHECK(bank.header.insnum==63);
	for (int i=1;i<=63;++i) {
		CHECK(bank.header.med.midiOnly(i)==(i==1 || i==32 || i==33 || i==63));
		CHECK(bank.instr[i-1].samp);
	}
	CHECK(!bank.header.med.midiOnly(0) && !bank.header.med.midiOnly(64));
}

void testExternalRowLoop()
{
	Fixture b(1);
	b.word(962,3);
	b[64+769]=2;
	for (unsigned i=0;i<4;++i) {
		b[968+i*16]=i+1;
		b[969+i*16]=1;
		b[970+i*16]=b[971+i*16]=0;
	}
	XModule m;
	CHECK(b.load(m)==MP_OK);
	struct Output : Paula {
		BlockTiming beginBlock(const TXMHeader *,unsigned,mp_uint32 &) override { return {1,true}; }
	} output;
	MixerProxyHardwareOut proxy(4,&output);
	MidiStream stream(true,false,0);
	stream.rowsPerBeat=12;
	PlayerSTD player(22050);
	player.setMidiStream(&stream);
	player.setBufferSize(512);
	CHECK(player.startPlaying(&m)==MP_OK);
	player.setRepeat(false);
	player.restart(0,1);
	player.setRowLoop(0,1,2);
	stream.start();
	auto tick=[&]() {
		stream.pulse();
		CHECK(proxy.lock(512,8));
		player.mix(&proxy);
		proxy.unlock(NULL);
		return player.getRow();
	};
	for (int i=0;i<32;++i) CHECK(tick()==1+(i/2)%2);
	// Move the brace forward a row while still playing the first row.
	player.setRowLoop(0,2,2);
	CHECK(tick()==1 && tick()==1);
	for (int i=0;i<16;++i) CHECK(tick()==2+(i/2)%2);
	player.setRowLoop(0,0,0);
	// Ordinary playback must leave the external range behind.
	player.restart(0,1);
	stream.start();
	for (int i=0;i<6;++i) CHECK(tick()==1+i/2);
	player.stopPlaying();
}

void testMidiContinue()
{
	// Stop on arbitrary pulse boundaries. The last pulse may already
	// have started rendering, or still be in the same batch as Stop.
	for (unsigned ticks:{3u,6u,15u,24u,30u,64u,169u}) {
		MidiStream stream(true,true,2);
		unsigned played=0,clocks=0,msg;
		stream.start();
		for (unsigned n=1;n<=72;++n) {
			CHECK(stream.pop(msg) && msg==(n==1 ? 0xfa000000 : 0xfb000000));
			stream.pulse();
			if (n%2) {
				unsigned frames=16;
				if (stream.externalTick(ticks,48000,frames)) ++played;
			}
			while (stream.finishInputTick(ticks)) ++played;
			const unsigned offset=stream.resumeOffset();
			CHECK(played==(n*ticks+23)/24 && offset==played*24-n*ticks);
			stream.stop();
			while (stream.pop(msg) && msg==0xf8000000) ++clocks;
			CHECK(msg==0xfc000000 && clocks==(n+1)/2);
			stream.pulse(); // clocks received while stopped do not count
			stream.start(true,offset);
			unsigned frames=1024;
			CHECK(!stream.externalTick(ticks,48000,frames));
		}
	}

	Fixture b(1);
	b.word(962,3);
	b[64+769]=6;
	b[68]=3;
	XModule m;
	CHECK(b.load(m)==MP_OK);
	auto &pattern=m.phead[0];
	auto *first=pattern.patternData;
	auto *delayed=first+2+2*pattern.effnum;
	first[2]=first[3]=0;
	delayed[0]=first[0]+1;
	delayed[1]=first[1];
	delayed[2]=0x3d;
	delayed[3]=4;
	struct Output : Paula {
		BlockTiming beginBlock(const TXMHeader *,unsigned,mp_uint32 &) override { return {1,true}; }
	} output;
	MixerProxyHardwareOut proxy(4,&output);
	MidiStream stream(true,true,1);
	stream.rowsPerBeat=4;
	NoteEvents events;
	NoteEvents::Start note;
	PlayerSTD player(22050);
	player.setMidiStream(&stream);
	player.setNoteEvents(&events);
	player.setBufferSize(512);
	CHECK(player.startPlaying(&m)==MP_OK);
	auto mix=[&]() {
		CHECK(proxy.lock(512,8));
		player.mix(&proxy);
		proxy.unlock(nullptr);
	};
	// Seek halfway into a six-tick row. Do not send the first note
	// again. The delayed note must still play on tick four.
	CHECK(player.seekMidiRow(0,2)==0);
	mp_sint32 order,row,tick;
	player.getPosition(order,row,tick);
	CHECK(!order && !row && tick==3);
	CHECK(!stream.pendingOutput() && !events.pop(note));
	stream.start(true);
	unsigned msg;
	CHECK(stream.pop(msg) && msg==0xfb000000);
	stream.pulse(); mix();
	CHECK(stream.pop(msg) && msg==0xf8000000 && !stream.pop(msg) && !events.pop(note));
	stream.pulse(); mix();
	CHECK(stream.pop(msg) && msg==0xf8000000);
	CHECK(stream.pop(msg) && msg>>24==0x92);
	CHECK(events.pop(note) && note.channel==1 && !events.pop(note));
	stream.pulse();
	CHECK(player.finishMidiClock()==0);
	player.getPosition(order,row,tick);
	CHECK(!order && row==1 && !tick);
	player.restart(0,0);
	// A speed change on tick zero precedes the fractional seek.
	first[2]=0x0f; first[3]=5;
	CHECK(player.seekMidiRow(0,2)==12);
	player.getPosition(order,row,tick);
	CHECK(tick==3 && player.getSpeed()==5);
	player.stopPlaying();
}

void testOutputClock()
{
	static uint32_t now;
	auto micros=[]() { return now; };
	unsigned msg,delay;
	now=0xfffff000u;
	MidiStream stream(false,true,1,nullptr,micros);
	stream.start();
	CHECK(stream.pop(msg) && msg==0xfa000000);
	stream.beginOutputBuffer(0,480,24000,0);
	stream.beginTrackerTick(12,5000);
	MidiRoute routes[63]={};
	routes[0].channel=3;
	stream.note(0,routes,1,49,255,false);
	stream.endTrackerTick(12,5000,20000);
	CHECK(!stream.pop(msg,false,&delay) && delay==5000);
	now+=delay; // cross the 32-bit microsecond wrap
	CHECK(stream.pop(msg) && msg==0xf8000000);
	CHECK(stream.pop(msg) && (msg>>16)==0x923c);
	CHECK(!stream.pop(msg,true,&delay) && delay==10000);
	// A second AHI block rendered immediately follows the first in
	// sample time. Stop discards only clocks that have not fallen due.
	stream.beginOutputBuffer(0,480,24000,0);
	stream.beginTrackerTick(12,5000);
	stream.endTrackerTick(12,5000,20000);
	now+=10000;
	CHECK(stream.pop(msg) && msg==0xf8000000);
	CHECK(!stream.pop(msg,false,&delay) && delay==10000);
	stream.stop();
	CHECK(stream.pop(msg) && msg==0xfc000000);
	while (stream.pop(msg)) CHECK(msg!=0xf8000000);
	// The driver timestamp wins, including unconsumed frames from the
	// previous packet. No local scheduling on external MIDI clock input.
	stream.start();
	CHECK(stream.pop(msg) && msg==0xfa000000);
	stream.beginOutputBuffer(now+21000,512,48000,96);
	stream.beginTrackerTick(24,0);
	stream.endTrackerTick(24,0,20000);
	CHECK(!stream.pop(msg,false,&delay) && delay==23000);
	now+=delay;
	CHECK(stream.pop(msg) && msg==0xf8000000);
	stream.stop();
	while (stream.pop(msg)) {}
	stream.configure(true,1);
	stream.start();
	CHECK(!stream.timedOutput() && stream.pop(msg) && msg==0xfa000000);
	stream.pulse();
	unsigned frames=192;
	CHECK(stream.externalTick(24,48000,frames));
	CHECK(stream.pop(msg) && msg==0xf8000000);

	// Five timer packets per DMA interrupt. At 140 BPM, five ticks per
	// row, four rows per beat, each F8 is 312500/21 microseconds apart.
	Fixture b(1);
	b[970]=b[971]=0;
	XModule m;
	CHECK(b.load(m)==MP_OK);
	m.header.med={};
	m.header.medRowsPerBeat=0;
	m.header.tempo=5;
	m.header.speed=140;
	for (unsigned divide:{1u,2u}) {
		MidiStream out(false,true,divide,nullptr,micros);
		Paula dma;
		MixerProxyHardwareOut proxy(4,&dma);
		PlayerSTD player(22050);
		player.setMidiStream(&out);
		player.setBufferSize(512);
		CHECK(player.startPlaying(&m)==MP_OK);
		player.setRepeat(true);
		out.start();
		CHECK(out.pop(msg) && msg==0xfa000000);
		unsigned clocks=0,first=0;
		for (unsigned block=0;block<300;++block) {
			now=block*20000;
			CHECK(proxy.lock(512,8));
			player.mix(&proxy);
			proxy.unlock(nullptr);
			while (out.pendingOutput()) {
				if (!out.pop(msg,false,&delay)) {
					CHECK(delay>0);
					now+=delay;
					CHECK(out.pop(msg));
				}
				CHECK(msg==0xf8000000);
				if (!clocks) first=now;
				const int target=(clocks*divide*312500u+10)/21;
				CHECK(std::abs(int(now-first)-target)<=2);
				++clocks;
			}
		}
		CHECK(clocks*divide>=400 && clocks*divide<=405);
		player.stopPlaying();
	}
}

void testBeatClock()
{
	TXMHeader h={};
	CHECK(h.syncPeriod(125,6)==480000);
	CHECK(h.syncPeriod(125,3)==240000);
	CHECK(h.syncPeriod(125,3,8)==480000);
	h.med.channels=4;
	h.setMEDTempo(100,8);
	CHECK(h.speed==200 && h.syncTicks(6)==48);
	CHECK(h.syncPeriod(200,6)>599000 && h.syncPeriod(200,6)<601000);
	h.setMEDTempo(200,0);
	h.med.savedBeat=20;
	TXMPattern pattern={};
	mp_ubyte data[64*4]={};
	pattern.patternData=data;
	pattern.channum=pattern.effnum=1;
	pattern.rows=64;
	for (int i=0;i<64;i+=16) data[i*4]=36;
	h.med.detectedRows=pattern.regularPulse();
	CHECK(h.med.detectedRows==16 && h.syncTicks(4)==64);
	CHECK(h.speed==624 && h.syncPeriod(h.speed,4)==212107);
	CHECK(h.syncPeriod(h.speed,4,32)==424213);
	data[7*4]=48;
	CHECK(!pattern.regularPulse());

	for (unsigned ticks : {6u,16u,24u,48u,64u,169u}) {
		MidiStream stream(true,true,1);
		stream.start();
		const unsigned beats=64;
		unsigned tracker=0,clocks=0,msg;
		CHECK(stream.pop(msg) && msg==0xfa000000);
		for (unsigned i=0;i<24*beats;++i) {
			stream.measureClock(1000+i*20);
			stream.pulse();
			unsigned left=960;
			while (left) {
				unsigned frames=left;
				if (stream.externalTick(ticks,48000,frames)) ++tracker;
				CHECK(frames && frames<=left);
				left-=frames;
			}
			CHECK(stream.pop(msg) && msg==0xf8000000 && !stream.pop(msg));
			if ((i+1)%24==0) CHECK(tracker==(i+1)/24*ticks);
		}
		CHECK(stream.inputBPM(1000+24*beats*20)==125);
		CHECK(stream.inputBPM(2000+24*beats*20)==0);
		stream.stop();
		CHECK(stream.pop(msg) && msg==0xfc000000);
		stream.configure(false,1);
		stream.start();
		CHECK(stream.pop(msg) && msg==0xfa000000);
		for (unsigned i=0;i<ticks*beats;++i) {
			stream.beginTrackerTick(ticks,0);
			stream.endTrackerTick(ticks,0,20000);
			while (stream.pop(msg)) { CHECK(msg==0xf8000000); ++clocks; }
		}
		CHECK(clocks==beats*24);
	}
}

void testMEDMidiEffects()
{
	// MMD1 at two ticks per row. Include commands whose operands are
	// normally rescaled, discarded, or interpreted as portamento.
	const mp_ubyte rows[][4]={
		{1,1,5,7}, {0,0,0,0x80}, {0,0,4,0x3c}, {0,0,10,0x35},
		{0,0,13,0x40}, {0,0,14,0x41}, {0,0,1,2}, {0,0,2,1},
		{0,0,1,0}, {0,0,3,0x80}, {0,0,15,0xfa}, {0,0,15,0xfb},
		{2,1,12,32}, {0,0,0,0}
	};
	for (bool externalOnly : {true,false}) {
		Fixture b(1);
		b[68]=3; b[70]=48; b[64+767]=16; b[64+769]=2;
		if (externalOnly) b.dword(868,0);
		b.word(962,13);
		for (unsigned r=0;r<14;++r) std::memcpy(b.data()+968+r*16,rows[r],4);
		XModule m;
		CHECK(b.load(m)==MP_OK);
		CHECK(m.prepareMEDEditor(m.header.channum));
		const char *file="milkyplay-controls.med";
		reserveOutput(file);
		CHECK(m.saveMEDModule(file)==MP_OK);
		CHECK(m.loadModule(file)==MP_OK);
		std::remove(file);
		if (externalOnly) CHECK(m.header.med.midi[0].volume()==48);
		else {
			const char *xm="milkyplay-vibrato.xm";
			reserveOutput(xm);
			CHECK(m.saveExtendedModule(xm)==MP_OK);
			XModule pcm;
			CHECK(pcm.loadModule(xm)==MP_OK);
			std::remove(xm);
			const auto *fx=pcm.phead[0].patternData+2*6*pcm.phead[0].channum+4;
			CHECK(fx[0]==4 && fx[1]==0x3f);
		}

		struct Output : Paula {
			BlockTiming beginBlock(const TXMHeader *,unsigned,mp_uint32 &) override { return {1,true}; }
		} output;
		MixerProxyHardwareOut proxy(4,&output);
		MidiStream stream(true,true,0);
		stream.rowsPerBeat=12; // isolate effects at one clock per tick (two ticks per row)
		PlayerSTD player(22050);
		player.setMidiStream(&stream);
		player.setBufferSize(512);
		CHECK(player.startPlaying(&m)==MP_OK);
		stream.start();
		auto tick=[&](unsigned a=0,unsigned b=0) {
			stream.pulse();
			CHECK(proxy.lock(512,8));
			player.mix(&proxy);
			proxy.unlock(NULL);
			unsigned msg;
			if (a) CHECK(stream.pop(msg) && msg==a);
			if (b) CHECK(stream.pop(msg) && msg==b);
			CHECK(!stream.pop(msg));
		};
		tick(0x92305f00); tick();
		tick(0xb2070000); tick();
		tick(0xb2013c00); tick();
		tick(0xa2303500); tick();
		tick(0xd2400000); tick();
		tick(0xb20a4100); tick();
		tick(0xe2104000); tick(0xe2204000);
		tick(0xe2184000); tick(0xe2104000);
		tick(0xe2004000); tick();
		tick(0xe2000000); tick();
		tick(0xb2407f00); tick();
		tick(0xb2400000); tick();
		tick(0x82300000,0x92313f00);
		player.stopPlaying();
	}

	// Two SoundStudio pages in one cell. Selection must precede value.
	Fixture pair(3);
	pair[68]=1;
	pair[970]=5; pair[971]=0x5c;
	pair.dword(964,1000); pair.dword(1012,1040);
	pair.word(1040,1); pair.dword(1044,1060); pair[1061]=0x80;
	XModule pages;
	CHECK(pair.load(pages)==MP_OK);
	CHECK(pages.prepareMEDEditor(pages.header.channum));
	const char *out="milkyplay-paired.med";
	reserveOutput(out);
	CHECK(pages.saveMEDModule(out)==MP_OK && pages.loadModule(out)==MP_OK);
	std::remove(out);
	const auto *cell=pages.phead[0].patternData;
	CHECK(pages.phead[0].effnum==2 && cell[2]==MEDEffect::Base+5 && cell[3]==0x5c);
	CHECK(cell[4]==MEDEffect::Base && cell[5]==0x80);

	MidiRoute routes[63]={};
	routes[0]={1,0,0,0,false};
	routes[1]={16,0,0,0,false};
	MidiStream stream(false,true,0);
	unsigned msg;
	auto expect=[&](unsigned word) { CHECK(stream.pop(msg) && msg==word); };
	stream.start();
	stream.note(0,routes,1,0,255,false);
	stream.note(1,routes,2,0,255,false);
	stream.note(2,routes,1,0,255,false);
	stream.medEffect(0,routes,5,0x5c,true);
	stream.medEffect(1,routes,5,0x40,true);
	stream.medEffect(2,routes,0,1,true);
	expect(0xb05c0100);
	stream.medEffect(1,routes,0,0x7f,true);
	expect(0xbf407f00);
	stream.medEffect(0,routes,3,0x7f,true);
	expect(0xe0407f00);
	stream.medEffect(2,routes,1,255,false);
	expect(0xe07f7f00);
	stream.medEffect(1,routes,0x13,0x80,true);
	expect(0xef000000);
	stream.medEffect(1,routes,2,1,false);
	expect(0xef000000);
	stream.medEffect(1,routes,0x17,92,true);
	expect(0xbf075c00);
	stream.medEffect(1,routes,0x0a,12,true); // no sounding key
	stream.medEffect(1,routes,4,128,true);
	stream.medEffect(1,routes,0x0d,255,true);
	stream.medEffect(1,routes,0,0,true);
	stream.stop();
	expect(0xe0004000);
	expect(0xbf400000);
	expect(0xef004000);
	CHECK(!stream.pop(msg));
}

void testMidiEffectReset()
{
	MidiRoute routes[63]={};
	routes[0]={3,8,0,0,false};
	MidiStream stream(true,true,2);
	unsigned msg;
	auto expect=[&](unsigned word) { CHECK(stream.pop(msg,false) && msg==word); };
	auto reset=[&]() {
		for (unsigned ch=0;ch<16;++ch) {
			expect(0xe0004000u+(ch<<24));
			expect(0xb0010000u+(ch<<24));
		}
	};
	stream.start();
	stream.tick();
	stream.changePreset(0,1,13);
	stream.note(0,routes,1,49,255,false);
	stream.medEffect(0,routes,3,1,true);
	stream.medEffect(0,routes,4,50,true);
	stream.medEffect(0,routes,0x0f,0xfa,true);
	expect(0xfa000000);
	expect(0xf8000000);
	expect(0xc20c0000);
	expect(0x923c7f00);
	expect(0xe2404000);
	expect(0xb2013200);
	expect(0xb2407f00);
	stream.requestEffectReset();
	stream.requestEffectReset();
	CHECK(!stream.pendingOutput());
	stream.serviceEffectReset();
	stream.serviceEffectReset();
	stream.tick(); // divided clock phase survives
	CHECK(stream.activeClock());
	reset();
	CHECK(!stream.pendingOutput());
	stream.tick();
	expect(0xf8000000);
	// A relative bend starts at centre. Preset 13 is resent on the
	// next note even though track 0 keeps sounding on that channel.
	stream.medEffect(0,routes,1,1,false);
	expect(0xe2084000);
	stream.note(1,routes,1,50,255,false);
	expect(0xc20c0000);
	expect(0x923d7f00);
	stream.stop();
	expect(0xfc000000);
	expect(0x823c0000);
	expect(0x823d0000);
	expect(0xb2400000);
	expect(0xe2004000);
	CHECK(!stream.pendingOutput());

	// Queue pressure must neither split the reset nor force a Stop.
	stream.start();
	for (int i=0;i<510;++i) stream.tick();
	stream.requestEffectReset();
	stream.serviceEffectReset();
	expect(0xfa000000);
	stream.serviceEffectReset();
	for (int i=0;i<255;++i) expect(0xf8000000);
	reset();
	CHECK(!stream.overflowed() && !stream.pendingOutput());
	MidiStream disabled(false,false,0);
	disabled.requestEffectReset();
	disabled.output=true;
	disabled.serviceEffectReset();
	CHECK(!disabled.pendingOutput());

	// Stop cancels future clock events but must preserve an explicit
	// controller reset, even if it was queued behind a future pulse.
	MidiStream timed(false,true,1,nullptr,[]() -> uint32_t { return 100; });
	timed.start();
	CHECK(timed.pop(msg) && msg==0xfa000000);
	timed.tick(true,5000);
	timed.requestEffectReset();
	timed.serviceEffectReset();
	timed.tick(true,6000);
	timed.stop();
	for (unsigned ch=0;ch<16;++ch) {
		CHECK(timed.pop(msg) && msg==0xe0004000u+(ch<<24));
		CHECK(timed.pop(msg) && msg==0xb0010000u+(ch<<24));
	}
	CHECK(timed.pop(msg) && msg==0xfc000000 && !timed.pendingOutput());
}

void testMEDChordEntry()
{
	MEDChordEntry chord;
	const int midi=MEDChordEntry::MidiBase;
	CHECK(chord.release(0)==-1);
	CHECK(chord.press(60,3)==3);
	CHECK(chord.press(midi+60,4)==3);
	CHECK(chord.release(61)==-1);
	CHECK(chord.release(midi+60)==3);
	CHECK(chord.press(midi+127,5)==5);
	CHECK(chord.release(60)==-1);
	CHECK(chord.release(midi+127)==5);
	CHECK(chord.release(midi+127)==-1);
	CHECK(chord.press(midi,0)==0);
	chord.cancel();
	CHECK(chord.release(midi)==-1);
	CHECK(chord.press(255,1)==1 && chord.release(255)==1);

	MEDPageState page;
	page.selectedTracks.reset(1);
	CHECK(page.nextChordTrack(chord,60,0,4)==2);
	CHECK(page.nextChordTrack(chord,midi+60,2,4)==3);
	CHECK(page.finishChordTrack(chord,61,3,4)==-1);
	CHECK(page.finishChordTrack(chord,60,3,4)==0);
	CHECK(page.finishChordTrack(chord,midi+60,0,4)==-1);
	// A released chord remembers only tracks that received notes. Later
	// selection changes must not extend it to tracks 1 or 3.
	CHECK(chord.heldTracks().count()==2 && chord.heldTracks()[0] && chord.heldTracks()[2]);
	page.selectedTracks.set();
	TXMPattern pattern={};
	pattern.channum=4;
	pattern.rows=3;
	pattern.effnum=3;
	mp_ubyte data[3][4][8];
	memset(data,0x55,sizeof(data));
	pattern.patternData=&data[0][0][0];
	CHECK(!MEDMappedCell::holdChord(pattern,3,7,4,chord.heldTracks()));
	CHECK(!MEDMappedCell::holdChord(pattern,1,0,4,chord.heldTracks()));
	CHECK(MEDMappedCell::holdChord(pattern,1,7,4,chord.heldTracks()));
	CHECK(MEDMappedCell::holdChord(pattern,2,63,2,chord.heldTracks()));
	for (int row=0;row<3;++row) for (int c=0;c<4;++c) {
		const bool hold=(row==1 && (c==0 || c==2)) || (row==2 && c==0);
		CHECK(data[row][c][0]==(hold ? 0 : 0x55));
		CHECK(data[row][c][1]==(hold ? (row==1 ? 7 : 63) : 0x55));
		for (int j=2;j<8;++j) CHECK(data[row][c][j]==0x55);
	}
	page.selectedTracks.reset(1);
	page.chordReset=false;
	CHECK(page.nextChordTrack(chord,midi+60,3,4)==0);
	CHECK(chord.heldTracks().count()==1 && chord.heldTracks()[3]);
	CHECK(page.nextChordTrack(chord,60,0,4)==2);
	CHECK(page.finishChordTrack(chord,midi+60,2,4)==2);
	CHECK(page.finishChordTrack(chord,60,2,4)==-1);
	page.selectedTracks.reset();
	CHECK(page.nextChordTrack(chord,60,3,4)==3);
	CHECK(page.finishChordTrack(chord,60,0,2)==-1);
	chord.cancel();
	CHECK(!MEDMappedCell::holdChord(pattern,0,1,4,chord.heldTracks()));

	// Clearing a song starts at track zero with every track eligible again.
	page.firstTrack=16;
	page.volumeTrack=17;
	page.estimate=45;
	page.afterLast=true;
	page.trans.picking=1;
	page.resetDocumentState();
	CHECK(page.selectedTracks.all() && page.firstTrack==0 && page.volumeTrack==0);
	CHECK(page.estimate==-1 && !page.afterLast && !page.trans.picking);
	CHECK(!page.chordReset && page.nextChordTrack(chord,60,0,4)==1);
}

void testMEDInputMap()
{
	using Map=MEDInputMap;
	using Editor=MEDMapEditor;
	using Bytes=std::vector<unsigned char>;
	const char *path="milkyplay-input.map";
	reserveOutput(path);
	Map original;
	Editor editor(original);
	CHECK(!editor.exists() && !editor.enabled(Editor::Save) && editor.enabled(Editor::Load));
	editor.action(Editor::New);
	CHECK(editor.exists() && editor.changed() && !editor.enabled(Editor::New));
	editor.change(0,48);
	editor.change(1,Map::PlaySong);
	CHECK(editor.entry().function==Map::PlaySong && !original.active);
	CHECK(editor.save(path));
	Bytes fixture={'M','M','P','0'};
	for (unsigned i=0;i<128;++i)
		fixture.insert(fixture.end(),{0,Map::Byte(i==48),Map::Byte(i+1),0,0,0,0,63,255,255});
	Bytes result(fixture.size());
	FILE *f=std::fopen(path,"rb");
	CHECK(f && std::fread(result.data(),1,result.size(),f)==1284);
	CHECK(std::fgetc(f)==EOF && !std::fclose(f) && result==fixture);
	Editor loaded(original);
	{
		XMFile input(path);
		CHECK(loaded.load(input));
	}
	loaded.publish(original);
	CHECK(!original.active && !original.lookup(48));
	original.active=true;
	CHECK(!original.lookup(-1) && !original.lookup(128) && !original.lookup(127));
	CHECK(original.lookup(48) && original.lookup(48)->function==Map::PlaySong);
	for (int i=0;i<=Map::LastRow;++i) CHECK(*Map::label(Map::Function(i)));
	// Reject bad and truncated records without replacing pending edits.
	auto rejected=[&](Bytes bytes) {
		FILE *out=std::fopen(path,"wb");
		CHECK(out && std::fwrite(bytes.data(),1,bytes.size(),out)==bytes.size() && !std::fclose(out));
		XMFile file(path);
		CHECK(!editor.load(file) && editor.entry().function==Map::PlaySong);
	};
	Bytes bad=fixture;
	bad[0]='X';
	rejected(bad);
	bad=fixture;
	bad[4+127*10+1]=23;
	rejected(bad);
	bad=fixture;
	bad.pop_back();
	rejected(bad);
	std::remove(path);

	editor.action(Editor::RestoreNote);
	CHECK(editor.entry().identity(48));
	editor.change(2,25);
	editor.change(3,3);
	editor.change(4,0x10);
	editor.change(5,0x05);
	editor.action(Editor::Masks);
	editor.change(5,0xf0);
	CHECK(editor.entry().merge(3,0xa1)==0xa5);
	TXMHeader h={};
	h.med.noteOffset=36;
	TXMPattern p={};
	p.channum=1;
	p.effnum=3;
	p.rows=1;
	unsigned char slot[]={37,1,0xc,127,MEDEffect::Dump,0xa1,0x1c,5};
	p.patternData=slot;
	int note=MEDMappedCell::pitch(h,editor.entry(),48,37);
	CHECK(note==61 && MEDMappedCell::keyboardKey(h,note)==24);
	CHECK(!MEDMappedCell::write(h,p,1,0,editor.entry(),note,2));
	CHECK(MEDMappedCell::write(h,p,0,0,editor.entry(),note,2));
	CHECK(slot[0]==61 && slot[1]==3 && slot[2]==0xc && slot[3]==127);
	CHECK(slot[4]==MEDEffect::Dump && slot[5]==0xa5 && slot[6]==0x1c && slot[7]==5);
	editor.action(Editor::Reset);
	CHECK(editor.entry().identity(48));
	CHECK(MEDMappedCell::pitch(h,editor.entry(),48,37)==37);
	editor.change(2,127);
	editor.change(3,32);
	CHECK(MEDMappedCell::pitch(h,editor.entry(),48,37)==0);
	slot[1]=35;
	CHECK(MEDMappedCell::write(h,p,0,0,editor.entry(),0,1));
	CHECK(slot[0]==61 && slot[1]==32 && slot[4]==MEDEffect::Dump && slot[5]==0xa5);
	CHECK(!MEDMappedCell::clearNote(p,1,0,0));
	CHECK(!MEDMappedCell::clearNote(p,0,1,0));
	CHECK(!MEDMappedCell::clearNote(p,0,0,256));
	CHECK(MEDMappedCell::clearNote(p,0,0,77));
	CHECK(slot[0]==0 && slot[1]==77);
	CHECK(MEDMappedCell::clearNote(p,0,0,0));
	CHECK(slot[0]==0 && slot[1]==0 && slot[2]==0xc && slot[3]==127);
	CHECK(slot[4]==MEDEffect::Dump && slot[5]==0xa5 && slot[6]==0x1c && slot[7]==5);
	unsigned char cells[4*sizeof(slot)];
	std::memset(cells,0xa5,sizeof(cells));
	p.rows=p.channum=2;
	p.patternData=cells;
	CHECK(!MEDMappedCell::clearCell(p,-1,1) && !MEDMappedCell::clearCell(p,0,2));
	CHECK(MEDMappedCell::clearCell(p,0,1));
	for (unsigned i=0;i<sizeof(cells);++i)
		CHECK(cells[i]==(i/sizeof(slot)==2 ? 0 : 0xa5));
	editor.action(Editor::Delete);
	CHECK(!editor.exists() && !editor.save(path) && original.lookup(48));
}

void testMEDMessageFile()
{
	using Editor=MEDMessageEditor;
	using Bytes=MEDMessageFile::Bytes;
	const char *path="milkyplay-dump.msg";
	const Bytes original={0xb2,10,33,7,64,0xf0,0x7d,1,2,3,0xf7};
	const Bytes extension={'N','a','m','e',0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,0x99};
	Editor::Bank bank(1);
	bank[0].data=original;
	bank[0].extension=extension;
	Editor editor(bank);
	reserveOutput(path);
	CHECK(!editor.transfer(Editor::SaveFile,path) && !editor.changed());

	// v4 writes no length for the outer stream, no name and no odd-byte
	// padding. Check against bytes independent of the import implementation.
	Bytes expected={'M','D','U','0','D','A','T','A',0,0,0,11};
	expected.insert(expected.end(),original.begin(),original.end());
	FILE *f=std::fopen(path,"rb");
	Bytes actual(expected.size());
	CHECK(f && std::fread(actual.data(),1,actual.size(),f)==expected.size());
	CHECK(std::fgetc(f)==EOF && !std::fclose(f) && actual==expected);
	CHECK(!editor.transfer(Editor::LoadNew,path) && editor.count()==2);
	auto fixture=[&](const Bytes &bytes) {
		FILE *out=std::fopen(path,"wb");
		CHECK(out && std::fwrite(bytes.data(),1,bytes.size(),out)==bytes.size() && !std::fclose(out));
	};
	editor.action(Editor::Previous);
	fixture({'M','D','U','0','D','A','T','A',0,0,0,1,0xf6,
	         'X','T','R','A',0,0,0,1,5,'D','A','T','A',0,0,0,3,0xb2,10,52});
	CHECK(!editor.transfer(Editor::LoadHere,path));
	for (Bytes broken : std::initializer_list<Bytes>{
		{'M','M','D','0'}, {'M','D','U','0'}, {'M','D','U','0','D'},
		{'M','D','U','0','D','A','T','A',0,0,0,0},
		{'M','D','U','0','D','A','T','A',0,0,0,3,0xb2,10},
		{'M','D','U','0','X','T','R','A',255,255,255,255},
		{'M','D','U','0','D','A','T','A',0,0,0,1,0xf6,'D','A'}
	}) {
		fixture(broken);
		CHECK(editor.transfer(Editor::LoadNew,path) && editor.count()==2);
		CHECK(editor.transfer(Editor::LoadHere,path));
	}
	CHECK(bank.size()==1 && bank[0].data==original);
	Editor::Bank replacement(editor.count());
	editor.publish(replacement);
	CHECK(bank[0].data==Bytes({0xb2,10,52}) && bank[0].extension==extension);
	CHECK(bank[1].data==original && bank[1].extension==Bytes(Editor::NameSize,0));

	Editor::Bank empty;
	Editor first(empty);
	CHECK(first.enabled(Editor::LoadNew) && !first.enabled(Editor::LoadHere) && !first.enabled(Editor::SaveFile));
	Bytes max(65536,0xf6);
	CHECK(MEDMessageFile::save(path,max));
	CHECK(!MEDMessageFile::save(path,Bytes()) && !MEDMessageFile::save(path,Bytes(65537)));
	CHECK(!first.transfer(Editor::LoadNew,path));
	Editor::Bank destination(first.count());
	first.publish(destination);
	CHECK(empty.size()==1 && empty[0].data==max);
	std::remove(path);
}

void testMEDMidiCapture()
{
	using Editor=MEDMessageEditor;
	using Byte=MEDMidiDump::Byte;
	using Bytes=std::vector<Byte>;
	const Bytes original={0xb2,10,33,7,64,0xf0,0x7d,1,2,3,0xf7};
	const Bytes extension={'N','a','m','e',0,42};
	Editor::Bank bank(1);
	bank[0].data=original;
	bank[0].extension=extension;
	Editor disabled(bank,false);
	CHECK(!disabled.beginCapture() && !disabled.enabled(Editor::AutoStop));
	Editor draft(bank);
	const Byte controller[]={0xb2,10,49},clock[]={0xf8},program[]={0xc1,5};
	auto packet=[](Byte *to,unsigned room) {
		const Byte data[]={0xf0,0x7d,65,66,67,0xf7};
		unsigned count=std::min(room,6u);
		std::copy_n(data,count,to);
		return count;
	};
	auto *take=draft.beginCapture();
	CHECK(take && take->limit()==original.size() && !draft.beginCapture());
	CHECK(!draft.enabled(Editor::Remove) && !draft.enabled(Editor::SaveFile));
	draft.action(Editor::ClearBytes);
	take->message(clock,1);
	CHECK(!take->count() && draft.endCapture(true) && !draft.changed());
	take=draft.beginCapture();
	take->message(controller,3);
	CHECK(!draft.endCapture(false) && !draft.changed());
	take=draft.beginCapture();
	take->sysEx([](Byte *to,unsigned) { to[0]=0xf0; to[1]=0x7d; to[2]=1; return 3; });
	CHECK(take->finished() && draft.endCapture(true) && !draft.changed());
	take=draft.beginCapture();
	take->message(controller,3);
	take->inputError();
	CHECK(draft.endCapture(true) && !draft.changed());
	take=draft.beginCapture();
	take->message(controller,3);
	take->message(clock,1);
	take->sysEx(packet);
	take->message(program,2);
	CHECK(take->finished() && take->count()==9 && !draft.endCapture(true));
	CHECK(draft.changed() && bank[0].data==original);
	draft.action(Editor::AutoStop);
	take=draft.beginCapture();
	take->sysEx(packet);
	CHECK(!take->finished());
	take->sysEx(packet);
	CHECK(take->finished() && draft.endCapture(true));
	char text[48];
	draft.format(Editor::Hex,text,sizeof(text));
	CHECK(!strcmp(text,"B20A 31F0 7D41 4243 F7"));
	take=draft.beginCapture();
	take->message(program,2);
	CHECK(!draft.endCapture(true));
	draft.format(Editor::Hex,text,sizeof(text));
	CHECK(!strcmp(text,"C105 31F0 7D41 4243 F7"));
	take=draft.beginCapture();
	take->sysEx(packet);
	take->message(controller,3);
	CHECK(take->finished() && !draft.endCapture(true));
	draft.action(Editor::AutoStop);
	take=draft.beginCapture();
	take->message(program,2);
	CHECK(!take->finished() && !draft.endCapture(true));
	Editor::Bank replacement(1);
	draft.publish(replacement);
	CHECK(bank[0].data==Bytes(program,program+2) && bank[0].extension==extension);
	Editor again(bank);
	take=again.beginCapture();
	take->message(controller,3);
	CHECK(take->finished() && again.endCapture(true) && !again.changed());
	again.action(Editor::ClearBytes);
	again.format(Editor::Hex,text,sizeof(text));
	CHECK(!strcmp(text,"0000") && bank[0].data[0]==0xc1);

	Bytes bytes(Editor::MaxBytes);
	MEDMidiCapture maximum(bytes,true);
	maximum.sysEx([](Byte *to,unsigned room) {
		to[0]=0xf0; to[1]=0x7d; to[room-1]=0xf7;
		return room;
	});
	CHECK(maximum.finished() && !maximum.finish(bytes));
	CHECK(bytes.size()==65536 && bytes.front()==0xf0 && bytes.back()==0xf7);
}

void testMEDMessageEditor()
{
	using Editor=MEDMessageEditor;
	bool seen[Editor::Items]={};
	for (const auto &spec:Editor::layout()) {
		CHECK(spec.id>=0 && spec.id<Editor::Items && !seen[spec.id]);
		seen[spec.id]=true;
		CHECK(spec.x>=0 && spec.x+spec.width<=304 && spec.y>=0 && spec.y<Editor::LayoutRows);
	}
	struct Form {
		char text[Editor::Fields][48];
		const char *fields[Editor::Fields];
		void load(const Editor &editor)
		{
			for (int i=0;i<Editor::Fields;++i) {
				editor.format(i,text[i],sizeof(text[i]));
				fields[i]=text[i];
			}
		}
	} form;
	Editor::Bank bank;
	Editor draft(bank);
	CHECK(!draft.changed() && !draft.enabled(Editor::Remove));
	draft.action(Editor::Append);
	form.load(draft);
	form.fields[Editor::Name]="Controller and SysEx";
	form.fields[Editor::Hex]="b2 0a 21 07 40 f07d01f7";
	form.fields[Editor::Hex+1]="a";
	CHECK(draft.read(form.fields));
	form.fields[Editor::Hex+1]="XY";
	CHECK(draft.read(form.fields));
	form.load(draft);
	CHECK(!strcmp(form.fields[Editor::Hex],"0000 0000 0000 0000") && !*form.fields[Editor::Name]);
	form.fields[Editor::Name]="Controller and SysEx";
	form.fields[Editor::Hex]="b2 0a 21 07 40 f07d01f7";
	form.fields[Editor::Offset]="2";
	CHECK(!draft.read(form.fields));
	draft.action(Editor::AddByte);
	form.load(draft);
	CHECK(!strcmp(form.fields[Editor::Hex],"B20A 0021 0740 F07D 01F7"));
	draft.action(Editor::RemoveByte);
	draft.action(Editor::Insert);
	draft.action(Editor::Following);
	form.load(draft);
	CHECK(!strcmp(form.fields[Editor::Number],"2") && !strcmp(form.fields[Editor::Length],"9"));
	draft.action(Editor::Previous);
	draft.action(Editor::Remove);
	CHECK(bank.empty() && draft.count()==1);
	Editor::Bank replacement(draft.count());
	draft.publish(replacement);
	CHECK(bank.size()==1 && bank[0].valid() && bank[0].extension.size()==20);
	CHECK(!memcmp(bank[0].extension.data(),"Controller and SysEx",20));
	{
		Editor cancel(bank);
		cancel.action(Editor::Remove);
		CHECK(cancel.count()==0);
	}
	CHECK(bank.size()==1 && bank[0].valid());
	Editor large(bank);
	form.load(large);
	form.fields[Editor::Length]="65537";
	CHECK(large.read(form.fields));
	form.fields[Editor::Length]="65536";
	CHECK(!large.read(form.fields) && !large.enabled(Editor::AddByte));
	large.turn(1);
	form.load(large);
	CHECK(!strcmp(form.fields[Editor::Offset],"16"));
	form.fields[Editor::Offset]="65535";
	CHECK(!large.read(form.fields) && !large.enabled(Editor::RemoveByte));
	form.load(large);
	CHECK(!strcmp(form.fields[Editor::Offset],"65535") && large.page()+1==large.pages());
	CHECK(!strcmp(form.fields[Editor::Hex+4],"0000 0000 0000 0000 0000 0000 0000 0000"));
	form.fields[Editor::Hex+4]="0000 0000 0000 0000 0000 0000 0000 00F7";
	CHECK(!large.read(form.fields));
	form.load(large);
	form.fields[Editor::Length]="9";
	CHECK(!large.read(form.fields) && large.page()==0);
	form.load(large);
	CHECK(!strcmp(form.fields[Editor::Hex],"B20A 2107 40F0 7D01 F7"));
	for (unsigned i=1;i<=256;++i) large.action(Editor::Append);
	CHECK(large.count()==256 && !large.enabled(Editor::Insert));
	char description[80];
	large.describe(description,sizeof(description));
	CHECK(strstr(description,"10FF / YFF"));
	Editor::Bank extended(257);
	Editor preserve(extended);
	preserve.action(Editor::Remove);
	CHECK(!preserve.changed() && !preserve.enabled(Editor::Append));
}

void testMEDMidiMessages()
{
	// MMD1 expansion with an empty slot and a named message using running
	// status followed by a non-commercial SysEx packet.
	Fixture b(1);
	b.resize(1536);
	b.dword(4,b.size());
	b[68]=3; b[69]=8;
	b.dword(32,1240); b.dword(1240+52,1340);
	b.word(1340,2); b.dword(1352,1360);
	b.dword(1364,1400); b.word(1368,22);
	std::memcpy(b.data()+1370,"Local MIDI test",15);
	b[1391]=0x42;
	const std::vector<mp_ubyte> payload={0xb2,10,33,7,64,0xf0,0x7d,1,2,3,0xf7};
	b.dword(1360,payload.size());
	std::copy(payload.begin(),payload.end(),b.begin()+1400);
	b[970]=0x1c; b[971]=9;     // program on the note row
	b[974]=0x10; b[975]=1;     // dump on a different, empty track
	b[64+769]=1;
	b.word(962,4);
	b[986]=0x1c; b[987]=18;   // effect-only, inherited instrument
	b[1000]=2;
	b[1016]=3; b[1018]=0x1c; // 1C00 leaves current hardware program alone

	XModule m;
	CHECK(b.load(m)==MP_OK && m.medDumps.size()==2 && !m.sendMEDDumps);
	CHECK(m.medDumps[0].data.empty() && m.medDumps[1].data==payload);
	CHECK(m.prepareMEDEditor(m.header.channum));
	CHECK(m.medDumps.size()==2 && m.medDumps[1].data==payload);
	const char *out="milkyplay-dumps.med";
	reserveOutput(out);
	m.sendMEDDumps=true;
	CHECK(m.saveMEDModule(out,false)==MP_OK && m.loadModule(out)==MP_OK);
	std::remove(out);
	CHECK(!m.sendMEDDumps && m.medDumps.size()==2);
	const auto &dump=m.medDumps[1];
	CHECK(dump.data==payload && dump.extension.size()==22);
	CHECK(!std::memcmp(dump.extension.data(),b.data()+1370,22));
	static std::vector<unsigned> received;
	static std::vector<mp_ubyte> sysex;
	auto message=[](unsigned msg) { received.push_back(msg); };
	auto exclusive=[](const mp_ubyte *bytes,unsigned size) { sysex.assign(bytes,bytes+size); };
	CHECK(dump.sendMessages(message,exclusive));
	CHECK(received.size()==2 && received[0]==0xb20a2100 && received[1]==0xb2074000);
	CHECK(sysex.size()==6 && std::equal(sysex.begin(),sysex.end(),payload.begin()+5));
	received.clear();
	sysex.clear();
	MEDMidiDump bad;
	bad.data=payload;
	bad.data.pop_back();
	CHECK(!bad.sendMessages(message,exclusive) && received.empty() && sysex.empty());
	bad.data={0xf0,0x7d,0x80,0xf7};
	CHECK(!bad.sendMessages(message,exclusive));
	bad.data={0xb0,0x10};
	CHECK(!bad.sendMessages(message,exclusive));
	bad.data={0x01,0x02};
	CHECK(!bad.sendMessages(message,exclusive));

	for (bool enabled : {false,true}) {
		m.sendMEDDumps=enabled;
		struct Output : Paula {
			BlockTiming beginBlock(const TXMHeader *,unsigned,mp_uint32 &) override { return {1,true}; }
		} output;
		MixerProxyHardwareOut proxy(4,&output);
		MidiStream stream(true,true,0);
		stream.rowsPerBeat=24; // one tick per row, one clock per tick
		PlayerSTD player(22050);
		player.setMidiStream(&stream);
		player.setBufferSize(512);
		CHECK(player.startPlaying(&m)==MP_OK);
		stream.start();
		auto tick=[&]() {
			stream.pulse();
			CHECK(proxy.lock(512,8));
			player.mix(&proxy);
			proxy.unlock(NULL);
		};
		unsigned msg;
		auto expect=[&](unsigned word) { CHECK(stream.pop(msg) && msg==word); };
		tick();
		if (enabled) expect((MidiStream::DumpRequest<<24)|(1<<16));
		expect(0xc2080000);
		expect(0x92307f00);
		tick();
		CHECK(!stream.pop(msg));
		tick();
		expect(0x82300000);
		expect(0xc2110000);
		expect(0x92317f00);
		tick();
		expect(0x82310000);
		expect(0x92327f00);
		// PlayerController resets the running song with restart on Stop.
		player.restart();
		expect(0x82320000);
		if (enabled) expect(MidiStream::EndDumps<<24);
		CHECK(!stream.pop(msg));
		CHECK(m.header.med.midi[0].preset==8);
		stream.note(0,m.header.med.midi,1,37,255,false);
		expect(0xc2070000);
		player.stopPlaying();
	}

	// Edit an imported stream while retaining unknown extension bytes.
	MEDMessageEditor editor(m.medDumps);
	editor.action(MEDMessageEditor::Following);
	char text[MEDMessageEditor::Fields][48];
	const char *fields[MEDMessageEditor::Fields];
	for (int i=0;i<MEDMessageEditor::Fields;++i) {
		editor.format(i,text[i],sizeof(text[i]));
		fields[i]=text[i];
	}
	CHECK(!editor.read(fields) && !editor.changed());
	fields[MEDMessageEditor::Name]="New name";
	fields[MEDMessageEditor::Hex]="B2 0A 31";
	CHECK(!editor.read(fields) && m.medDumps[1].data==payload);
	MEDMessageEditor::Bank replacement(editor.count());
	editor.publish(replacement);
	reserveOutput(out);
	CHECK(m.saveMEDModule(out,false)==MP_OK && m.loadModule(out)==MP_OK);
	std::remove(out);
	CHECK(!m.sendMEDDumps && m.medDumps.size()==2);
	auto updated=payload;
	updated[2]=0x31;
	CHECK(m.medDumps[1].data==updated && m.medDumps[1].extension.size()==22);
	CHECK(!memcmp(m.medDumps[1].extension.data(),"New name",9) && m.medDumps[1].extension[21]==0x42);

	b.dword(1360,0xffffffff);
	CHECK(b.load(m)!=MP_OK);
	b.dword(1360,10); b.dword(1364,b.size()-1);
	CHECK(b.load(m)!=MP_OK);
	b.dword(1364,1400); b.word(1368,0xffff);
	CHECK(b.load(m)!=MP_OK);
	b.word(1340,0xffff);
	CHECK(b.load(m)!=MP_OK);
}

void testClassicMeters()
{
	using namespace TrackerActions;
	NoteEvents events;
	NoteEvents::Start note;
	CHECK(!events.pop(note));
	for (unsigned pass=0;pass<3;++pass) {
		for (unsigned i=0;i<128;++i) CHECK(events.push({mp_ubyte(i),1,49,64}));
		CHECK(!events.push({0,2,50,32}));
		for (unsigned i=0;i<128;++i) CHECK(events.pop(note) && note.channel==i);
		CHECK(!events.pop(note));
	}
	CHECK(events.push({3,2,37,8}));
	events.discard();
	CHECK(!events.pop(note));

	ClassicMeters bars;
	CHECK(!bars.decay(1));
	bars.trigger(31,43,3,64);
	CHECK(bars.instruments[30]==32 && bars.pitches[42]==32 && bars.channels[3]==63);
	CHECK(bars.decay(3));
	CHECK(bars.instruments[30]==29 && bars.pitches[42]==29 && bars.channels[3]==57);
	bars.trigger(31,43,3,11);
	CHECK(bars.instruments[30]==4 && bars.pitches[42]==4 && bars.channels[3]==11);
	bars.trigger(32,43,0,15);
	bars.trigger(1,44,4,63);
	bars.trigger(2,1,-1,3);
	CHECK(bars.channels[0]==15 && bars.pitches[42]==4 && bars.instruments[0]==30);
	CHECK(!bars.pitches[0] && !bars.instruments[1]);
	CHECK(bars.decay(32) && !bars.decay(1));

	unsigned last=100;
	CHECK(events.push({9,2,48,64}));
	CHECK(bars.advance(events,119,last,36,8,true,true,true));
	CHECK(last==100 && bars.channels[1]==63 && bars.instruments[1]==32 && bars.pitches[11]==32);
	CHECK(bars.advance(events,141,last,36,8,false,true,true));
	CHECK(last==140 && bars.channels[1]==59 && bars.instruments[1]==30);
	CHECK(bars.advance(events,150,last,36,0,true,false,true));
	CHECK(!bars.advance(events,150,last,36,0,true,false,true));
	CHECK(!bars.channels[1] && !bars.instruments[1] && !bars.pitches[11]);
	for (int y=0;y<64;++y) {
		ClassicMeters::Ramp ramp(y);
		CHECK(ramp.step>=0 && ramp.step<7 && ramp.n>=0 && ramp.n<=ramp.d);
	}
	CHECK(ClassicMeters::Ramp(0).component(8)==255 && ClassicMeters::Ramp(0).component(4)==34);
	CHECK(ClassicMeters::Ramp(63).component(8)==0 && ClassicMeters::Ramp(63).component(4)==136);

	signed char pcm[ClassicTrace::Samples]={};
	unsigned char mask[ClassicTrace::Bytes];
	pcm[0]=-32;
	pcm[47]=31;
	ClassicTrace::prepare(mask,pcm);
	CHECK(mask[0]==0xc0 && mask[ClassicTrace::Bytes-1]==3);
	CHECK(mask[32*ClassicTrace::Stride]==0x3f && mask[33*ClassicTrace::Stride-1]==0xfc);
	CHECK(mask[32*ClassicTrace::Stride+1]==0xff);

	for (unsigned v=0;v<=3;++v) {
		Fixture b(v);
		b.dword(32,1024);
		b.dword(1024+12,1120);
		b.dword(1024+16,4);
		memcpy(b.data()+1120,"text",4);
		b[64+766]=0xfe; // -2 semitones, before instrument transposition
		XModule m;
		CHECK(b.load(m)==MP_OK);
		CHECK(m.prepareMEDEditor(m.header.channum));
		CHECK(m.header.med.noteOffset==(v==3 ? 12 : 36));
		CHECK(m.header.med.playTranspose==-2);
		CHECK(m.header.med.playbackNote(m.phead[0].patternData[0])==(v==3 ? 11 : 35));
		CHECK(m.phead[0].patternData[0]-m.header.med.noteOffset==1);
		CHECK(m.message && !strcmp(m.message,"text"));
		const auto original=m.phead[0].patternData[0];
		const char *xm="milkyplay-export-pitches.xm";
		reserveOutput(xm);
		CHECK(m.saveExtendedModule(xm)==MP_OK);
		XModule exported;
		CHECK(exported.loadModule(xm)==MP_OK);
		std::remove(xm);
		CHECK(exported.header.med.playTranspose==0);
		CHECK(exported.phead[0].patternData[0]+exported.smp[0].relnote==original+m.smp[0].relnote-2);
		const char *out="milkyplay-transpose.med";
		reserveOutput(out);
		CHECK(m.saveMEDModule(out,true)==MP_OK);
		CHECK(m.loadModule(out)==MP_OK);
		std::remove(out);
		CHECK(m.header.med.playTranspose==-2 && m.phead[0].patternData[0]==original);
		CHECK(m.message && !strcmp(m.message,"text"));
		reserveOutput(out);
		CHECK(m.saveMEDModule(out,false)==MP_OK);
		CHECK(m.loadModule(out)==MP_OK);
		std::remove(out);
		CHECK(!m.message && m.header.med.playTranspose==-2);
	}
}

void testMEDPlayFlags(bool sts, bool decimal, bool initialFilter)
{
	Fixture b(1);
	b[64+766]=sts ? 2 : 0;
	b[64+771]=b[64+772]=64;
	b[64+767]=(sts ? 0x20 : 0) | (decimal ? 0 : 0x10) | (initialFilter ? 1 : 0);
	b[64+769]=3;
	b.word(962,4);
	const auto put=[&](unsigned row,unsigned track,unsigned note,unsigned cmd,unsigned arg) {
		const unsigned i=968+row*16+track*4;
		b[i]=note; b[i+1]=note ? 1 : 0; b[i+2]=cmd; b[i+3]=arg;
	};
	put(0,0,13,0,0);
	put(0,1,13,0,0);
	put(0,2,13,12,decimal ? 0x42 : 42);
	put(1,0,0,1,2);
	put(1,1,0,2,2);
	put(1,2,0,13,1);
	put(1,3,0,15,0xf8);
	put(2,0,17,3,2);
	put(2,1,0,5,1);
	put(2,2,0,6,1);
	put(2,3,0,15,0xf9);
	put(3,0,0,0x11,2);
	put(3,2,0,0x1b,1);

	XModule m;
	CHECK(b.load(m)==MP_OK);
	CHECK(m.prepareMEDEditor(m.header.channum));
	const char *out="milkyplay-playflags.med";
	reserveOutput(out);
	CHECK(m.saveMEDModule(out,false)==MP_OK);
	CHECK(m.loadModule(out)==MP_OK);
	std::remove(out);
	const auto &med=m.header.med;
	CHECK(med.slideFirstTick==!sts && med.decimalVolume==decimal && med.filterOn==initialFilter);

	struct Trace : Paula {
		int period[2]={}, level[2]={};
		BlockTiming beginBlock(const TXMHeader *,unsigned,mp_uint32 &) override { return {1,true}; }
		void tickDone(ChannelMixer::TMixerChannel *ch,mp_uint32 n,bool enabled) override {
			CHECK(n==4);
			period[0]=ch[0].period;
			period[1]=ch[1].period;
			level[0]=ch[0].vol;
			level[1]=ch[1].vol;
			Paula::tickDone(ch,n,enabled);
		}
	} trace;
	MixerProxyHardwareOut proxy(4,&trace);
	NoteEvents events;
	PlayerSTD player(22050);
	player.setNoteEvents(&events);
	player.setBufferSize(512);
	CHECK(player.startPlaying(&m)==MP_OK);
	auto pulse=[&]() {
		CHECK(proxy.lock(512,8));
		player.mix(&proxy);
		proxy.unlock(NULL);
		TPlayerChannelInfo info;
		CHECK(player.grabChannelInfo(2,info));
		return int(info.volume);
	};
	int volume=pulse(), base=trace.period[0];
	CHECK(volume==XModule::vol64to255(42) && base>0 && trace.period[1]==base);
	CHECK(trace.filter==initialFilter);
	NoteEvents::Start note;
	for (unsigned c=0;c<3;++c) {
		CHECK(events.pop(note) && note.channel==c && note.instrument==1);
		CHECK(note.note-med.noteOffset==13+(sts ? 2 : 0));
		CHECK(note.volume==(c==0 ? 32 : c==1 ? 64 : 42));
	}
	CHECK(!events.pop(note));
	// Adjust both levels on a sustained note without restarting the song.
	const int full=trace.level[1];
	CHECK(full>0 && trace.level[0]<full);
	m.header.trackGain[0]=65;
	player.resetTrackVolume(0);
	pulse();
	CHECK(trace.level[0]==full && trace.level[1]==full);
	player.setSongMainVolume(128);
	pulse();
	CHECK(trace.level[0]==trace.level[1] && trace.level[0]>0 && trace.level[0]<full);
	player.setSongMainVolume(255);
	const int step=2*1024; // hardware periods have ten fractional bits
	const int first=sts ? 0 : 1;
	CHECK(pulse()==volume-4*first);
	CHECK(trace.period[0]==base-step*first && trace.period[1]==base+step*first);
	CHECK(!trace.filter);
	CHECK(!events.pop(note)); // Slides alone do not retrigger meters.
	pulse();
	CHECK(pulse()==volume-4*(first+2));
	CHECK(trace.period[0]==base-step*(first+2) && trace.period[1]==base+step*(first+2));
	int previous=trace.period[0];
	CHECK(pulse()==volume-4*(2*first+2));
	CHECK(trace.period[0]==previous-step*first && trace.filter);
	TPlayerChannelInfo info;
	CHECK(player.grabChannelInfo(1,info) && info.volume==255-4*first);
	pulse();
	volume=pulse();
	previous=trace.period[0];
	// Fine slides always apply exactly once, regardless of STS.
	CHECK(pulse()==volume-4 && trace.period[0]==previous-step);
	CHECK(pulse()==volume-4 && trace.period[0]==previous-step);
	CHECK(m.header.med.filterOn==initialFilter);
	player.restart();
	pulse();
	CHECK(trace.filter==initialFilter);
	player.stopPlaying();
}

void testClassicSampleClock()
{
	// An eight-column block can still be in four-voice Paula mode.
	Fixture b(1);
	b.word(960,8);
	b.word(962,5);
	b[64+768]=0;
	b[64+769]=13;
	b.word(64+764,231);
	b[968]=49; b[970]=0; b[971]=0;
	b[968+16]=25; b[969+16]=1;
	b[64+7]=0;
	b[64+774]=64;
	XModule m;
	CHECK(b.load(m)==MP_OK && m.header.med.channels==4 && m.header.channum==8);
	CHECK(m.header.med.rawSpeed==231 && m.header.speed==XModule::MED_MAX_BPM);
	for (unsigned rate : {44100u,48000u})
	{
		struct Counter : PlayerSTD::StatusEventListener {
			unsigned ticks=0;
			void playerTickStarted(PlayerSTD &, XModule &) override { ++ticks; }
		} counter;
		PlayerSTD player(rate,&counter);
		const unsigned packet=rate/250;
		player.setBufferSize(packet);
		CHECK(player.startPlaying(&m)==MP_OK);
		MixerProxyMixDown proxy;
		mp_sword out[384];
		proxy.setBuffer(MixerProxyMixDown::MixDownBuffer,out);
		// The PAL CIA latch is floor(470000/231)=2034, plus one
		// cycle for zero. Check the boundary of every audio packet.
		for (unsigned i=1;i<=40;++i) {
			CHECK(proxy.lock(packet,8));
			player.mix(&proxy);
			proxy.unlock(NULL);
			const unsigned expected=(i*packet-1LL)*709379/(2035LL*rate);
			CHECK(counter.ticks==expected);
		}
		CHECK(counter.ticks>40);
		player.stopPlaying();
	}
	struct Trace : Paula {
		int period=0, step=0;
		BlockTiming beginBlock(const TXMHeader *,unsigned,mp_uint32 &) override { return {1,true}; }
		void playSample(ChannelMixer::TMixerChannel *c) override {
			if (!c->index) { period=c->period; step=c->smpadd; }
			Paula::playSample(c);
		}
	} trace;
	MixerProxyHardwareOut output(8,&trace);
	PlayerSTD player(48000);
	player.setBufferSize(512);
	CHECK(player.startPlaying(&m)==MP_OK);
	CHECK(output.lock(512,8));
	player.mix(&output);
	output.unlock(NULL);
	CHECK(trace.voices==1);
	CHECK(trace.period==214*1024);
	CHECK(trace.step==(3546895LL*65536+214*24000)/(214*48000));
	player.stopPlaying();
	CHECK(PlayerSTD::getMEDPeriod(37,0)==856*4);
	CHECK(PlayerSTD::getMEDPeriod(49,-16)==431*4);
	CHECK(PlayerSTD::getMEDPeriod(61,32)==211*4);
	CHECK(PlayerSTD::getMEDPeriod(13,0)==3424*4);
}

void testClassicSynthRetrigger()
{
	Fixture b(1);
	b.resize(1640);
	b.dword(4,b.size());
	b.word(962,3);
	b[64+6]=2; // The instrument default is much quieter than its table.
	b[64+7]=0;
	b[64+770]=64;
	b[64+769]=1;
	b[970]=b[971]=0;
	b[984]=5; b[985]=1;
	b.word(1204,0xffff);
	b.word(1214,2); b.word(1216,2);
	b[1218]=b[1219]=1; b.word(1220,1);
	b[1222]=64; b[1223]=0xff;
	b[1350]=0; b[1351]=0xff;
	b.dword(1478,282); b.word(1482,64); b[1484]=42;

	XModule m;
	CHECK(b.load(m)==MP_OK);
	struct Trace : Paula {
		unsigned triggers=0;
		int period=0,level=0;
		BlockTiming beginBlock(const TXMHeader *,unsigned,mp_uint32 &) override { return {1,true}; }
		void playSample(ChannelMixer::TMixerChannel *c) override {
			if (!c->index) ++triggers;
		}
		void tickDone(ChannelMixer::TMixerChannel *ch,mp_uint32,bool) override {
			period=ch->period;
			level=ch->vol;
		}
	} trace;
	MixerProxyHardwareOut output(4,&trace);
	PlayerSTD player(48000);
	player.setBufferSize(512);
	CHECK(player.startPlaying(&m)==MP_OK);
	for (int i=0;i<2;++i) {
		CHECK(output.lock(512,8));
		player.mix(&output);
		output.unlock(NULL);
		CHECK(trace.level>480 && trace.triggers==1);
		CHECK(trace.period==(i ? 2712 : 3424)*1024);
	}
	player.stopPlaying();
}

void testSplitClock(bool hq,PaulaSplit::Rate rate)
{
	// SPD 6, five ticks per row. F01 on the second row must change
	// the next DMA length without skipping or duplicating a song tick.
	Fixture b(1);
	b.word(960,8); b.word(962,5);
	b[64+767]=0x40; b[64+768]=0; b[64+769]=5;
	b.word(64+764,6);
	b[970]=b[971]=0;
	b[1002]=15; b[1003]=1;
	XModule m;
	CHECK(b.load(m)==MP_OK);
	m.header.med.highQuality=hq;
	struct Output : Paula {
		PaulaSplit mix;
		explicit Output(PaulaSplit::Rate rate) : mix(rate) {}
		int step=0,period=0;
		void tickDone(ChannelMixer::TMixerChannel *v,mp_uint32 count,bool filter) override
		{
			Paula::tickDone(v,count,filter);
			period=v[0].period;
			step=v[0].smpadd;
		}
		BlockTiming beginBlock(const TXMHeader *song, unsigned tempo, mp_uint32 &count) override
		{
			return mix.configure(song,tempo,count);
		}
	} output(rate);
	struct Listener : PlayerSTD::StatusEventListener {
		unsigned ticks=0;
		void playerTickStarted(PlayerSTD &, XModule &) override { ++ticks; }
	} listener;
	PlayerSTD player(22050,&listener);
	MixerProxyHardwareOut proxy(64,&output);
	player.setBufferSize(512);
	CHECK(player.startPlaying(&m)==MP_OK);
	for (unsigned i=0;i<24;++i) {
		CHECK(proxy.lock(512,8));
		player.mix(&proxy);
		proxy.unlock(NULL);
		CHECK(output.count==8 && output.frames==i+1 && listener.ticks==i+1);
		CHECK(player.getRow()==int(i/5));
		CHECK(output.mix.frames*output.mix.period==(i<6 ? 320u : 220u)*(hq ? 248 : 227));
		CHECK(output.period>0);
		CHECK((output.step==0)==(rate==PaulaSplit::Rate::M68000));
	}
	player.stopPlaying();
}

void testCommands()
{
	MEDProgram p;
	p.count=1;
	p.volume={7,1,{32,0xf2,1,0xf1,2,16,0xff}};
	p.waveform={8,1,{0xf3,2,0xfc,0,4,7,0xfd,0xff}};
	MEDVoice a,b;
	TXMSample base={};
	a.start(1,p);
	b.start(1,p);
	a.tick(p,base);
	CHECK(a.volume==128 && a.semitones==0);
	a.tick(p,base);
	CHECK(a.volume==128 && a.semitones==4 && a.slide==-8);
	a.tick(p,base);
	CHECK(a.volume==124 && a.semitones==7 && a.slide==-16);
	a.tick(p,base);
	CHECK(a.volume==64 && a.semitones==0);
	CHECK(b.volume==256 && b.slide==0 && b.volumeTable.pc==0);
	p.hold=1;
	p.decay=5;
	p.waveform={2,1,{0xfe,0}}; // An infinite jump chain must yield.
	b.start(1,p);
	b.tick(p,base);
	CHECK(b.volume==128 && b.waveTable.pc==2);
	b.tick(p,base);
	CHECK(b.volume==64);
}

void testWaveBank(XModule &m,bool hybrid)
{
	using Op=MEDWaveEdit;
	auto &base=m.smp[0];
	auto &p=*m.medBank->programs[0];
	const auto table=p.waveform;
	auto edit=[&](Op op,unsigned pos,unsigned arg=0) {
		return MEDWaveBank::apply(m,1,base,op,pos,arg);
	};
	auto *original=base.sample;
	CHECK(!edit(Op::Resize,1,1) && !edit(Op::Resize,1,130));
	CHECK(edit(Op::Resize,1,3) && p.extra[0].samplen==2);
	// A short undo copy must not claim the source's retained capacity.
	auto *shortCopy=TXMSample::allocPaddedMem(2);
	CHECK(shortCopy);
	TXMSample::copyPaddedMem(shortCopy,p.extra[0].sample,2);
	CHECK(TXMSample::getSampleSizeInBytes(shortCopy)==2);
	TXMSample::freePaddedMem(shortCopy);
	CHECK(edit(Op::Resize,1,128));
	for (int i=0;i<128;++i) CHECK(p.extra[0].sample[i]==127-i*2);
	if (hybrid) {
		CHECK(!edit(Op::Erase,0) && !edit(Op::Insert,0,128));
		CHECK(!edit(Op::Resize,0,2) && !edit(Op::Reset,1));
	} else {
		CHECK(edit(Op::Insert,0,16) && p.count==3 && !base.sample[0]);
		CHECK(m.medBank->find(1,base)==&p && p.extra[0].sample==original);
		CHECK(edit(Op::Erase,0) && base.sample==original && base.sample[0]==42);
		CHECK(edit(Op::Resize,0,128) && base.looplen==128 && base.sample[127]==0);
		CHECK(edit(Op::Resize,0,16) && m.medBank->find(1,base)==&p);
	}
	CHECK(edit(Op::Insert,1,8) && p.extra[1].sample[0]==127);
	CHECK(edit(Op::Transform,2,0)==!hybrid);
	if (!hybrid) CHECK(p.extra[0].sample[0]==84 && p.extra[0].sample[1]==62);
	CHECK(edit(Op::Erase,1) && p.extra[0].sample[0]==127);
	for (unsigned i=p.count;i<64;++i) CHECK(edit(Op::Insert,i,8));
	CHECK(!edit(Op::Insert,1,8) && p.count==64);
	CHECK(edit(Op::Erase,5));
	auto *last=p.extra[61].sample;
	CHECK(edit(Op::Insert,5,8) && p.count==64 && p.extra[62].sample==last);
	CHECK(!memcmp(&p.waveform,&table,sizeof table));
	CHECK(edit(Op::Transform,1,63) && p.extra[31].sample[0]==64);
	CHECK(edit(Op::Resize,32,128) && p.extra[31].sample[127]==-64);
	const char *out="milkyplay-bank.med";
	reserveOutput(out);
	CHECK(m.saveMEDModule(out)==MP_OK);
	XModule copy;
	CHECK(copy.loadModule(out)==MP_OK);
	std::remove(out);
	const auto *saved=copy.medBank->find(1,copy.smp[0]);
	CHECK(saved && saved->count==64 && saved->extra[31].sample[127]==-64);
	CHECK(!memcmp(&saved->waveform,&table,sizeof table));
	if (hybrid) {
		for (unsigned i=63;i>0;--i) CHECK(edit(Op::Erase,1));
		CHECK(base.sample==original && base.sample[0]==42);
	} else {
		CHECK(edit(Op::Reset,0) && !p.extra && base.samplen==128);
		CHECK(!base.sample[0] && p.volume.bytes[0]==64 && p.waveform.bytes[1]==255);
		CHECK(p.volume.speed==3 && p.waveform.speed==3);
	}
	CHECK(p.count==1 && !edit(Op::Erase,0));
}

void testSynth()
{
	Fixture b(1);
	b.resize(1640);
	b.dword(4,b.size());
	b.word(1204,0xffff);
	b.word(1214,3); b.word(1216,6);
	b[1218]=2; b[1219]=1; b.word(1220,2);
	b[1222]=0xf4; b[1223]=1; b[1224]=0xff;
	b[1350]=0xf4; b[1351]=2; b[1352]=0xf5; b[1353]=84;
	b[1354]=0; b[1355]=0xff;
	b.dword(1478,286); b.dword(1482,304);
	b.word(1486,8); b[1488]=42;
	b.word(1504,64);
	for (int i=0; i<128; ++i) b[1506+i]=127-2*i;
	XModule m;
	CHECK(b.load(m)==MP_OK);
	CHECK(m.smp[0].vibdepth==2 && m.smp[0].vibrate==42);
	CHECK(m.smp[0].sample[0]==42 && m.smp[0].venvnum==1);
	CHECK(m.venvs[0].num==2 && m.venvs[0].env[0][1]==255);
	CHECK(m.venvs[0].env[1][0]==254 && m.venvs[0].env[1][1]==1);
	CHECK(m.medBank && m.medBank->find(1,m.smp[0]));
	const MEDProgram &prog=*m.medBank->programs[0];
	CHECK(prog.count==2 && !prog.hybrid && !prog.wave(m.smp[0],2));
	MEDVoice voice;
	voice.start(1,prog);
	for (int i=0; i<3; ++i) voice.tick(prog,m.smp[0]);
	CHECK(voice.volume==255 && voice.periodOffset==1);
	for (int i=0; i<2; ++i) voice.tick(prog,m.smp[0]);
	CHECK(voice.volume==253);
	b[1222]=0xf5;
	CHECK(b.load(m)==MP_OK && m.venvs[0].type==5);
	b.word(1216,4);
	b[1350]=0; b[1351]=1; b[1352]=0xfe; b[1353]=0;
	b[970]=0x0e; b[971]=1;
	for (bool hybrid : {false,true})
	{
		if (hybrid)
		{
			b.word(1204,0xfffe);
			b.dword(1486,12); b.word(1490,0); b[1492]=42;
		}
		CHECK(b.load(m)==MP_OK);
		CHECK(m.phead[0].patternData[2]==XModule::MEDSynthJump);
		testWaveSwitch(m);
		CHECK(m.prepareMEDEditor(m.header.channum));
		CHECK(m.header.trackGain[0]==33 && (m.header.flags & XModule::MODULE_MEDTIMING));
		CHECK(m.phead[0].patternData[4]==XModule::MEDSynthJump && m.phead[0].patternData[5]==1);
		CHECK(m.medBank && m.medBank->find(1,m.smp[0]));
		testWaveSwitch(m);
		const char *xm="milkyplay-render.xm";
		reserveOutput(xm);
		CHECK(m.saveExtendedModule(xm)==MP_OK);
		XModule rendered;
		CHECK(rendered.loadModule(xm)==MP_OK);
		std::remove(xm);
		CHECK(!rendered.medBank && rendered.smp[0].samplen>500 && (rendered.smp[0].type&16));
		CHECK(!rendered.smp[0].vibdepth && !rendered.smp[0].vibrate);
		bool secondWave=false;
		for (int j=335;j<665;++j) if (rendered.smp[0].getSampleValue(j)>42*256) secondWave=true;
		CHECK(secondWave);
		CHECK(m.medBank->find(1,m.smp[0]) && m.smp[0].sample[0]==42);
		const char *out="milkyplay-synth.med";
		reserveOutput(out);
		m.header.med.midi[0].channel=3;
		m.header.med.midi[0].midiOnly=true;
		CHECK(m.saveMEDModule(out)==MP_OK);
		m.venvs[0].env[0][1]--;
		CHECK(m.saveMEDModule(out)==MP_UNSUPPORTED);
		CHECK(m.loadModule(out)==MP_OK);
		std::remove(out);
		CHECK(m.medBank && m.medBank->find(1,m.smp[0]));
		CHECK(m.header.med.midiOnly(1));
		{
			MidiStream stream(false,true,0);
			PlayerSTD preview(22050);
			preview.setMidiStream(&stream);
			preview.setBufferSize(512);
			CHECK(preview.startPlaying(&m)==MP_OK);
			unsigned msg;
			preview.playNote(1,49,1);
			CHECK(stream.pop(msg) && (msg>>16)==0x923c);
			CHECK(!preview.isChannelPlaying(1));
			m.header.med.midi[0].midiOnly=false;
			preview.playNote(1,50,1);
			CHECK(stream.pop(msg) && msg==0x823c0000);
			CHECK(stream.pop(msg) && (msg>>16)==0x923d);
			CHECK(preview.isChannelPlaying(1));
			preview.stopPlaying();
		}
		m.header.med.midi[0]={};
		const MEDProgram &copy=*m.medBank->programs[0];
		CHECK(copy.hybrid==hybrid && copy.count==2 && m.smp[0].sample[0]==42);
		CHECK(!memcmp(copy.waveform.bytes,b.data()+1350,128));
		CHECK(!memcmp(copy.volume.bytes,b.data()+1222,128));
		CHECK(!memcmp(copy.extra[0].sample,b.data()+1506,128));
		testWaveSwitch(m);
		testWaveBank(m,hybrid);
	}
	// A wide hybrid has a PCM byte count and word-sized synth waves.
	b.word(1490,16);
	b.word(1492,0x1234);
	CHECK(b.load(m)==MP_OK);
	const char *out="milkyplay-wide.med";
	reserveOutput(out);
	CHECK(m.saveMEDModule(out)==MP_OK);
	CHECK(m.loadModule(out)==MP_OK && m.smp[0].getSampleValue(0)==0x1234);
	CHECK(m.medBank && m.medBank->programs[0]->extra[0].sample[0]==127);
	std::remove(out);
	b.dword(1482,0xfffffffc);
	CHECK(b.load(m)!=MP_OK);
}

// An instrument can have more waveforms than the 16 XM sample slots.
void testManyWaves()
{
	Fixture b(1);
	b.resize(1900);
	b.dword(4,b.size());
	b.word(1204,0xffff);
	b.word(1214,1); b.word(1216,17);
	b[1218]=b[1219]=1; b.word(1220,17);
	b[1222]=64;
	for (unsigned i=0; i<17; ++i)
	{
		b[1350+i]=i;
		b.dword(1478+4*i,346+18*i);
		b.word(1546+18*i,8);
		b[1548+18*i]=i+1;
	}
	XModule m;
	CHECK(b.load(m)==MP_OK);
	CHECK(m.prepareMEDEditor(m.header.channum));
	const char *out="milkyplay-17.med";
	reserveOutput(out);
	CHECK(m.saveMEDModule(out)==MP_OK);
	CHECK(m.loadModule(out)==MP_OK);
	std::remove(out);
	CHECK(m.medBank && m.medBank->find(1,m.smp[0]));
	const auto &p=*m.medBank->programs[0];
	CHECK(p.count==17);
	MEDVoice v;
	v.start(1,p);
	for (unsigned i=0; i<17; ++i)
	{
		v.tick(p,m.smp[0]);
		CHECK(v.waveform==i && p.wave(m.smp[0],i)->sample[0]==int(i)+1);
	}
}

void testSamplePool()
{
	mp_ubyte *data = TXMSample::allocPaddedMem(66);
	mp_sword *words = reinterpret_cast<mp_sword *>(data);
	for (int i=0; i<33; ++i) words[i]=(i-16)*256;
	SamplePool::Entry *entry = TXMSample::entry(data);
	CHECK(SamplePool::pcm(entry)==reinterpret_cast<mp_sbyte *>(data));
	CHECK(!SamplePool::version(entry,1,false));
	SamplePool::prepare(entry,33,true,SamplePool::Arne);
	for (unsigned shift=0; shift<=3; ++shift) {
		CHECK(SamplePool::scale(entry,(124<<10)>>shift,33)==shift);
		const mp_sword *v=reinterpret_cast<const mp_sword *>(SamplePool::version(entry,shift,false));
		CHECK(v && v[0]==-4096+128*((1<<shift)-1));
	}
	CHECK(SamplePool::scale(entry,8<<10,7)==1);
	CHECK(!SamplePool::version(entry,4,false));
	SamplePool::prepare(entry,33,true,SamplePool::Paula);
	CHECK(SamplePool::version(entry,0,true)[32]==16);
	CHECK(SamplePool::version(entry,2,true)[0]==-15);
	CHECK(!SamplePool::version(entry,2,false));
	CHECK(words[0]==-4096 && words[32]==4096);
	words[0]=32767;
	SamplePool::prepare(entry,33,true,SamplePool::Paula);
	CHECK(SamplePool::version(entry,0,true)[0]==127);
	mp_ubyte *copy = TXMSample::allocPaddedMem(66);
	TXMSample::copyPaddedMem(copy,data,66);
	CHECK(!SamplePool::version(TXMSample::entry(copy),0,true));
	TXMSample::freePaddedMem(copy);
	SamplePool::prepare(entry,33,true,SamplePool::Software);
	CHECK(!SamplePool::version(entry,0,true));
	TXMSample::freePaddedMem(data);
}

struct Mixer : ChannelMixer
{
	unsigned ticks = 0;
	mp_ubyte *data = TXMSample::allocPaddedMem(128);
	~Mixer() { TXMSample::freePaddedMem(data); }
	Mixer(unsigned n, bool ramping) : ChannelMixer(n,24000)
	{
		std::fill(data,data+128,16);
		setResamplerType(ramping ? MIXER_NORMAL_RAMPING : MIXER_NORMAL);
		setBufferSize(480);
		initDevice();
		startPlay = true;
		startMixer();
	}
	void timerHandler(mp_sint32) override { ++ticks; }
	void voice(unsigned i)
	{
		setVol(i,256); setPan(i,128);
		playSample(i,TXMSample::entry(data),64,0,0,false,0,64,1|MP_SAMPLE_RESTART);
		setFreq(i,8000);
	}
};

void testSynchronousMixer()
{
	struct Driver : AudioDriver_NULL {
		bool mixesOnCallerThread() const override { return true; }
		void msleep(mp_uint32) override { CHECK(false && "waiting for our own mixer"); }
	} driver;
	struct Source : Mixable {
		unsigned calls=0;
		void mix(MixerProxy *) override { ++calls; }
	} source;
	MasterMixer mixer(48000,960,1,&driver);
	CHECK(mixer.addDevice(&source) && mixer.start()==MP_OK);
	driver.setIdle(true);
	CHECK(!driver.isMixerActive());
	driver.setIdle(false);
	CHECK(driver.isMixerActive());
	CHECK(mixer.pauseDevice(&source) && mixer.isDevicePaused(&source));
	driver.advance();
	CHECK(!source.calls);
	CHECK(mixer.resumeDevice(&source));
	driver.advance();
	CHECK(source.calls==1);
	CHECK(mixer.removeDevice(&source) && mixer.isDeviceRemoved(&source));
	driver.advance();
	CHECK(source.calls==1);
}

void testSplit(unsigned n, unsigned hardware, bool ramping)
{
	Paula paula;
	MixerProxyHybrid proxy(&paula,hardware);
	Mixer mixer(n,ramping);
	mp_sword out[960];
	proxy.setBuffer(MixerProxyMixDown::MixDownBuffer,out);
	for (unsigned i=0; i<std::min(n,hardware); ++i) mixer.voice(i);
	CHECK(proxy.lock(480,8));
	mixer.mix(&proxy);
	proxy.unlock(NULL);
	CHECK(mixer.ticks==5 && paula.frames==1 && paula.count==std::min(n,hardware));
	CHECK(paula.voices==(1u<<paula.count)-1);
	for (auto sample : out) CHECK(sample==0);
	if (n<=hardware) return;
	mixer.voice(hardware);
	CHECK(proxy.lock(480,8));
	mixer.mix(&proxy);
	proxy.unlock(NULL);
	CHECK(mixer.ticks==10 && paula.frames==2);
	CHECK(std::any_of(out,out+960,[](mp_sword s){ return s!=0; }));
}
}

static void checkMEDShortcuts()
{
	using namespace MUIInterface;
	using MEDKeys::lookup;
	MEDKeys::PTKeyboard pt;
	CHECK(pt.lookup(0x40,0,true)==Stop && pt.lookup(0x40,0,false)==ToggleEntry);
	CHECK(pt.lookup(0x42,1,false)==CursorLeft && pt.lookup(0x42,0,false)==CursorRight);
	CHECK(pt.lookup(0x4f,1,false)==NextOrder && pt.lookup(0x4e,16,false)==NextBlock);
	CHECK(pt.lookup(0x61,2,false)==None && pt.lookup(0xe1,0,false)==RecordBlock);
	CHECK(pt.lookup(0x65,32,false)==None && pt.lookup(0xe5,0,false)==ContinueSong);
	CHECK(pt.lookup(0x67,128,false)==None && pt.lookup(0xe7,0,false)==PlayBlock);
	CHECK(pt.lookup(0x61,2,false)==None && pt.lookup(0x53,2,false)==CopyTrack);
	CHECK(pt.lookup(0xe1,0,false)==None && pt.lookup(0x54,16,false)==PasteBlock);
	ClassicOptions o;
	Preferences prefs;
	EditView edit={};
	bool effects[]={false,true,true,false};
	int spacing=8;
	unsigned char data[ClassicPreferences::Size];
	o.ptKeys=o.depthTwo=o.eightColumns=true;
	edit.vertical=-1;
	edit.map2=true;
	prefs.step=0;
	prefs.playback=4;
	ClassicPreferences::encode(data,o,prefs,edit,spacing,effects);
	const unsigned char native[]={'M','T','C',1,0x7c,0x23,4,0,8,2,0,1,1,0,1,1,0};
	CHECK(sizeof(data)==sizeof(native) && !memcmp(data,native,sizeof(native)));
	o=ClassicOptions();
	edit=EditView();
	prefs=Preferences();
	effects[1]=false;
	spacing=1;
	edit.alpha=true;
	CHECK(ClassicPreferences::decode(data,o,prefs,edit,spacing,effects) && !edit.alpha);
	CHECK(prefs.playback==4);
	// Standard prefs must never load the classic record or vice versa.
	const auto layout=MEDPreferences::Layout::Standard;
	CHECK(!ClassicPreferences::decode(data,o,prefs,edit,spacing,effects,layout));
	unsigned char standard[ClassicPreferences::Size];
	for (bool custom:{true,false}) {
		auto opts=o;
		opts.noteB=false;
		edit.useEditAdvance=custom;
		ClassicPreferences::encode(standard,opts,prefs,edit,spacing,effects,layout);
		CHECK(!ClassicPreferences::decode(standard,opts,prefs,edit,spacing,effects));
		opts=ClassicOptions();
		edit.useEditAdvance=!custom;
		CHECK(ClassicPreferences::decode(standard,opts,prefs,edit,spacing,effects,layout));
		CHECK(edit.useEditAdvance==custom && !opts.noteB && opts.ptKeys && edit.vertical==-1);
	}
	const unsigned char savedFlags=data[5];
	data[5]=5<<3;
	CHECK(!ClassicPreferences::decode(data,o,prefs,edit,spacing,effects) && prefs.playback==4);
	data[5]=savedFlags;
	unsigned short pens[16];
	const unsigned short palette[]={0x313,0xd36,0x514,0xda3,0xfb0,0x001,0x0ca,0xfbc};
	MEDPalette::standardPens(pens,palette);
	for (int i=0;i<8;++i) CHECK(pens[MEDPalette::standardPen(i)]==palette[i]);
	CHECK(pens[0]==0xda3 && pens[1]==0x313 && pens[2]==0xd36 && pens[3]==0x514);
	CHECK(pens[7]==0x313 && pens[15]==1);
	MEDPalette::standardPens(pens,nullptr);
	for (int i=0;i<8;++i) CHECK(pens[MEDPalette::standardPen(i)]==MEDPalette::standardDefaults[i]);
	CHECK(pens[0]==0x99a && pens[7]==0 && pens[15]==0xadf);
	CHECK(o.ptKeys && o.depthTwo && o.eightColumns && !o.removePaths && o.mouseCursor);
	CHECK(edit.vertical==-1 && edit.map2 && prefs.step==0 && spacing==8 && effects[1]);
	data[4]=0;
	data[10]=3;
	CHECK(!ClassicPreferences::decode(data,o,prefs,edit,spacing,effects) && o.ptKeys);
	data[10]=0;
	data[3]=0;
	CHECK(!ClassicPreferences::decode(data,o,prefs,edit,spacing,effects) && o.ptKeys);
	CHECK(lookup(0x20,8,true)==ToggleAdvance && lookup(0x44,0,true)==HoldNote);
	CHECK(lookup(0x20,0,true)==HoldNote && lookup(0x20,1,true)==HoldChord);
	CHECK(lookup(0x44,2,true)==HoldChord && lookup(0x44,0,false)==HoldNote);
	CHECK(lookup(0x20,0,false)==HoldNote && lookup(0x20,1,false)==HoldChord);
	CHECK(lookup(0x44,2,false)==HoldChord && lookup(0x44,8,false)==None);
	CHECK(lookup(0x44,0x80,true)==None && lookup(0xc4,1,true)==None);
	CHECK(lookup(0x4e,0,true)==FieldRight && lookup(0x4e,0,false)==CursorRight);
	CHECK(lookup(0x4e,16,true)==CursorRight);
	CHECK(lookup(10,9,true)==PickKey0 && lookup(9,2,true)==WriteKey9);
	CHECK(lookup(0x31,16,true)==LeftAltNote);
	for (bool classic:{false,true}) {
		for (unsigned code=1;code<=10;++code) {
			CHECK(lookup(code,9,classic)==PickKey0+code%10);
			CHECK(lookup(code,4,classic)==WriteKey0+code%10);
			CHECK(lookup(code,1,classic)==WriteKey0+code%10);
			CHECK(lookup(code,0,classic)==None && lookup(code|0x80,4,classic)==None);
		}
		const unsigned pad[]={0x1d,0x1e,0x1f,0x2d,0x2e,0x2f,0x3d,0x3e,0x3f};
		const Action sequence[]={LastOrder,NextOrder,None,DecBlock,InsertAdvance,IncBlock,FirstOrder,PrevOrder,None};
		for (unsigned i=0;i<9;++i) CHECK(lookup(pad[i],4,classic)==sequence[i]);
		CHECK(lookup(0x0f,4,classic)==None && lookup(0x3c,4,classic)==None);
		CHECK(lookup(0x0f,12,classic)==InsertOrder && lookup(0x3c,12,classic)==DeleteOrder);
	}
	CHECK(lookup(0x10,32,true)==RightAltNote+12);
	CHECK(lookup(0x31,16,false)==LeftAltNote && lookup(0x10,32,false)==RightAltNote+12);
	CHECK(MEDKeys::keypad(0x5a,false,false)==Mute0 && MEDKeys::keypad(0x3c,false,false)==Mute15);
	CHECK(MEDKeys::keypad(0x5a,true,false)==PadInstrument0);
	CHECK(MEDKeys::keypad(0x3c,false,true)==TracksOff && MEDKeys::keypad(0x43,false,true)==TracksOn);
	CHECK(MEDKeys::keypad(0x5d,true,true)==NearestInstrument && MEDKeys::keypad(0x43,true,true)==PadAlpha);
	CHECK(MEDKeys::keypad(0x5c,true,true)==LastUsedInstrument);
	CHECK(MEDKeys::keypad(0x5a,true,true)==LevelDown && MEDKeys::keypad(0x5b,true,true)==LevelUp);
	CHECK(MEDKeys::keypad(0x4a,true,true)==PrevInstrument && MEDKeys::keypad(0x5e,true,true)==NextInstrument);
	CHECK(lookup(0x4f,17,true)==InstrumentUp && lookup(0x4e,17,false)==InstrumentDown);
	MEDKeySettings pad;
	int target;
	CHECK(pad.padCommand(PadInstrument,0,target) && pad.instrumentPad);
	CHECK(pad.padCommand(PadInstrument15,0,target) && target==15);
	CHECK(pad.padCommand(PadMap2,0,target) && pad.map2);
	for (int i=0;i<63;++i) {
		CHECK(pad.padCommand(PadBank,i,target) && target==(i==31 ? -1 : (i^32)));
		CHECK(pad.padCommand(PadInstrument0,i,target) && target==-1);
		for (int n=1;n<32;++n) {
			if (n<=9) CHECK(pad.padCommand(Action(PadInstrument0+n),i,target) && target==(i&32)+n-1);
			CHECK(pad.padCommand(PadAlpha,i,target) && pad.alpha);
			CHECK(pad.padCommand(PadAlpha,i,target) && pad.alpha);
			CHECK(pad.padCommand(Action(FieldDigit0+n),i,target) && target==(i&32)+n-1);
			CHECK(!pad.alpha && !pad.padCommand(Action(FieldDigit0+n),i,target));
		}
	}
	CHECK(pad.padCommand(PadAlpha,0,target));
	CHECK(pad.padCommand(FieldDigit0,0,target) && target==-1 && !pad.alpha);
	CHECK(pad.padCommand(PadAlpha,0,target));
	CHECK(pad.padCommand(PadTracks,0,target) && !pad.alpha && !pad.instrumentPad);
	for (unsigned code=0;code<128;++code) {
		const int n=MEDKeys::digit(code);
		if (n<0) continue;
		CHECK(MEDKeys::fieldKey(code,0)==FieldDigit0+n);
		CHECK(MEDKeys::fieldKey(code,1)==FieldDigit0+n+32);
		CHECK(MEDKeys::fieldKey(code,2)==FieldDigit0+n+32);
		CHECK(MEDKeys::fieldKey(code,16)==(n<16 ? FieldAlt0 : FieldDigit0)+n);
		CHECK(MEDKeys::fieldKey(code,8)==None);
	}
	CHECK(MEDKeys::fieldKey(0x46,0)==FieldDigit0 && MEDKeys::fieldKey(0x46,1)==None);
	CHECK(MEDKeys::fieldKey(0x11,0)==None && MEDKeys::fieldKey(0x34,1)==FieldDigit63);
	CHECK(MEDKeys::digit(0x34)==31 && MEDKeys::digit(0x20)==10);
	CHECK(MEDKeys::spaceKey(true,false,0)==EraseNote);
	for (int col=1;col<6;++col) CHECK(MEDKeys::spaceKey(true,false,col)==FieldDigit0);
	CHECK(MEDKeys::spaceKey(false,false,1)==Stop && MEDKeys::spaceKey(true,true,1)==Stop);
	CHECK(lookup(0x46,0,true)==EraseNote && lookup(0x46,1,true)==EraseCell);
	CHECK(lookup(0x41,0,true)==DeleteCell && lookup(0x41,2,true)==InsertCell);
	CHECK(lookup(0x42,0,true)==MarkRow && lookup(0x42,0,false)==MarkRow);
	CHECK(lookup(0x41,16,true)==DeleteTrack && lookup(0x41,17,true)==InsertTrack);
	CHECK(lookup(0x40,0,true)==Stop);
	CHECK(lookup(0x40,2,true)==ContinueSong);
	CHECK(lookup(0x40,32,false)==ContinueBlock);
	CHECK(lookup(0x40,17,false)==Play);
	CHECK(lookup(0x40,64,true)==PlayBlock);
	CHECK(lookup(0x40,8,true)==ResetMidiEffects && lookup(0x40,8,false)==ResetMidiEffects);
	CHECK(lookup(0x40,9,true)==ResetMidiEffects && lookup(0xc0,8,true)==None);
	CHECK(lookup(0x19,128,true)==Play);
	CHECK(lookup(0x17,128,true)==FocusInstrumentName && lookup(0x17,65,true)==ClearInstrumentName);
	CHECK(lookup(0x13,64,true)==FocusLoopStart && lookup(0x13,130,true)==FocusLoopStart);
	CHECK(lookup(0x17,64,false)==FocusInstrumentName && lookup(0x17,65,false)==ClearInstrumentName && lookup(0x13,64,false)==None);
	CHECK(lookup(0x23,128,true)==SampleFilter && lookup(0x23,65,true)==WriteFilter);
	CHECK(lookup(0x45,0,false)==ToggleEntry);
	CHECK(lookup(0xc5,0,true)==None);
	CHECK(lookup(0x51,8,true)==PlayPage && lookup(0x51,8,false)==PlayPage);
	CHECK(lookup(0x52,8,true)==InstrumentPage && lookup(0x52,8,false)==FocusInstrumentName);
	CHECK(lookup(0x55,8,true)==MiscPage && lookup(0x55,8,false)==MiscPage);
	CHECK(lookup(0x53,8,true)==BlockPage && lookup(0x53,8,false)==BlockPage);
	CHECK(lookup(0x59,8,true)==RangePage && lookup(0x59,8,false)==RangePage);
	CHECK(lookup(0x14,64,true)==RangeSlide1 && lookup(0x14,65,true)==RangeSlide2);
	CHECK(lookup(0x18,65,true)==RangeSlideVolume && lookup(0x18,65,false)==RangeSlideVolume);
	CHECK(lookup(0x18,128,true)==RangeSlideVolume && lookup(0x14,128,false)==RangeSlide1);
	CHECK(lookup(0x57,8,true)==MidiSettings && lookup(0x57,8,false)==MidiSettings);
	CHECK(lookup(0x54,8,true)==EditPage && lookup(0x54,8,false)==EditPage);
	CHECK(lookup(0x58,8,true)==TransposePage && lookup(0x58,8,false)==TransposePage);
	CHECK(lookup(0x56,8,true)==VolumePage && lookup(0x56,8,false)==VolumePage);
	CHECK(lookup(0x50,8,true)==FilePage && lookup(0x50,8,false)==FilePage);
	CHECK(lookup(0x50,0,true)==Octave12 && lookup(0x54,0,true)==Octave56);
	for (int octave=1;octave<=9;++octave) {
		const Action button=Action(EditOctave1+octave-1);
		CHECK(MEDKeys::selectOctave(button,4,false)==octave);
		CHECK(MEDKeys::selectOctave(button,4,true)==octave);
		CHECK(MEDKeys::selectOctave(CycleOctave,octave,false)==octave%9+1);
		if (octave<=5) CHECK(MEDKeys::selectOctave(lookup(0x4f+octave,0,true),3,false)==octave);
	}
	const int low[]={3,1,2,3,3,3,3,3,3},high[]={7,7,7,7,7,7,8,9,7};
	for (int octave=1;octave<=9;++octave) {
		CHECK(MEDKeys::selectOctave(Octave12,octave,true)==low[octave-1]);
		CHECK(MEDKeys::selectOctave(Octave56,octave,true)==high[octave-1]);
	}
	for (int i=1;i<=3;++i) CHECK(MEDKeys::selectOctave(lookup(0x50+i,0,true),1,true)==3+i);
	CHECK(!MEDKeys::selectOctave(RowStart,1,true));
	CHECK(MEDKeys::notePitch(1,0,false)==13 && MEDKeys::notePitch(1,12,false)==25);
	CHECK(MEDKeys::notePitch(1,0,true)==37 && MEDKeys::notePitch(1,12,true)==49);
	CHECK(MEDKeys::notePitch(7,11,true)==120 && MEDKeys::notePitch(7,12,true)==109);
	CHECK(MEDKeys::notePitch(9,23,true)==120);
	CHECK(lookup(0x33,128,true)==CopyTrack && lookup(0x33,65,true)==CopyBlock);
	CHECK(lookup(0x2e,8,true)==InsertAdvance && lookup(0x05,8,true)==None);
	CHECK(lookup(0x2e,4,true)==InsertAdvance && lookup(0x2e,0,true)==None);
	CHECK(lookup(0x4f,1,true)==PrevInstrument && lookup(0x4e,2,true)==NextInstrument);
	CHECK(lookup(0x46,1,true)==EraseCell && lookup(0x46,0,true)==EraseNote);
	const int positions[]={0,15,31,47,62};
	for (int i=0;i<5;++i) {
		const Action key=lookup(0x55+i,0,true);
		CHECK(key==RowStart+i);
		CHECK(MEDKeys::destination(key,63)==positions[i]);
		CHECK(MEDKeys::destination(key,1)==0);
	}
}

static void checkMEDPaths()
{
	MEDPaths paths;
	auto read=[&](const char *text) {
		FILE *f=std::tmpfile();
		CHECK(f && std::fputs(text,f)>=0);
		std::rewind(f);
		bool ok=paths.read(f);
		std::fclose(f);
		return ok;
	};
	CHECK(read("*Work:Sounds/\r\nLead::2/80\r\nBass::M1/11\r\n*RAM:\r\nTom"));
	CHECK(paths.dirs.size()==2);
	CHECK(paths.dirs[0].file(paths.dirs[0].names[1])=="Work:Sounds/Bass");
	CHECK(paths.dirs[1].file("Tom")=="RAM:Tom");
	unsigned channel=0,preset=0;
	CHECK(MEDPaths::midi(paths.dirs[0].names[1],channel,preset) && channel==1 && preset==11);
	CHECK(MEDPaths::midi("Brass::m16/128",channel,preset) && channel==16 && preset==128);
	CHECK(MEDPaths::midi("Keys::M8",channel,preset) && channel==8 && preset==0);
	CHECK(MEDPaths::midi("Lead::M12/0",channel,preset) && channel==12 && preset==0);
	for (const char *bad:{"Plain","Loop::2/80","A::M","B::M/2","C::M17/1","D::m0/1",
	                      "E::M1/129","F::m1/","G::M1/0x20","H::M4294967297/2","I::M1/2/3"})
		CHECK(!MEDPaths::midi(bad,channel,preset) && channel==12 && preset==0);
	unsigned start=0,repeat=0;
	CHECK(MEDPaths::loop(paths.dirs[0].names[0],82,start,repeat) && start==2 && repeat==80);
	CHECK(MEDPaths::loop("Odd::3/81",82,start,repeat) && start==2 && repeat==80);
	for (const char *bad:{"Bass::M1/11","No loop","Past end::4/80","Empty::1/","No start::/4",
	                      "Huge::42949672960/4","Trailing::1/4a","Short::0/1"})
		CHECK(!MEDPaths::loop(bad,82,start,repeat));
	CHECK(!paths.addDirectory("work:sounds")->add("lead"));
	CHECK(paths.dirs.size()==2);
	for (const char *invalid:{"orphan\n", "*RAM:\nSYS:Startup\n", "*Work://bad\n",
	                          "*RAM:\n/parent\n", "*../\n", "*RAM:\nfoo\033c\n",
	                          "*RAM:\n::M1/2\n", "*RAM:\n..\n"}) CHECK(!read(invalid));
	CHECK(!read(("*RAM:\n"+std::string(512,'x')).c_str()));
	CHECK(paths.dirs.size()==2 && paths.dirs[0].names.size()==2);
	FILE *f=std::tmpfile();
	CHECK(f && paths.write(f));
	std::rewind(f);
	char text[128]={};
	CHECK(std::fread(text,1,sizeof(text)-1,f)>0);
	std::fclose(f);
	CHECK(!std::strcmp(text,"*Work:Sounds/\nLead::2/80\nBass::M1/11\n*RAM:\nTom\n"));
	CHECK(paths.addDirectory("DH0:Samples")->file("Kit.xi")=="DH0:Samples/Kit.xi");
	CHECK(paths.dirs.back().file("..").empty());
	CHECK(read("") && paths.dirs.empty());

	using namespace TrackerActions;
	struct Library : MEDLibrary {
		using MEDLibrary::paths;
		using MEDLibrary::choose;
	} library;
	auto *dir=library.paths.addDirectory("/tmp/samples");
	CHECK(dir && dir->add("kick.wav::2/80"));
	MEDPaths::Directory::Scan scan(*dir);
	scan.add("KICK.wav");
	scan.add("Hat.XI");
	scan.add("../parent");
	CHECK(dir->names.size()==2);
	CHECK(library.choose(SelectName,0)==LoadSample);
	CHECK(!strcmp(library.path(),"/tmp/samples/kick.wav"));
	CHECK(!strcmp(library.entry(),"kick.wav::2/80"));
	CHECK(library.choose(SelectName,1)==LoadInstrument);
	CHECK(library.choose(ArmDelete,0)==None);
	CHECK(library.choose(SelectName,0)==ListDeleteFile && dir->names.size()==2);
	bool called=false;
	auto fail=[&](const char *) { called=true; return false; };
	CHECK(!library.removeSelected("/tmp/samples/Hat.XI",fail) && !called);
	CHECK(!library.removeSelected("/tmp/samples/kick.wav",fail) && called);
	CHECK(dir->names.size()==2);
	CHECK(library.choose(SelectName,0)==LoadSample);
	CHECK(library.choose(ForgetName,0)==None && library.choose(SelectName,0)==None);
	CHECK(dir->names.size()==1 && dir->names.front()=="Hat.XI");
	CHECK(dir->add("Lead::M2/11") && dir->add("Bad::m1/200"));
	CHECK(library.choose(SelectName,1)==LoadInstrument && !*library.path());
	CHECK(!strcmp(library.entry(),"Lead::M2/11"));
	for (int i=1;i<=2;++i) {
		CHECK(library.choose(ArmDelete,0)==None);
		CHECK(library.choose(SelectName,i)==None && !*library.path());
	}
	CHECK(dir->names.size()==3);
	CHECK(library.choose(ForgetName,0)==None && library.choose(SelectName,1)==None);
	CHECK(dir->names.size()==2 && dir->names.back()=="Bad::m1/200");
	CHECK(library.paths.addDirectory("RAM:"));
	CHECK(library.choose(SelectDir,1)==None && library.current()->path=="RAM:");
	CHECK(library.choose(ForgetDir,0)==None && library.choose(SelectDir,0)==None);
	CHECK(library.paths.dirs.size()==1 && library.current()->path=="RAM:");
	CHECK(library.choose(ForgetDir,0)==None && library.choose(SelectDir,0)==None);
	CHECK(!library.current() && library.choose(SelectName,0)==None);
}

static void testMEDSampleRate()
{
	using namespace MEDSampleTools;
	const Rate octaveUp={2,1},octaveDown={1,2},fifth={428,285};
	CHECK(octaveUp.length(3)==0 && octaveUp.length(9)==4);
	CHECK(octaveDown.length(65535)==131070 && octaveDown.length(65536)==0);
	CHECK(fifth.length(2048)==1363);
	TXMSample s={};
	mp_sbyte input[]={56,102,-10,1,99,-128,127,7};
	s.sample=input;
	s.samplen=8;
	// Hunk 30+$249c on the original 68k routine, with a silent guard.
	const mp_sbyte half[]={56,46,50,0};
	const mp_sbyte eleven[]={56,89,102,-10,-3,1,99,-128,57,127,7};
	const mp_sbyte twice[]={56,79,102,46,-10,-5,1,50,99,-14,-128,-1,127,67,7,4};
	mp_ubyte out[16];
	convertRate(s,out,4);
	CHECK(!std::memcmp(out,half,sizeof(half)));
	convertRate(s,out,11);
	CHECK(!std::memcmp(out,eleven,sizeof(eleven)));
	convertRate(s,out,16);
	CHECK(!std::memcmp(out,twice,sizeof(twice)));
	mp_sword wide[]={-32768,32767,16384,-16384},converted[8]={};
	s.type=16;
	s.samplen=4;
	s.sample=reinterpret_cast<mp_sbyte *>(wide);
	convertRate(s,reinterpret_cast<mp_ubyte *>(converted),8);
	CHECK(converted[0]==-32768 && converted[1]==-1 && converted[2]==32767);
	CHECK(converted[5]==0 && converted[6]==-16384 && converted[7]==-8192);
	s.loopstart=10;
	s.looplen=14;
	unsigned start,size;
	octaveUp.loop(s,16,start,size);
	CHECK(start==4 && size==6);
	octaveDown.loop(s,48,start,size);
	CHECK(start==20 && size==28);
	s.looplen=4;
	octaveUp.loop(s,16,start,size);
	CHECK(!start && !size);
}

static void testMEDRecorder()
{
	using namespace TrackerActions;
	using R=MEDRecorder;
	struct Signal : MEDInput {
		int pos=0;
		bool ready=true,failed=false;
		bool discard() override { pos=0; ready=true; return !failed; }
		int read(short *out,int) override
		{
			if (failed) return -1;
			if (!ready) return 0;
			ready=false;
			const short input[]={-32768,0,32767,1024,-1024,512};
			for (int i=0;i<3;++i) out[i]=input[pos++];
			return 3;
		}
	};
	R r;
	CHECK(R::rate(428)==8287 && R::rate(429)==8287 && R::rate(160)==22168);
	// A compact monitor wraps at the visible width. Empty polls leave
	// the graph alone, and triggering discards all preview samples.
	R compact(4);
	Signal *preview=new Signal;
	CHECK(compact.open(std::unique_ptr<MEDInput>(preview),0,0));
	bool updated=false;
	CHECK(compact.poll(1,&updated)==None && updated);
	CHECK(compact.poll(2,&updated)==None && !updated);
	preview->ready=true;
	CHECK(compact.poll(3,&updated)==None && updated);
	CHECK(compact.levels()[0]==31 && compact.levels()[1]==32 &&
	      compact.levels()[2]==63 && compact.levels()[3]==33);
	CHECK(!compact.recorded() && compact.poll(3004)==PCMInputError);
	compact.close();
	CHECK(!r.open(nullptr,16,0));
	CHECK(!r.open(std::unique_ptr<MEDInput>(new Signal),R::MaxLength+1,0));
	r.resize(999);
	CHECK(r.mode()==R::Resize && r.length()==999 && !r.live());
	CHECK(R::control(r.mode(),R::Clear)==PCMBlank);
	CHECK(R::control(r.mode(),R::Retain)==PCMRetain);
	CHECK(R::control(r.mode(),R::Escape)==PCMCancel);
	auto *source=new Signal;
	CHECK(r.open(std::unique_ptr<MEDInput>(source),0,100));
	CHECK(r.mode()==R::Monitor && r.poll(115)==None && !r.recorded());
	CHECK(r.levels()[0]==0 && r.levels()[1]==32 && r.levels()[2]==63);
	CHECK(R::control(r.mode(),R::Right)==PCMCancel && R::control(r.mode(),R::Left)==PCMCancel);
	CHECK(r.poll(3116)==PCMInputError);
	r.close();
	source=new Signal;
	CHECK(r.open(std::unique_ptr<MEDInput>(source),5,0));
	CHECK(R::control(r.mode(),R::Right)==PCMCancel && R::control(r.mode(),R::Left)==PCMStartTake);
	CHECK(r.poll(10)==None && source->pos==3 && !r.recorded());
	CHECK(r.trigger(20) && source->pos==0 && r.mode()==R::Recording);
	CHECK(R::control(r.mode(),R::Escape)==PCMCancel && R::control(r.mode(),R::Right)==PCMFinish);
	CHECK(r.poll(30)==None && r.recorded()==3);
	source->ready=true;
	CHECK(r.poll(40)==PCMFinish && r.recorded()==5 && r.poll(50)==PCMFinish);
	auto take=r.finish();
	CHECK(!r.live() && r.mode()==R::Idle && take[0]==-32768 && !take[1] && take[2]==32767);
	CHECK(take[3]==1024 && take[4]==-1024);
	source=new Signal;
	CHECK(r.open(std::unique_ptr<MEDInput>(source),4,0));
	source->failed=true;
	CHECK(r.poll(1)==PCMInputError && !r.trigger(2) && !r.live());
}

static void testMEDNoiseAndTransfer()
{
	using namespace MEDSampleTools;
	// Hunk 32+$11fc with controlled VBeamPos readings and a fixed
	// source address. The last selected sample must stay untouched.
	const mp_sbyte input[]={0,5,120,-128,-16,64,-56,90,0,-2,1,-3,30,22};
	const mp_sbyte expected[]={-112,-41,92,-22,-37,65,-45,-32,-114,-90,-11,-112,124,22};
	mp_sbyte values[140]={};
	TXMSample s={};
	s.sample=values;
	s.samplen=140;
	for (bool split:{false,true}) {
		std::copy(input,input+14,values+1);
		int beam=141;
		noise(s,1,15,125,split,0x41200010,[&]{ int y=beam%312; beam+=71; return y; });
		for (int i=0;i<14;++i)
			CHECK(values[i+1]==(split ? clamp(expected[i],-64,63) : expected[i]));
		CHECK(!values[0] && !values[15] && beam==141+14*71);
	}
	MEDWave work={};
	for (int i=0;i<140;++i) values[i]=i-100;
	toSynth(s,3,140,work);
	CHECK(work.size==128 && work.points[0]==-97 && work.points[127]==30);
	toSynth(s,0,9,work);
	CHECK(work.size==8 && work.points[7]==-93);
	toSynth(s,9,10,work);
	CHECK(work.size==2 && work.points[0]==-91 && work.points[1]==-90);
	toSynth(s,139,140,work);
	CHECK(work.size==2 && work.points[0]==39 && work.points[1]==0);
	mp_sword wide[]={-32768,32767,129,-1};
	s.sample=reinterpret_cast<mp_sbyte *>(wide);
	s.type=16;
	s.samplen=4;
	toSynth(s,0,4,work);
	CHECK(work.size==4 && work.points[0]==-128 && work.points[1]==127 && !work.points[2] && work.points[3]==-1);
	noise(s,0,4,9999,true,0x41200010,[]{return 141;});
	CHECK(wide[0]==-16384 && wide[1]>=-16384 && wide[1]<16384 && wide[3]==-1);
}

static void testMEDResize()
{
	for (int bits:{8,16}) {
		mp_sword output[16]={};
		auto *source=TXMSample::allocPaddedMem(12*(bits/8));
		TXMSample s={};
		s.sample=reinterpret_cast<mp_sbyte *>(source);
		s.samplen=12;
		s.type=bits==16 ? 17 : 1;
		s.loopstart=2;
		s.looplen=4;
		for (unsigned i=0;i<12;++i) s.setSampleValue(source,i,int(i)*(bits==16 ? 700 : 7)-32);
		s.postProcessSamples();
		auto *bytes=reinterpret_cast<mp_ubyte *>(output);
		for (unsigned count:{2u,7u,12u,15u}) for (bool retain:{false,true}) {
			std::memset(output,0x55,sizeof(output));
			unsigned start=99,size=99;
			MEDSampleTools::resize(s,bytes,count,retain,start,size);
			// Hunk 32+$6d4 clears the loop on *every* shrink, including 12 to 7.
			CHECK(start==(retain && count>=12 ? 2u : 0u));
			CHECK(size==(retain && count>=12 ? 4u : 0u));
			for (unsigned i=0;i<count;++i) {
				const int actual=bits==16 ? output[i] : reinterpret_cast<mp_sbyte *>(bytes)[i];
				CHECK(actual==(retain && i<12 ? int(i)*(bits==16 ? 700 : 7)-32 : 0));
			}
			CHECK(bytes[count*(bits/8)]==0x55);
		}
		TXMSample::freePaddedMem(source);
	}
}

static void testMissingSample()
{
	XModule module;
	SampleLoaderGeneric missing("missing-sample-directory/absent.wav",module);
	CHECK(!missing.identifySample());
	CHECK(!missing.getNumChannels());
	CHECK(missing.loadSample(0,0)==MP_UNSUPPORTED_FORMAT);
}

static void testMEDSampleTools()
{
	using namespace MEDSampleTools;
	mp_sbyte values[]={22,0,64,0,0,0,0,22};
	TXMSample s={};
	s.sample=values;
	s.samplen=8;
	filter(s,1,7,16,1,false);
	CHECK(values[0]==22 && values[2]==32 && values[3]==8 && values[4]==2 && values[7]==22);
	filter(s,1,7,16,2,true);
	CHECK(values[2]==32 && values[3]==16 && values[4]==-12 && values[5]==0);
	for (int i=1;i<7;++i) values[i]=80;
	volume(s,1,5,50,150,false);
	CHECK(values[1]==40 && values[2]==60 && values[3]==80 && values[4]==100 && values[5]==80);
	volume(s,1,7,200,200,true);
	CHECK(values[0]==22 && values[1]==63 && values[6]==63 && values[7]==22);
	values[2]=values[4]=0;
	CHECK(loopPoint(s,0,0,8,2,true)==2 && loopPoint(s,8,0,8,-2,true)==4);
	CHECK(loopPoint(s,4,0,8,2,true)==8 && loopPoint(s,4,0,8,2,false)==6);
	mp_sword wide[]={17,24000,0,0,0,0,0,18};
	s.type=16;
	s.sample=reinterpret_cast<mp_sbyte *>(wide);
	echo(s,1,7,2,64,2);
	CHECK(wide[0]==17 && wide[1]==24000 && wide[3]==18000 && wide[5]==9000 && wide[7]==18);
	wide[2]=-24000;
	volume(s,1,3,200,200,false);
	CHECK(wide[1]==32767 && wide[2]==-32768);
}

int main(int argc, char **argv)
{
	checkMEDPaths();
	checkMEDShortcuts();
	if (argc==3 || (argc==4 && !std::strcmp(argv[3],"--editor"))) {
		XModule m;
		CHECK(m.loadModule(argv[1])==MP_OK);
		if (argc==4) CHECK(m.prepareMEDEditor(32));
		reserveOutput(argv[2]);
		CHECK(m.saveMEDModule(argv[2])==MP_OK);
		XModule copy;
		CHECK(copy.loadModule(argv[2])==MP_OK);
		CHECK(copy.header.patnum==m.header.patnum && copy.header.ordnum==m.header.ordnum);
		CHECK(copy.header.speed==m.header.speed && copy.header.tempo==m.header.tempo);
		return 0;
	}
	for (unsigned i=0; i<4; ++i) { testMED(i); testMEDCollection(i); }
	testOrderEditor();
	testBlockEditor();
	testProgramKeys();
	testSamplePool();
	testSynchronousMixer();
	testMEDEditorSlots();
	testMEDTiming();
	testMMDC();
	testMEDNativeEditor();
	testMEDResize();
	testMissingSample();
	testMEDSampleTools();
	testMEDNoiseAndTransfer();
	testMEDRecorder();
	testMEDSampleRate();
	testMEDVolumes();
	testMEDTranspose();
	testMEDRange();
	testMEDHoldDecay();
	testClassicTempo();
	MidiInputFilter input;
	CHECK(input.acceptNote(0,16,60,true));
	input.channel[0]=2;
	CHECK(!input.acceptNote(0,1,60,true));
	CHECK(!input.acceptNote(0,1,60,false));
	CHECK(input.acceptNote(1,16,60,false));
	CHECK(input.acceptNote(0,2,60,true));
	input.channel[0]=17;
	CHECK(!input.acceptNote(0,2,61,true));
	CHECK(input.acceptNote(0,2,60,false));
	testMidiBytes();
	testMidi();
	testMidiContinue();
	testOutputClock();
	testBeatClock();
	testExternalRowLoop();
	testMEDMidiEffects();
	testMEDInputMap();
	testMidiEffectReset();
	testMEDChordEntry();
	testMEDMessageFile();
	testMEDMidiCapture();
	testMEDMessageEditor();
	testMEDMidiMessages();
	testClassicMeters();
	for (unsigned flags=0;flags<8;++flags) testMEDPlayFlags(flags&1,flags&2,flags&4);
	testRecordingPosition();
	testAuditionChannels();
	testPaulaSplit();
	CHECK(testPaulaSplitLoop()==0);
	testClassicSampleClock();
	testClassicSynthRetrigger();
	for (auto rate:{PaulaSplit::Rate::Normal,PaulaSplit::Rate::M68000}) {
		testSplitClock(false,rate);
		testSplitClock(true,rate);
	}
	testSynthEditor();
	testScore();
	testScoreWindow();
	testScoreTies();
	testScoreVoices();
	testScorePrinting();
	testNotation();
	testClassicSettings();
	testCommands();
	testSynth();
	testManyWaves();
	for (unsigned hardware : {4u,16u})
		for (unsigned n : {2u,hardware,hardware+1,32u})
			for (bool ramping : {false,true}) testSplit(n,hardware,ramping);
}
