#ifndef TRACKER_SONG_GRID_H
#define TRACKER_SONG_GRID_H

#include <cstdint>

// Locate a musical beat in the order list, including repeated patterns
// and variable pattern lengths. The external clock supplies units/beat.
struct SongGrid
{
	struct Position { unsigned order=0,row=0,length=0; };
	unsigned rows,resolution;

	template<class Song>
	bool locate(const Song &song,unsigned start,unsigned span,unsigned units,Position &p) const
	{
		const uint64_t scale=uint64_t(rows)*resolution;
		const uint64_t divisor=uint64_t(units)*24;
		if (!scale || !divisor || (start*scale)%divisor || (span*scale)%divisor) return false;
		return locateRows(song,start*scale/divisor,span*scale/divisor,p);
	}

	// MIDI Song Position Pointer counts six-clock units. A pointer
	// can land a quarter, half or three quarters into a tracker row.
	template<class Song>
	bool locateMidi(const Song &song,unsigned pointer,Position &p,unsigned &quarter) const
	{
		if (!rows || pointer>0x3fff) return false;
		const uint64_t quarters=uint64_t(pointer)*rows;
		quarter=unsigned(quarters%4);
		return locateRows(song,quarters/4,0,p);
	}

private:
	template<class Song>
	bool locateRows(const Song &song,uint64_t offset,uint64_t length,Position &p) const
	{
		const auto &h=song.header;
		for (unsigned i=0;i<h.ordnum;++i) {
			const unsigned count=song.phead[h.ord[i]].rows;
			if (offset<count) {
				uint64_t available=count-offset;
				for (unsigned j=i+1;j<h.ordnum && available<length;++j)
					available+=song.phead[h.ord[j]].rows;
				if (available<length) return false;
				p.order=i;
				p.row=unsigned(offset);
				p.length=unsigned(length);
				return true;
			}
			offset-=count;
		}
		return false;
	}
};

#endif
