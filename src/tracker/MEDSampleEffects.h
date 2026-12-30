#ifndef TRACKER_MED_SAMPLE_EFFECTS_H
#define TRACKER_MED_SAMPLE_EFFECTS_H

// In-place operations shared by TXMSample and the 68000 MOD buffer.
// All upper bounds are exclusive, including those of a dragged range.
namespace MEDSampleTools {
inline int clamp(int x,int low,int high) { return x<low ? low : x>high ? high : x; }

// Hunk 32+$1082 and +$112e read the updated left neighbour on each pass.
// Keep both taps inside the selection even for a phase above one.
template<class Sample>
void filter(Sample &sample,int first,int limit,int depth,int phase,bool boost)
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
template<class Sample>
void volume(Sample &s,int first,int limit,int from,int to,bool split)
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
template<class Sample>
void echo(Sample &s,int first,int limit,int delay,int decay,int count)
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

template<class Sample>
void reverse(Sample &s,int first,int limit)
{
	for (int i=first,j=limit-1;i<j;++i,--j) {
		const int left=s.getSampleValue(i);
		s.setSampleValue(i,s.getSampleValue(j));
		s.setSampleValue(j,left);
	}
}

// The two zero searches at hunk 32+$12b6 and +$1364 advance one
// Paula word at a time. Never read the exclusive upper endpoint.
template<class Sample>
int loopPoint(Sample &s,int point,int low,int high,int step,bool search)
{
	do {
		point=clamp(point+step,low,high);
	} while (search && point>low && point<high && s.getSampleValue(point)!=0);
	return point;
}
}
#endif
