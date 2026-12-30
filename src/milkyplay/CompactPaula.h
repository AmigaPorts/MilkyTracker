#ifndef MILKY_COMPACT_PAULA_H
#define MILKY_COMPACT_PAULA_H

#include "CompactMOD.h"

// The first N-4 Paula outputs each carry two voices (i and i+4).
// Keep phase across writes and reserve half the headroom for each voice.
struct CompactVoice {
	const CompactMOD::Sample *sample=nullptr;
	unsigned instrument=0, volume=0, period=0;
	unsigned pos=0, fraction=0, step=0;
	int cachedVolume=-1;
	signed char levels[256];

	// Trade bandwidth on paired outputs for enough 68000 cycles to run the
	// editor. Direct DMA on the remaining outputs retains the original rate.
	static unsigned mixPeriod(int tracks)
	{
		return tracks<=5 ? 227 : tracks==6 ? 454 : 681;
	}

	static unsigned clampPeriod(unsigned pitch) { return pitch<124 ? 124 : pitch; }

	void tune(const CompactMOD &song,unsigned pitch)
	{
		period=clampPeriod(pitch);
		step=(mixPeriod(song.channels)<<16)/period;
	}

	void trigger(const CompactMOD &song, unsigned pitch)
	{
		tune(song,pitch);
		pos=fraction=0;
		sample=instrument && song.sample(instrument).words ? &song.sample(instrument) : nullptr;
	}

	void add(signed char *dst, unsigned count, bool mute)
	{
		if (!sample) return;
		const unsigned end=2*(sample->repeat>1 ? sample->loop+sample->repeat : sample->words);
		const unsigned span=sample->repeat>1 ? 2*sample->repeat : 0;
		if (cachedVolume!=int(volume)) {
			cachedVolume=volume;
			int gain=-128*cachedVolume;
			for (int i=-128;i<128;i++,gain+=cachedVolume)
				levels[static_cast<unsigned char>(i)]=gain>>7;
		}
#if defined(__mc68000__) && defined(__GNUC__)
		// Avoid 32-bit divides on each wrap of short synth-like waves.
		// The sample index must fit the 68000 signed word address mode.
		if (!mute && span && end<=32768 && count && pos<end) {
			unsigned phase=(fraction<<16)|pos, index=0, delta=(step<<16)|(step>>16);
			--count;
			asm volatile(
				"1: move.b (%[src],%[phase].w),%[index]\n\t"
				"move.b (%[table],%[index].w),%[index]\n\t"
				"add.b %[index],(%[dst])+\n\t"
				"add.l %[delta],%[phase]\n\t"
				"addx.w %[zero],%[phase]\n\t"
				"2: cmp.w %[end],%[phase]\n\t"
				"bcs.s 3f\n\t"
				"sub.w %[span],%[phase]\n\t"
				"bra.s 2b\n\t"
				"3: dbra %[n],1b"
				: [phase] "+&d"(phase), [index] "+&d"(index), [dst] "+&a"(dst), [n] "+&d"(count)
				: [delta] "d"(delta), [zero] "d"(0), [src] "a"(sample->data), [table] "a"(levels),
				  [end] "d"(end), [span] "d"(span)
				: "cc","memory");
			fraction=phase>>16;
			pos=phase&65535;
			return;
		}
#endif
		while (count) {
			if (pos>=end) {
				if (!span) { sample=nullptr; break; }
				while (pos>=end) pos-=span;
			}
			// Limit each run to one uninterrupted region of source PCM.
			// DMA blocks have at most 312 frames and step is below six.
			unsigned n=count;
			if (end-pos<=((fraction+step*(n-1))>>16))
				n=(((end-pos)<<16)-fraction-1)/step+1;
			if (!mute) mix(dst,sample->data+pos,n);
			dst+=n;
			count-=n;
			fraction+=step*n;
			pos+=fraction>>16;
			fraction&=65535;
		}
	}

private:
	void mix(signed char *dst,const unsigned char *src,unsigned n) const
	{
#if defined(__mc68000__) && defined(__GNUC__)
		// Put the fraction in the high word. ADDX carries its overflow
		// into the source index without an inner-loop multiply or swap.
		unsigned phase=fraction<<16, index=0, delta=(step<<16)|(step>>16);
		--n;
		asm volatile(
			"1: move.b (%[src],%[phase].w),%[index]\n\t"
			"move.b (%[table],%[index].w),%[index]\n\t"
			"add.b %[index],(%[dst])+\n\t"
			"add.l %[delta],%[phase]\n\t"
			"addx.w %[zero],%[phase]\n\t"
			"dbra %[n],1b"
			: [phase] "+&d"(phase), [index] "+&d"(index), [dst] "+&a"(dst), [n] "+&d"(n)
			: [delta] "d"(delta), [zero] "d"(0), [src] "a"(src), [table] "a"(levels)
			: "cc","memory");
#else
		unsigned phase=fraction;
		for (unsigned i=0;i<n;i++,phase+=step)
			dst[i]+=levels[src[phase>>16]];
#endif
	}
};

// Divide one already scheduled row into ticks without accumulating rounding
// error. Direct playback uses microseconds, split DMA uses PAL audio cycles.
// When nothing slides the driver can sleep until the next row.
class CompactTicks {
	int left=0, count=0, length=0, extra=0, error=0;
public:
	bool pending() const { return left>0; }
	int start(int duration,int speed,bool sliding)
	{
		if (!sliding || speed<=1) { left=0; return duration; }
		left=count=speed;
		length=duration/count;
		extra=duration-length*count;
		error=count/2;
		return next();
	}
	int next()
	{
		--left;
		error+=extra;
		if (error<count) return length;
		error-=count;
		return length+1;
	}
};

// ProTracker periods get smaller as pitch rises. Like LoaderMOD and
// PlayerSTD, ignore 100/200, remember the 3xx rate and skip tick zero.
struct CompactSlide {
	int period=0, target=0, rate=0, delta=0, limit=0;

	// Return an attack period only when a new sample should be triggered.
	unsigned row(unsigned pitch,unsigned command,unsigned param)
	{
		delta=0;
		if (command==3) {
			if (pitch) target=int(pitch)==period ? 0 : pitch;
			if (param) rate=param;
			if (period && target && target!=period) {
				limit=target;
				delta=period<target ? rate : -rate;
			}
			return 0;
		}
		if (pitch) period=pitch;
		if (period && param) {
			if (command==1 && period>113) { delta=-int(param); limit=113; }
			if (command==2 && period<856) { delta=param; limit=856; }
		}
		return pitch;
	}

	unsigned tick()
	{
		if (!delta) return 0;
		period+=delta;
		if (delta>0 ? period>=limit : period<=limit) {
			period=limit;
			if (period==target) target=0;
			delta=0;
		}
		return period;
	}
};

// A channel remembers the instrument and unscaled Cxx level even on
// rows without a trigger. The display follows the live note, never the
// renderer writing a future buffer.
struct CompactNote {
	CompactSlide slide;
	unsigned instrument=0, level=0, volume=0, remaining=0;
	const CompactMOD::Sample *sample=nullptr;

	template<class Song>
	unsigned read(const Song &e,int ch,CompactMOD::Cell cell)
	{
		if (cell.instrument()) {
			instrument=cell.instrument();
			level=e.song.sample(instrument).volume;
		}
		if (cell.effect()==12) level=cell.param()>64 ? 64 : cell.param();
		volume=e.outputVolume(ch,level);
		const unsigned pitch=slide.row(e.playPeriod(cell.period()),cell.effect(),cell.param());
		if (pitch) {
			sample=instrument && e.song.sample(instrument).words ? &e.song.sample(instrument) : nullptr;
			remaining=sample && sample->repeat<=1 ? 2*sample->words*CompactVoice::clampPeriod(pitch) : 0;
		}
		return pitch;
	}

	// Scopes follow audible row time, even if a one-shot has already
	// ended in a queued buffer or is followed by empty rows.
	void elapse(unsigned cycles)
	{
		if (!remaining) return;
		if (remaining>cycles) remaining-=cycles;
		else { remaining=0; sample=nullptr; }
	}

	unsigned tick()
	{
		const unsigned old=slide.period;
		const unsigned pitch=slide.tick();
		if (pitch && remaining) {
			// The outstanding one-shot length is in PAL cycles at the old rate.
			const unsigned period=CompactVoice::clampPeriod(old);
			remaining=((remaining+period-1)/period)*CompactVoice::clampPeriod(pitch);
		}
		return pitch;
	}
};

// Queued DMA may reach the next row before the editor does. Render up
// to each boundary and apply that row's cells at the first sample after
// it. Count PAL audio clock cycles so fractional samples carry across
// both rows and DMA buffers.
class CompactSplit {
	CompactSequence cursor;
	CompactTicks ticks;
	CompactNote notes[8];
	int cycles=0;
	bool first=true;

	template<class Song>
	void nextRow(const Song &e,CompactVoice *voices)
	{
		if (!first) cursor.advance(e.song);
		first=false;
		bool sliding=false;
		for (int ch=0;ch<e.song.channels;++ch) {
			const auto cell=e.song.cell(cursor.order,cursor.row,ch);
			cursor.effect(cell.effect(),cell.param());
			if (ch>=e.song.channels-4 && ch<4) continue;
			auto &v=voices[ch];
			const unsigned pitch=notes[ch].read(e,ch,cell);
			sliding|=notes[ch].slide.delta!=0;
			v.instrument=notes[ch].instrument;
			v.volume=notes[ch].volume;
			if (pitch) v.trigger(e.song,pitch);
		}
		cycles+=ticks.start(cursor.rowCycles(),cursor.speed,sliding);
	}

	void nextTick(const CompactMOD &song,CompactVoice *voices)
	{
		for (int ch=0;ch<song.channels;++ch) {
			if (const unsigned pitch=notes[ch].slide.tick()) voices[ch].tune(song,pitch);
		}
		cycles+=ticks.next();
	}

public:
	void start(const CompactSequence &position)
	{
		cursor=position;
		ticks=CompactTicks();
		first=true;
		cycles=0;
		for (auto &note:notes) note=CompactNote();
	}

	void tempo(int bpm,int speed) { cursor.bpm=bpm; cursor.speed=speed; }
	unsigned level(int ch) const { return notes[ch].level; }

	template<class Song>
	void render(const Song &e,CompactVoice *voices,signed char **outputs,unsigned frames)
	{
		const int period=CompactVoice::mixPeriod(e.song.channels);
		for (int p=0;p<e.song.channels-4;++p) std::memset(outputs[p],0,frames);
		for (unsigned offset=0;offset<frames && cursor.playing;) {
			if (cycles<=0) {
				if (ticks.pending()) nextTick(e.song,voices);
				else nextRow(e,voices);
				if (!cursor.playing) break;
			}
			unsigned count=frames-offset;
			if (int(count)*period>cycles) count=(cycles+period-1)/period;
			for (int ch=0;ch<e.song.channels-4;++ch) {
				auto *dst=outputs[ch]+offset;
				voices[ch].add(dst,count,e.muted&(1u<<ch));
				voices[ch+4].add(dst,count,e.muted&(1u<<(ch+4)));
			}
			offset+=count;
			cycles-=period*int(count);
		}
	}
};
#endif
