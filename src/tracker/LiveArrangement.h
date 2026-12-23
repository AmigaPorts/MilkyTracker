#ifndef TRACKER_LIVE_ARRANGEMENT_H
#define TRACKER_LIVE_ARRANGEMENT_H

#include <cstdint>
#include <cstring>

// Companion Remote Script for Live 12. Beat positions use 960 units per
// quarter note. They never alter the Link clock or request transport.
struct LiveArrangement
{
	unsigned start=0,first=0,length=0;
	bool connected=false;
	bool read(const uint8_t *data,unsigned size)
	{
		if (size!=16 || std::memcmp(data,"MTL1",4)) return false;
		auto word=[&](unsigned i) {
			return (unsigned(data[i])<<24)|(unsigned(data[i+1])<<16)|
			       (unsigned(data[i+2])<<8)|data[i+3];
		};
		start=word(4);
		first=word(8);
		length=word(12);
		connected=true;
		return true;
	}
	bool operator==(const LiveArrangement &other) const
	{
		return connected==other.connected && first==other.first &&
		       length==other.length && start==other.start;
	}
};

#endif
