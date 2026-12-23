#ifndef TRACKER_AUDITION_CHANNELS_H
#define TRACKER_AUDITION_CHANNELS_H

#include <bitset>

namespace AuditionChannels
{
	// PlayerSTD addresses voices with an unsigned byte.
	using Held = std::bitset<256>;

	// The driver may only render a bank of physical channels starting at
	// zero. Preserve the cursor's hardware pan when that voice is free.
	inline int next(int base,int count,int hardware,int track,int &cursor,const Held &held)
	{
		if (base<0 || count<=0 || count>int(held.size())-base) return -1;
		if (hardware>0) {
			// A wide split bank may exceed the current player allocation.
			count=hardware<base+count ? hardware : base+count;
			base=0;
		}
		const int end=base+count;
		if (cursor<base || cursor>=end) cursor=base;
		if (hardware>0 && track>=0 && !held[track%count]) cursor=track%count;

		// Prefer a free voice even after wraparound. If all are held,
		// replace one in rotation and advance past it.
		const int first=cursor;
		while (held[cursor]) {
			if (++cursor==end) cursor=base;
			if (cursor==first) break;
		}
		const int voice=cursor;
		if (++cursor==end) cursor=base;
		return voice;
	}

	// Record into the current block only. With no armed tracks, input
	// stays at the cursor. Otherwise start on the cursor if armed, then
	// rotate through free armed tracks before replacing a held voice.
	inline int nextRecording(int cursor,int tracks,const bool *armed,bool &first,const Held &held)
	{
		if (tracks<=0 || tracks>int(held.size()) || cursor<0) return -1;
		int channel=cursor<tracks ? cursor : 0;
		if (!first && ++channel==tracks) channel=0;
		first=false;
		int fallback=-1;
		for (int i=0;i<tracks;++i) {
			if (armed[channel]) {
				if (!held[channel]) return channel;
				if (fallback<0) fallback=channel;
			}
			if (++channel==tracks) channel=0;
		}
		return fallback>=0 ? fallback : cursor<tracks ? cursor : -1;
	}

	// Index by input key, since several mapped keys can play the same pitch.
	class MidiKeys
	{
	public:
		struct Voice { unsigned char channel,instrument; short row,order; };
	private:
		Voice keys[128]={};
		Held held;
	public:
		const Held &occupied() const { return held; }
		void clear()
		{
			for (auto &key:keys) key.instrument=0;
			held.reset();
		}
		Voice release(unsigned key)
		{
			if (key>=128) return {};
			Voice old=keys[key];
			if (old.instrument) {
				held[old.channel]=false;
				keys[key].instrument=0;
			}
			return old;
		}
		// A keyboard preview can also take over a physical voice.
		void displace(unsigned char channel)
		{
			if (!held[channel]) return;
			for (auto &other:keys)
				if (other.instrument && other.channel==channel) {
					other.instrument=0;
					held[channel]=false;
					break;
				}
		}
		void assign(unsigned key,unsigned char channel,unsigned char instrument,int row=-1,int order=-1)
		{
			if (key>=128 || !instrument) return;
			release(key);
			displace(channel);
			keys[key]={channel,instrument,static_cast<short>(row),static_cast<short>(order)};
			held[channel]=true;
		}
	};
}

#endif
