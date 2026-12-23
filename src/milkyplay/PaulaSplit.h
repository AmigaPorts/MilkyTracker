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

	static unsigned voiceCount(const TXMHeader &song)
	{
		unsigned n=song.med.channels ? song.med.channels : song.channum;
		return n<4 ? 4 : n>MaxVoices ? unsigned(MaxVoices) : n;
	}
private:
	mp_sint32 sum[Capacity];
	unsigned remainder=0;
	unsigned lastTempo=0, lastSpeed=0;

	static void add(Voice &v, unsigned period, unsigned frames, mp_sint32 *dst)
	{
		if (!(v.flags & ChannelMixer::MP_SAMPLE_PLAY) || v.period<=0) return;
		const mp_sbyte *pcm=SamplePool::version(v.sample,0,(v.flags&4)!=0);
		if (!pcm || v.smplen<=0 || v.loopend<=0 || v.loopend>v.smplen || v.loopstart<0) return;
		// 16.16 source frames per DMA byte. Periods in MilkyPlay have
		// ten fractional bits. Only divide once per voice, outside the loop.
		const unsigned step=((period<<24)/unsigned(v.period<1024 ? 1024 : v.period))<<2;
		const int gain=volume(v);
		int pos=v.smppos, frac=v.smpposfrac&65535;
		bool reverse=(v.flags&ChannelMixer::MP_SAMPLE_BACKWARD)!=0;
		if (reverse && pos==v.smplen) --pos;
		if (pos<0 && !reverse) return;
		for (unsigned j=0;j<frames;++j) {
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
			dst[j]+=pcm[pos]*gain;
			frac+=reverse ? -int(step) : int(step);
			pos+=frac>>16;
			frac&=65535;
		}
		v.smppos=pos;
		v.smpposfrac=frac;
		if (reverse) v.flags|=ChannelMixer::MP_SAMPLE_BACKWARD;
		else v.flags&=~ChannelMixer::MP_SAMPLE_BACKWARD;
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

	ProxyProcessor::BlockTiming configure(const TXMHeader *song, unsigned tempo, mp_uint32 &count)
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
				remainder=0;
				return {1,true};
			}
		}
		// XM and other songs with independent BPM keep the 250 Hz clock.
		// Carry partial packets across reloads to avoid tempo drift.
		remainder+=frames*period*250;
		unsigned ticks=remainder/3546895;
		remainder-=ticks*3546895;
		return {ticks,false};
	}

	void render(unsigned output, Voice *voices, unsigned count, mp_sbyte *dst)
	{
		memset(sum,0,frames*sizeof(*sum));
		unsigned sources=0;
		for (unsigned c=output;c<count;c+=4) {
			add(voices[c],period,frames,sum);
			++sources;
		}
		// Static headroom per output. Muting a track should never change
		// the level of its partner or wrap a full-scale signed byte.
		unsigned shift=6;
		while ((1u<<(shift-6))<sources) ++shift;
		for (unsigned i=0;i<frames;++i) dst[i]=mp_sbyte(sum[i]>>shift);
	}
};
#endif
