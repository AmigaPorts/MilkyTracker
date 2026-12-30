#ifndef MILKYTRACKER_CLASSIC_METERS_H
#define MILKYTRACKER_CLASSIC_METERS_H

#include <cstring>
#include "NoteEvents.h"

namespace TrackerActions
{
// E1 indexes instruments and pitches. E2 indexes playback channels.
// A retrigger replaces the height even if the new note is quieter.
struct ClassicMeters
{
	enum { Instruments=31, Pitches=43, Channels=4, Height=32, Peak=63, MeterWidth=24 };
	unsigned char instruments[Instruments]={}, pitches[Pitches]={}, channels[Channels]={};

	// Eight RGB4 stops from the PAL meter. Native MUI dithers between
	// adjacent pens. A true-colour display can interpolate them directly.
	struct Ramp {
		int step=0,n,d;
		explicit Ramp(int y) {
			static const int stops[]={0,5,9,13,17,22,25,29};
			const int band=y<=3 ? 0 : y>=61 ? 29 : (y-3)/2;
			while (band>stops[step+1]) ++step;
			n=band-stops[step];
			d=stops[step+1]-stops[step];
		}
		static unsigned short color(int index) {
			static const unsigned short rgb[]={0xf21,0xf72,0xfb2,0xff3,0x9f2,0x0f0,0x0c0,0x080};
			return rgb[index];
		}
		int component(int shift) const {
			int a=(color(step)>>shift)&15,b=(color(step+1)>>shift)&15;
			return (a*(d-n)+b*n)*17/d;
		}
	};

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

	// Consume actual note starts, including retriggers, and decay on the
	// PAL vertical blank clock independently of the display refresh rate.
	bool advance(NoteEvents &notes,unsigned now,unsigned &lastDecay,int offset,int bank,
	             bool bankChanged,bool history,bool bars)
	{
		unsigned frames=(now-lastDecay)/20;
		lastDecay+=frames*20;
		bool changed=decay(frames);
		// Clearing a visible bank is a frame change even when no new
		// note arrives and less than one PAL frame has elapsed.
		if (!history) {
			for (auto &level:instruments) changed|=lower(level,Height);
			for (auto &level:pitches) changed|=lower(level,Height);
		}
		if (!bars || bankChanged)
			for (auto &level:channels) changed|=lower(level,Peak);
		NoteEvents::Start event;
		while (notes.pop(event)) {
			trigger(history ? event.instrument : 0,event.note-offset,
			        bars ? int(event.channel)-bank : -1,event.volume);
			changed=true;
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
