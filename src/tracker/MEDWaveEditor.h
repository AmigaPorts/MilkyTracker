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
	void doubleCycle(int start,int end)
	{
		int half=(end-start+1)/2;
		for (int i=0;i<half;++i) points[start+i]=points[start+2*i];
		std::copy_n(points+start,half,points+start+half);
	}
};
#endif
