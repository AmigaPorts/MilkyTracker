#ifndef MILKYTRACKER_MED_PREFERENCES_H
#define MILKYTRACKER_MED_PREFERENCES_H

#include "MEDAdvance.h"

namespace TrackerActions {
struct MEDKeySettings : MEDAdvance {
	bool instrumentPad=false, map2=false, spaceDelete=false;
	// Standard grids keep their own advance policy until an EDIT command changes it.
	bool useEditAdvance=false;
	static MEDKeySettings standard()
	{
		MEDKeySettings keys;
		keys.map2=true;
		return keys;
	}
	bool alpha=false; // One pending key, never part of the saved settings.

	// Hunk 16+$127a and +$305e. MAP2 addresses two groups of 31
	// instruments. Slot 32 has no partner and zero is not a selection.
	bool padCommand(Action action,int current,int &target)
	{
		target=-1;
		switch (action) {
		case PadTracks: case PadInstrument:
			instrumentPad=action==PadInstrument;
			alpha=false;
			return true;
		case PadMap2: map2=!map2; alpha=false; return true;
		case PadAlpha: alpha=true; return true;
		case PadBank:
			if (current>=0 && current<63 && current!=31) target=current^32;
			return true;
		default: break;
		}
		int digit;
		if (alpha && action>=FieldDigit0 && action<=FieldDigit31) {
			alpha=false;
			digit=action-FieldDigit0;
		} else if (action>=PadInstrument0 && action<=PadInstrument15) {
			digit=action-PadInstrument0;
			if (!map2) { target=digit; return true; }
		} else return false;
		if (digit>0) target=(current&32)+digit-1;
		return true;
	}
};

// The native MTC1 file interleaves general settings between the MISC
// flags and the EDIT/PLAY fields. PPUI already stores general settings
// in the tracker database and needs just these two parts.
namespace MEDPreferences {
enum class Layout { Classic, Standard };
enum { EditorSize=9 };
inline void encode(unsigned char &flags,unsigned char *editor,const ClassicOptions &o,
                   const MEDKeySettings &e,int spacing,const bool *effects,Layout layout)
{
	flags=o.addPaths | o.removePaths<<1 | o.noteB<<2 | o.ptKeys<<3 |
	      o.eightColumns<<4 | o.mouseCursor<<5 | o.depthTwo<<6;
	if (layout==Layout::Standard && e.useEditAdvance) flags|=128;
	editor[0]=spacing;
	editor[1]=e.instrumentPad | e.map2<<1 | e.spaceDelete<<2 | e.audition<<3;
	editor[2]=e.vertical+1;
	editor[3]=e.track+1;
	editor[4]=e.field+1;
	for (int i=0;i<4;++i) editor[5+i]=effects[i];
}

inline bool decode(unsigned char flags,const unsigned char *editor,ClassicOptions &o,
                   MEDKeySettings &e,int &spacing,bool *effects,Layout layout)
{
	// Bit 7 is reserved in the original classic record. Standard layouts
	// opt into the EDIT advance policy separately from its direction.
	if ((layout==Layout::Classic && flags>127) || !editor[0] || editor[0]>16 || editor[1]>15 ||
	    editor[2]>2 || editor[3]>2 || editor[4]>2) return false;
	for (int i=0;i<4;++i) if (editor[5+i]>1) return false;
	e.useEditAdvance=flags&128;
	o.addPaths=flags&1; o.removePaths=flags&2; o.noteB=flags&4; o.ptKeys=flags&8;
	o.eightColumns=flags&16; o.mouseCursor=flags&32; o.depthTwo=flags&64;
	spacing=editor[0];
	e.alpha=false;
	e.instrumentPad=editor[1]&1; e.map2=editor[1]&2; e.spaceDelete=editor[1]&4; e.audition=editor[1]&8;
	e.vertical=editor[2]-1; e.track=editor[3]-1; e.field=editor[4]-1;
	for (int i=0;i<4;++i) effects[i]=editor[5+i];
	return true;
}
}
}
#endif
