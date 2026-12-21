// Self-contained fixtures. No copyrighted modules or Amiga runtime required.
#include "XModule.h"
#include "ChannelMixer.h"
#include "PlayerSTD.h"
#include "MixerProxy.h"
#include "ProxyProcessor.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>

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

	int load(XModule &module)
	{
		const char *file = "milkyplay-test.med";
		FILE *f = std::fopen(file,"wbx");
		CHECK(f && std::fwrite(data(),1,size(),f) == size());
		CHECK(!std::fclose(f));
		int result = module.loadModule(file);
		std::remove(file);
		return result;
	}
};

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
	// Reject an unsupported command before touching an existing destination.
	m.phead[0].patternData[2]=0xee;
	CHECK(m.saveMEDModule(output)==MP_UNSUPPORTED);
	CHECK(copy.loadModule(output)==MP_OK && copy.smp[0].getSampleValue(0)==42);
	m.phead[0].patternData[2]=0x1c;
	std::remove(output);

	// Exercise the XM intermediate used by the editor's openSong path.
	const char *xm="milkyplay-edit.xm";
	reserveOutput(xm);
	CHECK(m.saveExtendedModule(xm)==MP_OK);
	CHECK(copy.loadModule(xm)==MP_OK);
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
	b.resize(1223);
	CHECK(b.load(m)!=MP_OK);
	b.dword(4,b.size());
	CHECK(b.load(m)!=MP_OK);
	b.dword(864,0xfffffffe);
	CHECK(b.load(m)!=MP_OK);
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
	b[1222]=0xf5;
	CHECK(b.load(m)==MP_OK && m.venvs[0].type==5);
	b.dword(1482,0xfffffffc);
	CHECK(b.load(m)!=MP_OK);
}

struct Paula : ProxyProcessor
{
	unsigned voices = 0, frames = 0, count = 0;
	void playSample(ChannelMixer::TMixerChannel *c) override
	{
		CHECK(c->index < 4);
		voices |= 1u << c->index;
	}
	void tickDone(ChannelMixer::TMixerChannel *, mp_uint32 channels) override
	{
		count = channels;
		++frames;
	}
};

struct Mixer : ChannelMixer
{
	unsigned ticks = 0;
	mp_sbyte data[128] = {};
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
		playSample(i,data+16,NULL,NULL,NULL,64,0,0,false,0,64,1|MP_SAMPLE_RESTART);
		setFreq(i,8000);
	}
};

void testSplit(unsigned n, bool ramping)
{
	Paula paula;
	MixerProxyPaulaAHI proxy(&paula);
	Mixer mixer(n,ramping);
	mp_sword out[960];
	proxy.setBuffer(MixerProxyMixDown::MixDownBuffer,out);
	for (unsigned i=0; i<std::min(n,4u); ++i) mixer.voice(i);
	CHECK(proxy.lock(480,8));
	mixer.mix(&proxy);
	proxy.unlock(NULL);
	CHECK(mixer.ticks==5 && paula.frames==1 && paula.count==std::min(n,4u));
	CHECK(paula.voices==(1u<<paula.count)-1);
	for (auto sample : out) CHECK(sample==0);
	if (n<=4) return;
	mixer.voice(4);
	CHECK(proxy.lock(480,8));
	mixer.mix(&proxy);
	proxy.unlock(NULL);
	CHECK(mixer.ticks==10 && paula.frames==2);
	CHECK(std::any_of(out,out+960,[](mp_sword s){ return s!=0; }));
}
}

int main(int argc, char **argv)
{
	if (argc==3) {
		XModule m;
		CHECK(m.loadModule(argv[1])==MP_OK);
		reserveOutput(argv[2]);
		CHECK(m.saveMEDModule(argv[2])==MP_OK);
		XModule copy;
		CHECK(copy.loadModule(argv[2])==MP_OK);
		CHECK(copy.header.patnum==m.header.patnum && copy.header.ordnum==m.header.ordnum);
		CHECK(copy.header.speed==m.header.speed && copy.header.tempo==m.header.tempo);
		return 0;
	}
	for (unsigned i=0; i<4; ++i) testMED(i);
	testMEDTiming();
	testSynth();
	for (unsigned n : {2,4,8}) { testSplit(n,false); testSplit(n,true); }
}
