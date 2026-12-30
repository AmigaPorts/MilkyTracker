// Display state only. The note transpose bytes here never affect the player.
#ifndef MILKYPLAY_MEDNOTATION_H
#define MILKYPLAY_MEDNOTATION_H

#include <cstring>

struct MEDNotation
{
	enum { Presets=5, Tracks=16, Instruments=63, Bytes=108 };
	enum Visibility { Hidden, Shown, Ghost };
	enum Flag { Flats=1, ThreeFour=2 };

	// Retain the reserved flag bits, unused track bits and expansion byte.
	// The five selected-track words are big endian, potentially unaligned.
	unsigned char data[Bytes];
	bool initialized, save;

	void reset()
	{
		std::memset(data,0,Bytes);
		std::memset(data+2,0xff,2*Presets);
		std::memset(data+12,1,Tracks); // Only preset one starts with all tracks visible.
		initialized=true;
		save=false;
	}
	void read(const unsigned char *src)
	{
		std::memcpy(data,src,Bytes);
		initialized=save=true;
	}
	int signature() const { return data[0]<=6 ? data[0] : 0; }
	void setSignature(int n) { if (n>=0 && n<=6) data[0]=n; }
	bool flag(Flag bit) const { return (data[1]&bit)!=0; }
	void setFlag(Flag bit,bool on) { data[1]=(data[1]&~bit)|(on?bit:0); }
	int rows() const { return flag(ThreeFour)?12:16; }
	int selected(unsigned preset) const
	{
		if (preset>=Presets) return -1;
		unsigned track=data[2+preset*2]*256u+data[3+preset*2];
		return track<Tracks ? int(track) : -1;
	}
	Visibility visibility(unsigned preset,unsigned track) const
	{
		if (preset>=Presets || track>=Tracks) return Hidden;
		unsigned mask=1u<<preset;
		if (data[28+track]&mask) return Ghost;
		return data[12+track]&mask ? Shown : Hidden;
	}
	void setVisibility(unsigned preset,unsigned track,Visibility state)
	{
		if (preset>=Presets || track>=Tracks) return;
		unsigned mask=1u<<preset;
		data[12+track]=(data[12+track]&~mask)|(state==Shown?mask:0);
		data[28+track]=(data[28+track]&~mask)|(state==Ghost?mask:0);
		data[2+preset*2]=data[3+preset*2]=0xff;
	}
	// SEL. TRACK makes the editing track visible, ghosts other visible
	// parts and leaves hidden parts alone. CLR clears just this preset.
	void select(unsigned preset,int track)
	{
		if (preset>=Presets || track<0 || track>=Tracks) return;
		for (int i=0;i<Tracks;++i)
			if (i==track || visibility(preset,i)==Shown)
				setVisibility(preset,i,i==track ? Shown : Ghost);
		data[2+preset*2]=0;
		data[3+preset*2]=track;
	}
	void clear(unsigned preset)
	{
		for (int i=0;i<Tracks;++i) setVisibility(preset,i,Hidden);
	}

	// Instrument numbers are one-based. V4 flips bit 6 of the signed
	// transposition to hide the part, including for negative values.
	bool hidden(unsigned instrument) const
	{
		if (!instrument || instrument>Instruments) return false;
		unsigned value=data[43+instrument];
		return value>24 && value<232;
	}
	int transpose(unsigned instrument) const
	{
		if (!instrument || instrument>Instruments) return 0;
		int value=data[43+instrument] ^ (hidden(instrument)?64:0);
		if (value>=128) value-=256;
		return value>=-24 && value<=24 ? value : 0;
	}
	void setInstrument(unsigned instrument,int value,bool hide)
	{
		if (instrument && instrument<=Instruments && value>=-24 && value<=24)
			data[43+instrument]=static_cast<unsigned char>(value) ^ (hide?64:0);
	}
};
#endif
