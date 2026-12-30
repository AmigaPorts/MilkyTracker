// MED's note and instrument transforms operate on entire cells. A track
// selection can restrict columns without limiting the affected rows.
#ifndef MILKYTRACKER_MED_TRANSPOSE_H
#define MILKYTRACKER_MED_TRANSPOSE_H

#include "XModule.h"
#include "MEDTransposeOps.h"

struct MEDTranspose : MEDTransposeOps
{
	bool apply(TXMPattern &p) const
	{
		if (!p.patternData) return false;
		const unsigned stride=2+2*p.effnum;
		return visit(p.channum,p.rows,[&](int track,int row) {
			mp_ubyte *slot=p.patternData+(row*p.channum+track)*stride;
			int note=slot[0],id=slot[1];
			if (!transform(note,id,XModule::NOTE_LAST)) return false;
			slot[0]=note;
			slot[1]=id;
			return true;
		});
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
