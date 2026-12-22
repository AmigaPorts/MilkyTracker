#ifndef TRACKER_MED_SAMPLE_TOOLS_H
#define TRACKER_MED_SAMPLE_TOOLS_H

#include "XModule.h"

// All ranges use the sample editor's exclusive upper bound. The v4
// routines work on signed bytes. Keep the extra precision for 16-bit PCM.
namespace MEDSampleTools {
inline int clamp(int x,int low,int high) { return x<low ? low : x>high ? high : x; }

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
