// A writable view of a four- to eight-channel ProTracker module.
// Keep the original file in chip memory. The editor and Paula share that
// allocation and save never has to reconstruct sample or pattern data.
#ifndef MILKY_COMPACT_MOD_H
#define MILKY_COMPACT_MOD_H

#include <cstring>

class CompactMOD
{
public:
	using Byte = unsigned char;
	struct Sample {
		Byte *data;
		unsigned words, loop, repeat, volume;
	};
	struct Cell {
		Byte *data;
		unsigned instrument() const { return (data[0]&16) | (data[2]>>4); }
		unsigned period() const { return word(data)&4095; }
		unsigned effect() const { return data[2]&15; }
		unsigned param() const { return data[3]; }
		void note(unsigned period, unsigned instrument)
		{
			data[0]=(instrument&16) | (period>>8);
			data[1]=Byte(period);
			data[2]=Byte((instrument<<4) | effect());
		}
	};
	static const unsigned Header=1084;
	static unsigned word(const Byte *p) { return p[0]*256u+p[1]; }
	static unsigned period(int note);
	static int pitch(unsigned period);
	unsigned highest() const {
		unsigned n=0;
		for (unsigned i=0;i<128;++i) if (block(i)>n) n=block(i);
		return n;
	}
	unsigned orders() const { return bytes[950]; }
	unsigned block(unsigned order) const { return bytes[952+order]; }
	Cell patternCell(unsigned pattern,unsigned row,unsigned channel) const
	{
		return {bytes+Header+4*((64*pattern+row)*channels+channel)};
	}
	Cell cell(unsigned order, unsigned row, unsigned channel) const
	{
		return patternCell(block(order),row,channel);
	}
	const Sample &sample(unsigned instrument) const { return samples[instrument-1]; }
	void setVolume(unsigned instrument,unsigned level)
	{
		samples[instrument-1].volume=level;
		bytes[20+(instrument-1)*30+25]=level;
	}
	void setLoop(unsigned instrument,unsigned start,unsigned repeat)
	{
		auto &sample=samples[instrument-1];
		sample.loop=start;
		sample.repeat=repeat;
		auto *p=bytes+20+(instrument-1)*30+26;
		p[0]=start>>8;
		p[1]=start;
		p[2]=repeat>>8;
		p[3]=repeat;
	}
	const Byte *name(unsigned instrument) const { return bytes+20+(instrument-1)*30; }
	Byte *bytes=nullptr;
	unsigned size=0;
	int channels=4;

	bool attach(Byte *buffer, unsigned length)
	{
		if (!buffer || length<Header || !buffer[950] || buffer[950]>128) return false;
		const Byte *tag=buffer+1080;
		int tracks=4;
		if (tag[0]>='4' && tag[0]<='8' && !std::memcmp(tag+1,"CHN",3))
			tracks=tag[0]-'0';
		else if (std::memcmp(tag,"M.K.",4) && std::memcmp(tag,"M!K!",4) &&
		         std::memcmp(tag,"FLT4",4)) return false;
		unsigned highest=0;
		for (unsigned i=0;i<128;i++) {
			unsigned index=buffer[952+i];
			if (index>127) return false;
			if (index>highest) highest=index;
		}
		unsigned pos=Header+(highest+1)*256*tracks;
		if (pos>length) return false;
		for (unsigned i=0;i<31;i++) {
			const Byte *p=buffer+20+i*30;
			unsigned words=word(p+22), loop=word(p+26), repeat=word(p+28);
			if (words*2>length-pos || p[25]>64 || (repeat>1 && loop+repeat>words))
				return false;
			samples[i]={buffer+pos,words,loop,repeat,p[25]};
			pos+=words*2;
		}
		channels=tracks;
		bytes=buffer;
		size=length;
		return true;
	}
private:
	Sample samples[31];
};

// The editor and the split DMA renderer can be on opposite sides of a
// row boundary. Both follow the same order, break and tempo commands.
struct CompactSequence {
	int order=0, row=0, speed=6, bpm=125;
	int nextOrder=-1, nextRow=-1;
	bool playing=false, loop=false;

	void effect(unsigned command,unsigned value)
	{
		switch (command) {
		case 11: nextOrder=value; break;
		case 13: nextRow=(value>>4)*10+(value&15); break;
		case 15:
			if (!value) playing=false;
			else if (value<32) speed=value;
			else bpm=value;
			break;
		}
	}

	// PAL audio cycles at 2.5 seconds per tick at BPM 1, up to 31 ticks.
	int tickCycles(int ticks) const { return (3546895*5*ticks+bpm)/(2*bpm); }
	int rowCycles() const { return tickCycles(speed); }

	void advance(const CompactMOD &song)
	{
		if (nextOrder>=0 || nextRow>=0 || row==63) {
			if (!loop) {
				order=nextOrder>=0 && unsigned(nextOrder)<song.orders() ? nextOrder : order+1;
				if (unsigned(order)>=song.orders()) order=song.bytes[951]<song.orders() ? song.bytes[951] : 0;
			}
			row=nextRow>=0 && nextRow<64 ? nextRow : 0;
		} else ++row;
		nextOrder=nextRow=-1;
	}
};
#endif
