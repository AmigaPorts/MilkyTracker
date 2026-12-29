#ifndef MILKYTRACKER_MED_WAVE_EDITOR_H
#define MILKYTRACKER_MED_WAVE_EDITOR_H

#include <algorithm>
#include <cmath>

// Work on a copy. No player or DMA pointers survive a change of instrument.
struct MEDWave
{
	int size;
	signed char points[128];
	enum Shape { Sine, Down, Triangle, Up, Square, Noise, Zero };
	void generate(Shape shape,unsigned &seed)
	{
		// Resample one cycle into the existing wave, with no change to
		// the DMA allocation or loop length.
		for (int i=0;i<size;++i) {
			const int phase=128*i/size;
			switch (shape) {
			case Sine: points[i]=std::lround(127*std::sin(6.283185307179586*i/size)); break;
			case Down: points[i]=127-2*phase; break;
			case Up: points[i]=2*phase-127; break;
			case Triangle: points[i]=std::max(-127,std::min(127,phase<32?4*phase:phase<96?256-4*phase:4*phase-512)); break;
			case Square: points[i]=phase<64 ? 127 : -128; break;
			case Noise: seed=1664525u*seed+1013904223u; points[i]=int(seed>>24)-128; break;
			case Zero: points[i]=0; break;
			}
		}
	}
	void copyRange(const MEDWave &src,int first,int last)
	{
		size=last-first+1;
		std::copy_n(src.points+first,size,points);
	}
	void paste(const MEDWave &src,int first)
	{
		std::copy_n(src.points,std::min(src.size,size-first),points+first);
	}
	void mix(const MEDWave &src,bool add)
	{
		for (int i=0;i<std::min(size,src.size);++i) {
			int sum=points[i]+src.points[i];
			points[i]=add ? std::max(-128,std::min(127,sum)) : sum>>1;
		}
	}
	void line(int from,int to,int level)
	{
		if (from>to) {
			for (int i=from-1;i>to;--i) points[i]=points[from]+(level-points[from])*(from-i)/(from-to);
		} else {
			for (int i=from+1;i<to;++i) points[i]=points[from]+(level-points[from])*(i-from)/(to-from);
		}
		points[to]=level;
	}
	void volume(int start,int end,int percent)
	{
		for (int i=start;i<=end;++i)
			points[i]=std::max(-128,std::min(127,points[i]*percent/100));
	}
	// The v4 stretch accumulator advances in 1/256-sample steps.
	// Average skipped input points on compression, interpolate repeats
	// on expansion. The split point itself belongs to the second part.
	static void resample(const signed char *src,int count,signed char *dst,int length,bool hasNext)
	{
		if (!length) return;
		const int step=count*256/length;
		int current=src[0],value=current,offset=0,consumed=0;
		for (int i=0;i<length;++i) {
			dst[i]=value;
			if (i+1==length) break;
			int next=(i+1)*step/256;
			if (next>consumed) {
				const int n=next-consumed;
				int sum=0;
				while (consumed<next) sum+=src[++consumed];
				value=current=sum/n;
				offset=0;
			} else if (consumed+1<count || hasNext) {
				offset+=step;
				value=current+(src[consumed+1]-current)*offset/256;
			}
		}
	}
	bool stretch(int split,int delta)
	{
		const int dest=split+delta;
		if (split<0 || split>=size || dest<0 || dest>=size) return false;
		const MEDWave src=*this;
		resample(src.points,split,points,dest,true);
		resample(src.points+split,size-split,points+dest,size-dest,false);
		return true;
	}
	void doubleCycle(int start,int end)
	{
		int half=(end-start+1)/2;
		for (int i=0;i<half;++i) points[start+i]=points[start+2*i];
		std::copy_n(points+start,half,points+start+half);
	}
};
#endif
