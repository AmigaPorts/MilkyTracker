#ifndef MILKYTRACKER_MED_MAPPED_CELL_H
#define MILKYTRACKER_MED_MAPPED_CELL_H

#include "MEDInputMap.h"
#include "MEDTrackMask.h"
#include "MEDPatternEffect.h"
#include <cstring>

// Resolve an input-map row once, in MED coordinates. Only the main effect
// column participates. Preserve any extra commands and the volume column.
namespace MEDMappedCell {
using Entry=MEDInputMap::Entry;

inline int base(const TXMHeader &h) { return h.med.noteOffset; }
inline int keyboardKey(const TXMHeader &h,int pitch)
{
	int key=pitch-base(h)-1;
	while (key<0) key+=12;
	return key;
}
inline int pitch(const TXMHeader &h,const Entry &e,int key,int original)
{
	if (e.keep[0]&127) return 0;
	if (!e.data[0]) return 0;
	if (e.data[0]==key+1 && original>0 && original<=120) return original;
	int note=e.data[0]+base(h);
	while (note>120) note-=12;
	return note;
}

inline mp_ubyte *slotAt(TXMPattern &p,int channel,int row)
{
	if (!p.patternData || channel<0 || channel>=p.channum || row<0 || row>=p.rows) return nullptr;
	return p.patternData+(row*p.channum+channel)*(2+2*p.effnum);
}

// Erase and Hold both replace the first two bytes only. Instruments
// selected in the editor can exceed the six-bit map field.
inline bool clearNote(TXMPattern &p,int channel,int row,int instrument)
{
	auto *slot=slotAt(p,channel,row);
	if (!slot || instrument<0 || instrument>255) return false;
	slot[0]=0;
	slot[1]=instrument;
	return true;
}

// Shift-Delete clears the full v4 cell (hunk 6+$20ea). An imported
// pattern can carry more than one command, including a volume column.
inline bool clearCell(TXMPattern &p,int channel,int row)
{
	auto *slot=slotAt(p,channel,row);
	if (!slot) return false;
	std::memset(slot,0,2+2*p.effnum);
	return true;
}

// Hunk 6+$af8 uses the current instrument on the tracks that actually
// participated, even if the user's track selection has changed since.
inline bool holdChord(TXMPattern &p,int row,int instrument,int width,const MEDTrackMask &tracks)
{
	if (instrument<1 || instrument>255 || !p.patternData || row<0 || row>=p.rows) return false;
	const int count=std::min(width,std::min(int(p.channum),int(tracks.size())));
	bool written=false;
	for (int channel=0;channel<count;++channel) {
		if (!tracks[channel]) continue;
		clearNote(p,channel,row,instrument);
		written=true;
	}
	return written;
}

inline bool write(const TXMHeader &h,TXMPattern &p,int channel,int row,
                  const Entry &e,int note,int instrument)
{
	auto *slot=slotAt(p,channel,row);
	if (!slot) return false;
	mp_ubyte next=note, effect[2]={};
	if (e.keep[0]&127) {
		next=slot[0];
		if ((e.keep[0]&127)!=127) {
			int old=next && next<=120 ? keyboardKey(h,next)+1 : 0;
			next=e.merge(0,old)&127;
			if (next) {
				next+=base(h);
				while (next>120) next-=12;
			}
		}
	}
	bool replace=e.keep[2]!=255 || e.keep[3]!=255;
	if (replace) {
		if (!p.effnum) return false;
		auto *fx=slot+(p.effnum==1 ? 2 : 4);
		mp_ubyte raw[2]={};
		if ((e.keep[2] || e.keep[3]) && (fx[0] || fx[1])) {
			if (!MEDPatternEffect::encode(raw,fx[0],fx[1])) return false;
			if (raw[0]==12 && h.med.decimalVolume) raw[1]=(raw[1]/10)*16+raw[1]%10;
		}
		int cmd=e.merge(2,raw[0]),arg=e.merge(3,raw[1]);
		bool midi=false;
		for (const auto &route:h.med.midi) if (route.channel) { midi=true; break; }
		MEDPatternEffect::decode(&next,effect,cmd,arg,h,midi,false,arg);
		fx[0]=effect[0];
		fx[1]=effect[1];
	}
	slot[0]=next;
	if (e.keep[1]!=63) slot[1]=e.merge(1,slot[1])&63;
	else if (note && instrument>0 && instrument<=255) slot[1]=instrument;
	return true;
}
}
#endif
