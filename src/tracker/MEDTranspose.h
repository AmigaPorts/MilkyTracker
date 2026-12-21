// MED's note and instrument transforms operate on entire cells. A track
// selection can restrict columns without limiting the affected rows.
#ifndef MILKYTRACKER_MED_TRANSPOSE_H
#define MILKYTRACKER_MED_TRANSPOSE_H

#include "XModule.h"
#include "MEDTrackMask.h"

struct MEDTranspose
{
	enum Operation { Shift, ReplacePitch, ExchangePitch, ReplaceID, ExchangeID, DeleteID };
	Operation operation=Shift;
	const MEDTrackMask *selected=nullptr;
	int amount=0, from=0, to=0, instrument=0;
	int firstTrack=0, lastTrack=65535, firstRow=0, lastRow=65535;

	bool apply(TXMPattern &p) const
	{
		if (!p.patternData || firstRow<0 || firstTrack<0) return false;
		const unsigned stride=2+2*p.effnum;
		bool changed=false;
		for (int row=firstRow;row<p.rows && row<=lastRow;++row)
		for (int track=firstTrack;track<p.channum && track<=lastTrack;++track) {
			if (selected && (unsigned(track)>=selected->size() || !(*selected)[track])) continue;
			mp_ubyte *slot=p.patternData+(row*p.channum+track)*stride;
			int note=slot[0],id=slot[1];
			if (operation==DeleteID) {
				if (id!=from) continue;
				note=id=0;
			} else {
				if (!note || note>XModule::NOTE_LAST) continue;
				if (operation==ReplaceID || operation==ExchangeID) {
					if (id==from) id=to;
					else if (operation==ExchangeID && id==to) id=from;
				} else {
					if (instrument && id!=instrument) continue;
					if (operation==Shift) {
						note+=amount;
						if (note<1) note+=12;
						if (note>XModule::NOTE_LAST) note-=12;
					} else if (note==from) note=to;
					else if (operation==ExchangePitch && note==to) note=from;
				}
			}
			if (slot[0]==note && slot[1]==id) continue;
			slot[0]=note;
			slot[1]=id;
			changed=true;
		}
		return changed;
	}

	bool applySong(XModule &module) const
	{
		bool changed=false;
		// Traverse the pattern table once, including unsequenced blocks.
		for (unsigned i=0;i<module.header.patnum;++i) changed|=apply(module.phead[i]);
		return changed;
	}
};

#endif
