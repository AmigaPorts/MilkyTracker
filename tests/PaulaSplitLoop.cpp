// Also runnable as a standalone 68000 test with SamplePool.cpp.
#include "PaulaSplit.h"

int testPaulaSplitLoop()
{
	static mp_sbyte pcm[32768];
	for (unsigned i=0;i<sizeof(pcm);++i) pcm[i]=mp_sbyte(i*151+71);
	SamplePool::Entry entry={pcm,nullptr};
	ChannelMixer::TMixerChannel voices[20];
	auto &v=voices[0];
	v.sample=&entry;
	v.flags=ChannelMixer::MP_SAMPLE_PLAY|1;
	v.smplen=sizeof(pcm);
	PaulaSplit mix(PaulaSplit::Rate::M68000);
	mp_sbyte output[PaulaSplit::Capacity];
	// Exercise exact wraps, nonzero loop starts, fractional carry, large
	// positive advances and the most negative possible 16-bit index.
	struct Run { unsigned end, start, pitch, frames; };
	const Run runs[]={{32,0,1362<<10,32},{32,7,428<<10,52},{32768,0,257<<10,156},
	                  {513,127,(124<<10)+256,78},{97,65,(113<<10)+13,52},
	                  {64,32,1<<10,52},{4,0,1362<<10,1}};
	mix.period=1362;
	for (const auto &run:runs) {
		v.loopend=run.end;
		v.loopstart=run.start;
		v.period=run.pitch;
		mix.frames=run.frames;
		unsigned pos=0,frac=0;
		v.smppos=v.smpposfrac=0;
		const unsigned step=unsigned((mp_int64(mix.period)<<24)/run.pitch)<<2;
		for (int gain=64;gain>=0;gain-=8) {
			v.finalvoll=gain<<24;
			mix.render(0,voices,8,output);
			for (unsigned j=0;j<mix.frames;++j) {
				if (pos>=run.end) pos=run.start+(pos-run.end)%(run.end-run.start);
				if (output[j]!=(int(pcm[pos])*gain>>7)) return __LINE__;
				frac+=step;
				pos+=frac>>16;
				frac&=65535;
			}
			if (unsigned(v.smppos)!=pos || unsigned(v.smpposfrac)!=frac) return __LINE__;
		}
	}
	// Four full-scale negative inputs just fit a word. The fifth
	// voice on this output must select a wide accumulator.
	pcm[0]=-128;
	pcm[1]=127;
	for (int c=0;c<20;c+=4) {
		auto &voice=voices[c];
		voice.sample=&entry;
		voice.flags=ChannelMixer::MP_SAMPLE_PLAY|1;
		voice.smplen=voice.loopend=2;
		voice.smppos=voice.smpposfrac=voice.loopstart=0;
		voice.finalvoll=64<<24;
		voice.period=mix.period<<10;
	}
	mix.frames=2;
	mix.render(0,voices,16,output);
	if (output[0]!=-128 || output[1]!=127) return __LINE__;
	mix.render(0,voices,20,output);
	if (output[0]!=-80 || output[1]!=79) return __LINE__;
	return 0;
}
