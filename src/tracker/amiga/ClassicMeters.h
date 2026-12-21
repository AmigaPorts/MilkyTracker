#ifndef MILKYTRACKER_AMIGA_CLASSIC_METERS_H
#define MILKYTRACKER_AMIGA_CLASSIC_METERS_H

#include <cstring>

namespace MUIInterface
{
// E1 indexes instruments and pitches. E2 indexes playback channels.
// A retrigger replaces the height even if the new note is quieter.
struct ClassicMeters
{
	enum { Instruments=31, Pitches=43, Channels=4, Height=32, Peak=63, MeterWidth=24 };
	unsigned char instruments[Instruments]={}, pitches[Pitches]={}, channels[Channels]={};

	void trigger(unsigned instrument, int pitch, int channel, unsigned volume)
	{
		if (volume>64) volume=64;
		if (channel>=0 && channel<Channels)
			channels[channel]=volume>Peak ? Peak : volume;
		unsigned level=(volume>>1)&~1u;
		if (!level || !instrument || instrument>Instruments) return;
		instruments[instrument-1]=level;
		if (pitch>0 && pitch<=Pitches) pitches[pitch-1]=level;
	}

	bool decay(unsigned frames)
	{
		bool changed=false;
		if (frames) {
			for (auto &level:instruments) changed|=lower(level,frames);
			for (auto &level:pitches) changed|=lower(level,frames);
			for (auto &level:channels) changed|=lower(level,frames*2);
		}
		return changed;
	}

private:
	static bool lower(unsigned char &level, unsigned delta)
	{
		if (!level) return false;
		level=level>delta ? level-delta : 0;
		return true;
	}
};

// One monochrome template per Paula voice. Two adjacent bits represent
// each successive signed six-bit sample, from top (-32) to bottom (+31).
struct ClassicTrace {
	enum { Samples=48, Width=Samples*2, Height=64, Stride=Width/8, Bytes=Stride*Height };
	static void prepare(unsigned char *mask, const signed char *samples)
	{
		std::memset(mask,0,Bytes);
		for (int i=0;i<Samples;++i)
			mask[(32+samples[i])*Stride+i/4]|=0xc0>>((i&3)*2);
	}
};
}

#endif
