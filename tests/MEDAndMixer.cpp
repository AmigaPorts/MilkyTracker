// Self-contained fixtures. No copyrighted modules or Amiga runtime required.
#include "XModule.h"
#include "ChannelMixer.h"
#include "MixerProxy.h"
#include "ProxyProcessor.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>

#define CHECK(e) do { if (!(e)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #e); std::exit(1); } } while (0)

namespace {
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
		FILE *f = std::fopen(file,"wb");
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
	CHECK(m.header.speed == 125 && m.header.tempo == 7);
	CHECK(m.header.smpnum == 1 && m.smp[0].relnote == -1 && m.smp[0].sample[0] == 42);
	const mp_ubyte *row = m.phead[0].patternData;
	CHECK(row[0] == (v==3 ? 13 : 37) && row[1]==1 && row[2]==0x1c && row[3]==7);
	b.word(1204,0x70); // 16-bit stereo delta, separate left and right planes
	b.word(1206,1000); b.word(1222,2000);
	CHECK(b.load(m)==MP_OK);
	CHECK(m.smp[0].samplen==8 && m.smp[0].getSampleValue(1)==1500);
	b.resize(1223);
	CHECK(b.load(m)!=MP_OK);
	b.dword(4,b.size());
	CHECK(b.load(m)!=MP_OK);
	b.dword(864,0xfffffffe);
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

int main()
{
	for (unsigned i=0; i<4; ++i) testMED(i);
	for (unsigned n : {2,4,8}) { testSplit(n,false); testSplit(n,true); }
}
