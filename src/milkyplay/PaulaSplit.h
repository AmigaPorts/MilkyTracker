#ifndef MILKYPLAY_PAULA_SPLIT_H
#define MILKYPLAY_PAULA_SPLIT_H

#include "ProxyProcessor.h"
#include "XModule.h"

// OctaMED shares AUDi between tracks i and i+4. For wider tracker
// modules continue the same ordering in banks of four.
class PaulaSplit
{
	typedef ChannelMixer::TMixerChannel Voice;
public:
	enum { Capacity=800, MaxVoices=64 };
	enum class Rate { Normal, M68000 };
	explicit PaulaSplit(Rate rate=Rate::Normal) : rate(rate) {
#if defined(AMIGA_ARCH) && AMIGA_ARCH == 68000
		for (int gain=0;gain<=64;++gain)
			for (int i=0;i<256;++i) levels[gain][i]=mp_sbyte(i)*gain;
#endif
	}

	static unsigned voiceCount(const TXMHeader &song)
	{
		unsigned n=song.med.channels ? song.med.channels : song.channum;
		return n<4 ? 4 : n>MaxVoices ? unsigned(MaxVoices) : n;
	}
private:
	Rate rate;
#if defined(AMIGA_ARCH) && AMIGA_ARCH == 68000
	mp_sword levels[65][256];
#endif
	union {
		mp_sint32 sum[Capacity];
		mp_sword shortSum[Capacity];
	};
	unsigned remainder=0;
	unsigned lastTempo=0, lastSpeed=0;

	static unsigned sampleStep(unsigned period,unsigned pitch)
	{
#if defined(AMIGA_ARCH) && AMIGA_ARCH == 68000 && defined(__GNUC__)
		// DIVU.W returns the remainder in the upper word. The second
		// divide converts that remainder directly to a 16-bit fraction.
		if (!(pitch&255) && pitch<0x1000000 && period<=65535) {
			unsigned whole=period, fraction;
			asm("divu.w %[den],%[whole]\n\t"
			    "move.l %[whole],%[frac]\n\t"
			    "clr.w %[frac]\n\t"
			    "divu.w %[den],%[frac]"
			    : [whole] "+&d"(whole), [frac] "=&d"(fraction)
			    : [den] "d"(pitch>>8) : "cc");
			return ((whole<<16)|mp_uword(fraction))<<2;
		}
#endif
		return (period<256 ? (period<<24)/pitch :
			!(pitch&255) ? (period<<16)/(pitch>>8) :
			unsigned((mp_int64(period)<<24)/pitch))<<2;
	}

	template<class Accumulator>
	void add(Voice &v, unsigned period, unsigned frames, Accumulator *dst)
	{
		if (!(v.flags & ChannelMixer::MP_SAMPLE_PLAY) || v.period<=0) return;
		const mp_sbyte *pcm=SamplePool::version(v.sample,0,(v.flags&4)!=0);
		if (!pcm || v.smplen<=0 || v.loopend<=0 || v.loopend>v.smplen || v.loopstart<0) return;
		// 16.16 source frames per DMA byte. Periods in MilkyPlay have
		// ten fractional bits. Compute the step once per voice.
		const unsigned pitch=v.period<1024 ? 1024 : v.period;
		// Lower rates need more than eight integer bits. Most tracker
		// pitches are integral periods, so cancel common factors first.
		const unsigned step=sampleStep(period,pitch);
		const int gain=volume(v);
		int pos=v.smppos, frac=v.smpposfrac&65535;
		bool reverse=(v.flags&ChannelMixer::MP_SAMPLE_BACKWARD)!=0;
		if (reverse && pos==v.smplen) --pos;
		if (pos<0 && !reverse) return;
		unsigned j=0;
		while (j<frames) {
			if (reverse ? pos<v.loopstart : pos>=v.loopend) {
				if (v.flags&ChannelMixer::MP_SAMPLE_ONESHOT) {
					v.flags=(v.flags&~ChannelMixer::MP_SAMPLE_ONESHOT)|1;
					if (reverse) v.loopstart=v.loopendcopy;
					else v.loopend=v.loopendcopy;
				}
				const int span=v.loopend-v.loopstart;
				if (!(v.flags&3) || span<=0 || v.loopend>v.smplen || v.loopstart<0) {
					v.flags&=~ChannelMixer::MP_SAMPLE_PLAY;
					break;
				}
				int over=reverse ? v.loopstart-1-pos : pos-v.loopend;
				if (v.flags&2) {
					if (over<span || !((over/span)&1)) {
						reverse=!reverse;
						frac=65535-frac;
					}
				}
				if (over>=span) over%=span;
				pos=reverse ? v.loopend-1-over : v.loopstart+over;
			}
			if (unsigned(pos)>=unsigned(v.smplen)) break;
#if defined(AMIGA_ARCH) && AMIGA_ARCH == 68000 && defined(__GNUC__)
			// Ordinary forward loops can cross the end many times in one
			// block. Address relative to the end with a negative word index.
			// ADD.L advances the fraction in the high word, ADDX.W carries
			// into the index. DBPL counts frames until the index reaches 0.
			const int span=v.loopend-v.loopstart;
			if (sizeof(Accumulator)==2 && !reverse && (v.flags&(3|ChannelMixer::MP_SAMPLE_ONESHOT))==1 &&
			    v.loopend<=32768 && span>0 && step<(unsigned(span)<<16)) {
				unsigned phase=(unsigned(frac)<<16)|unsigned(mp_uword(pos-v.loopend));
				unsigned n=frames-j-1;
				Accumulator *out=dst+j;
				mp_sint32 sample;
				asm volatile(
					"1: moveq #0,%[s]\n\t"
					"move.b (%[end],%[phase].w),%[s]\n\t"
					"add.w %[s],%[s]\n\t"
					"move.w (%[gain],%[s].w),%[s]\n\t"
					"add.w %[s],(%[out])+\n\t"
					"add.l %[delta],%[phase]\n\t"
					"addx.w %[whole],%[phase]\n\t"
					"dbpl %[n],1b\n\t"
					"bmi.s 2f\n\t"
					// As in the generic loop, defer a wrap at the exact
					// packet boundary until the next sample is read.
					"tst.w %[n]\n\t"
					"beq.s 2f\n\t"
					"sub.w %[span],%[phase]\n\t"
					"dbra %[n],1b\n\t"
					"2:"
					: [phase] "+&d"(phase), [n] "+&d"(n), [out] "+&a"(out), [s] "=&d"(sample)
					: [end] "a"(pcm+v.loopend), [delta] "d"(step<<16), [whole] "d"(step>>16),
					  [span] "d"(span), [gain] "a"(levels[gain])
					: "cc","memory");
				frac=phase>>16;
				pos=mp_uword(phase+v.loopend);
				break;
			}
#endif
			// A forward run has no direction changes before its loop
			// boundary. Keep the 16.16 phase in a register for the run.
			if (!reverse && v.loopend<=32768 && step<0x80000000u) {
				unsigned phase=(unsigned(pos)<<16)|unsigned(frac);
				const unsigned end=unsigned(v.loopend)<<16;
				do {
					dst[j++]+=mp_sword(pcm[phase>>16])*mp_sword(gain);
					phase+=step;
				} while (phase<end && j<frames);
				pos=phase>>16;
				frac=phase&65535;
			} else {
				dst[j++]+=mp_sword(pcm[pos])*mp_sword(gain);
				frac+=reverse ? -int(step) : int(step);
				pos+=frac>>16;
				frac&=65535;
			}
		}
		v.smppos=pos;
		v.smpposfrac=frac;
		if (reverse) v.flags|=ChannelMixer::MP_SAMPLE_BACKWARD;
		else v.flags&=~ChannelMixer::MP_SAMPLE_BACKWARD;
	}

	// Keep the exact DMA duration and tracker clock. On the 68000 there
	// are fewer CPU cycles per voice, so mix fewer bytes per interrupt.
	// A Paula length is in words. The divisor must leave an even frame
	// count for both the regular packet and every supported MED speed.
	void limitRate(bool medTick,bool hq)
	{
		if (rate!=Rate::M68000) return;
		const unsigned divisor=medTick ? (hq ? 20 : 10) : (hq ? 11 : pairs==1 ? 2 : pairs==2 ? 4 : 6);
		frames/=divisor;
		period*=divisor;
	}
public:
	unsigned period=227, frames=312, pairs=0;

	static int volume(const Voice &v)
	{
		int level=v.finalvoll>v.finalvolr ? v.finalvoll : v.finalvolr;
		if (v.flags&ChannelMixer::MP_SAMPLE_MUTE || level<=0) return 0;
		int gain=((level>>21)+6)>>3;
		return gain>64 ? 64 : gain;
	}

	ProxyProcessor::BlockTiming configure(const TXMHeader *song, unsigned tempo, mp_uint32 &count,
	                                      unsigned repeatedClocks=0)
	{
		if (song) {
			const unsigned n=voiceCount(*song);
			if (count>n) count=n;
		}
		pairs=count>8 ? 4 : count>4 ? count-4 : 0;
		if (!pairs) { remainder=0; return {5,false}; }
		bool hq=song && song->med.highQuality;
		period=hq ? 124 : 227;
		frames=hq ? 572 : 312;
		if (song && song->med.channels>4 && song->medSPD() && tempo) {
			// Follow Fxx as well as the initial SPD. Resolve only on changes
			// so there is no table search in the steady-state interrupt.
			if (lastTempo!=tempo) {
				lastTempo=tempo;
				lastSpeed=MEDSettings::speedFor(tempo);
			}
			if (lastSpeed) {
				frames=MEDSettings::frames(lastSpeed,hq);
				limitRate(true,hq);
				remainder=0;
				// SPD maps a whole tracker tick to each actual reload.
				return {repeatedClocks ? 2u : 1u,true,rate==Rate::M68000};
			}
		}
		// XM and other songs with independent BPM keep the 250 Hz clock.
		// Carry partial packets across reloads to avoid tempo drift.
		limitRate(false,hq);
		remainder+=(frames*period+repeatedClocks)*250;
		unsigned ticks=remainder/3546895;
		remainder-=ticks*3546895;
		return {ticks,false,rate==Rate::M68000};
	}

	void render(unsigned output, Voice *voices, unsigned count, mp_sbyte *dst)
	{
#if defined(AMIGA_ARCH) && AMIGA_ARCH == 68000
		// At most four signed bytes scaled by 0..64 fit exactly in a
		// signed word. Keep the wide accumulator for larger modules.
		if (count<=16) {
			renderInto(output,voices,count,dst,shortSum);
			return;
		}
#endif
		renderInto(output,voices,count,dst,sum);
	}
private:
	template<class Accumulator>
	void renderInto(unsigned output, Voice *voices, unsigned count, mp_sbyte *dst, Accumulator *buffer)
	{
		memset(buffer,0,frames*sizeof(*buffer));
		unsigned sources=0;
		for (unsigned c=output;c<count;c+=4) {
			add(voices[c],period,frames,buffer);
			++sources;
		}
		// Static headroom per output. Muting a track should never change
		// the level of its partner or wrap a full-scale signed byte.
		unsigned shift=6;
		while ((1u<<(shift-6))<sources) ++shift;
		if (sizeof(Accumulator)==2 && shift==7) {
			for (unsigned i=0;i<frames;++i) dst[i]=mp_sbyte(buffer[i]>>7);
			return;
		}
		for (unsigned i=0;i<frames;++i) dst[i]=mp_sbyte(buffer[i]>>shift);
	}
};
#endif
