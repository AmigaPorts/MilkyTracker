#ifndef TRACKER_TEMPO_READOUT_H
#define TRACKER_TEMPO_READOUT_H

#include <cstdio>
#include <cstdint>

// Keep the musical beat distinct from the tracker timer shown by editors.
struct TempoReadout {
	unsigned song,link;
	bool enabled;
	bool operator!=(const TempoReadout &other) const {
		return song!=other.song || link!=other.link || enabled!=other.enabled;
	}
	static unsigned hundredths(unsigned period) {
		return period ? unsigned((6000000000ULL+period/2)/period) : 0;
	}
	void format(char *text,unsigned size,bool compact=false) const {
		if (!enabled) { *text=0; return; }
		const unsigned s=hundredths(song),l=hundredths(link);
		if (compact) {
			if (link) std::snprintf(text,size,"S%u L%u",(s+50)/100,(l+50)/100);
			else std::snprintf(text,size,"S%u L---",(s+50)/100);
		} else if (link)
			std::snprintf(text,size,"Song %u.%02u  Link %u.%02u",s/100,s%100,l/100,l%100);
		else std::snprintf(text,size,"Song %u.%02u  Link waiting",s/100,s%100);
	}
};

#endif
