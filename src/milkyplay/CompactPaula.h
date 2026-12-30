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

	void trigger(const CompactMOD &song, unsigned pitch)
	{
		period=pitch<124 ? 124 : pitch;
		pos=fraction=0;
		step=(mixPeriod(song.channels)<<16)/period;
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
#endif
