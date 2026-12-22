#ifndef MILKYTRACKER_MED_PREFERENCES_H
#define MILKYTRACKER_MED_PREFERENCES_H

#include "MEDKeyEditor.h"

namespace TrackerActions {
struct MEDKeySettings : MEDAdvance {
	bool instrumentPad=false, map2=false, spaceDelete=false;
};

// The native MTC1 file interleaves general settings between the MISC
// flags and the EDIT/PLAY fields. PPUI already stores general settings
// in the tracker database and needs just these two parts.
namespace MEDPreferences {
enum { EditorSize=9 };
inline void encode(unsigned char &flags,unsigned char *editor,const ClassicOptions &o,
                   const MEDKeySettings &e,int spacing,const bool *effects)
{
	flags=o.addPaths | o.removePaths<<1 | o.noteB<<2 | o.ptKeys<<3 |
	      o.eightColumns<<4 | o.mouseCursor<<5 | o.depthTwo<<6;
	editor[0]=spacing;
	editor[1]=e.instrumentPad | e.map2<<1 | e.spaceDelete<<2 | e.audition<<3;
	editor[2]=e.vertical+1;
	editor[3]=e.track+1;
	editor[4]=e.field+1;
	for (int i=0;i<4;++i) editor[5+i]=effects[i];
}

inline bool decode(unsigned char flags,const unsigned char *editor,ClassicOptions &o,
                   MEDKeySettings &e,int &spacing,bool *effects)
{
	if (flags>127 || !editor[0] || editor[0]>16 || editor[1]>15 ||
	    editor[2]>2 || editor[3]>2 || editor[4]>2) return false;
	for (int i=0;i<4;++i) if (editor[5+i]>1) return false;
	o.addPaths=flags&1; o.removePaths=flags&2; o.noteB=flags&4; o.ptKeys=flags&8;
	o.eightColumns=flags&16; o.mouseCursor=flags&32; o.depthTwo=flags&64;
	spacing=editor[0];
	e.instrumentPad=editor[1]&1; e.map2=editor[1]&2; e.spaceDelete=editor[1]&4; e.audition=editor[1]&8;
	e.vertical=editor[2]-1; e.track=editor[3]-1; e.field=editor[4]-1;
	for (int i=0;i<4;++i) effects[i]=editor[5+i];
	return true;
}
}
}
#endif
