#ifndef TRACKER_MED_SAMPLE_TOOLS_H
#define TRACKER_MED_SAMPLE_TOOLS_H

#include "XModule.h"
#include "TrackerActions.h"
#include "MEDWaveEditor.h"
#include <cstring>

// All ranges use the sample editor's exclusive upper bound. The v4
// routines work on signed bytes. Keep the extra precision for 16-bit PCM.
namespace MEDSampleTools {
inline int clamp(int x,int low,int high) { return x<low ? low : x>high ? high : x; }

// Hunk 32+$690 allocates a zeroed replacement and retains the common
// prefix. Shrinking calls +$2334 with zero, even if the old loop fits.
inline void resize(TXMSample &sample,mp_ubyte *output,unsigned count,bool retain,unsigned &start,unsigned &size)
{
	start=size=0;
	const unsigned copied=retain && sample.sample ? (count<sample.samplen ? count : sample.samplen) : 0;
	for (unsigned i=0;i<copied;++i) sample.setSampleValue(output,i,sample.getSampleValue(i));
	const unsigned bytes=sample.type&16 ? 2 : 1;
	std::memset(output+copied*bytes,0,(count-copied)*bytes);
	if (copied && count>=sample.samplen && sample.loopstart<sample.samplen &&
	    sample.looplen<=sample.samplen-sample.loopstart) {
		start=sample.loopstart;
		size=sample.looplen;
	}
}

// SMPED stores PITCH and DEST as Paula periods. Hunk 32+$1416
// scales the whole buffer, even when only a range is selected.
struct Rate {
	unsigned from,to;
	unsigned scale(unsigned n) const
	{
		return unsigned(static_cast<unsigned long long>(n)*to/from);
	}
	unsigned length(unsigned n) const
	{
		if (!from || !to) return 0;
		const auto size=static_cast<unsigned long long>(n)*to/from;
		return size>=2 && size<=131070 ? unsigned(size) : 0;
	}
	void loop(const TXMSample &s,unsigned count,unsigned &start,unsigned &size) const
	{
		// v4 scales start and repeat in Paula words, independently.
		start=scale(s.loopstart/2)*2;
		size=scale(s.looplen/2)*2;
		if (start>=count || size<4) { start=size=0; return; }
		if (size>count-start) size=(count-start)&~1u;
		if (size<4) start=size=0;
	}
};

inline Rate conversion(TrackerActions::Action a,int pitch,int destination)
{
	if (a==TrackerActions::PCMOctaveUp) return {2,1};
	if (a==TrackerActions::PCMOctaveDown) return {1,2};
	return {unsigned(pitch),unsigned(destination)};
}

// Hunk 30+$249c starts at sample zero. On each whole source step,
// average all newly crossed samples and restart the interpolation
// fraction. At the end use a silent guard instead of reading past PCM.
inline void convertRate(TXMSample &s,mp_ubyte *output,unsigned count)
{
	if (!s.samplen || !count) return;
	const unsigned step=unsigned((static_cast<unsigned long long>(s.samplen)<<8)/count);
	unsigned index=0,phase=0,fraction=0;
	int base=s.getSampleValue(0);
	for (unsigned i=0;i<count;++i) {
		int value=base;
		if (fraction) {
			const int next=index+1<s.samplen ? s.getSampleValue(index+1) : 0;
			value+=(next-base)*int(fraction)/256;
		}
		s.setSampleValue(output,i,value);
		if (i+1==count) break;
		phase+=step;
		const unsigned advance=phase>>8;
		phase&=255;
		if (advance) {
			int sum=0;
			for (unsigned j=0;j<advance;++j) sum+=s.getSampleValue(++index);
			base=sum/int(advance);
			fraction=0;
		} else fraction+=step;
	}
}

// Hunk 32+$11fc. The last selected point is a boundary for NOISE, unlike
// CLEAR. MUL.L wraps to 32 bits and the signed divide leaves the remainder
// in D1 for the second multiplication. Beam is sampled once per point.
template<class Beam>
void noise(TXMSample &s,int first,int limit,int amount,bool split,mp_uint32 address,Beam beam)
{
	const int scale=s.type&16 ? 256 : 1;
	const int peak=(split ? 64 : 128)*scale;
	mp_sword state=mp_sword(beam()<<8);
	for (int i=first;i<limit-1;++i,++address) {
		const int value=s.getSampleValue(i)+state*amount/(32768/scale);
		s.setSampleValue(i,clamp(value,-peak,peak-1));
		const mp_sint32 mixed=mp_sint32(mp_uint32(state)*address+56789u);
		state=mp_sword((mixed%23216)*int(beam()));
	}
}

// Hunk 32+$1510 copies the range into the synth work wave, in Paula
// words. A cursor at the very last point has no second byte to read.
inline void toSynth(TXMSample &s,int first,int limit,MEDWave &work)
{
	work.size=clamp(limit-first,2,128)&~1;
	for (int i=0;i<work.size;++i)
		work.points[i]=unsigned(first+i)<s.samplen ? s.getSampleValue(first+i)>>(s.type&16 ? 8 : 0) : 0;
}

// Hunk 32+$1082 and +$112e read the updated left neighbour on each pass.
// Keep both taps inside the selection even for a phase above one.
inline void filter(TXMSample &sample,int first,int limit,int depth,int phase,bool boost)
{
	const int peak=sample.type&16 ? 32768 : 128;
	const int weight=32+depth*2;
	for (int i=first+phase;i<limit-phase;++i) {
		const int taps=(sample.getSampleValue(i-phase)+sample.getSampleValue(i+phase))*depth;
		const int x=sample.getSampleValue(i);
		const int result=boost ? (weight*x-taps)/32 : (32*x+taps)/weight;
		sample.setSampleValue(i,clamp(result,-peak,peak-1));
	}
}

// Hunk 32+$c76 advances the 16.16 accumulator after each sample.
inline void volume(TXMSample &s,int first,int limit,int from,int to,bool split)
{
	const int peak=(s.type&16 ? 32768 : 128)/(split ? 2 : 1);
	const int step=(to-from)*65536/(limit-first);
	int delta=0;
	for (int i=first;i<limit;++i,delta+=step) {
		const int value=s.getSampleValue(i)*(from+(delta>>16))/100;
		s.setSampleValue(i,clamp(value,-peak,peak-1));
	}
}

// Hunk 32+$f40 calls hunk 18+$1294 for each repeat. Each pass feeds
// its clipped output to the next pass. Working backwards preserves
// the previous pass in place and avoids a second sample-sized buffer.
inline void echo(TXMSample &s,int first,int limit,int delay,int decay,int count)
{
	const int step=decay ? decay*64 : 16384/(count+1);
	int gain=16384;
	for (int pass=0;pass<count && delay<limit-first-1;++pass) {
		first+=delay;
		gain-=step;
		if (gain<=0) break;
		const int peak=s.type&16 ? 32768 : 128;
		for (int i=limit-1;i>=first;--i) {
			const int value=s.getSampleValue(i)+((s.getSampleValue(i-delay)*gain)>>14);
			s.setSampleValue(i,clamp(value,-peak,peak-1));
		}
	}
}

// The two zero searches at hunk 32+$12b6 and +$1364 advance one
// Paula word at a time. Never read the exclusive upper endpoint.
inline int loopPoint(TXMSample &s,int point,int low,int high,int step,bool search)
{
	do {
		point=clamp(point+step,low,high);
	} while (search && point>low && point<high && s.getSampleValue(point)!=0);
	return point;
}
}
#endif
