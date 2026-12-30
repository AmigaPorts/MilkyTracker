#ifndef MILKY_PATTERN_CELL_DISPLAY_H
#define MILKY_PATTERN_CELL_DISPLAY_H

#include "PatternTools.h"
#include "TrackerActions.h"
#include "MEDPatternEffect.h"
#include <cstdio>

namespace PatternCellDisplay {
// A SoundStudio cell may have several command pages. Always write to
// the last populated one that the grid shows. An empty XM cell starts
// in the effect column, leaving the volume column available.
inline int effectOffset(const mp_ubyte *slot,unsigned effects)
{
	for (unsigned j=effects;j>0;--j)
		if (slot[j*2] || slot[j*2+1]) return j*2;
	return effects>1 ? 4 : 2;
}

inline void displayEffect(const mp_ubyte *fx,bool classic,bool med,bool decimal,int &command,int &param)
{
	int e=fx[0], v=fx[1];
	mp_ubyte raw[2];
	// A break at row zero is the MED F00 command. Preserve that
	// spelling while the user is still typing its tempo operand.
	if (classic && med && e==13 && !v) { command=15; param=0; }
	else if (classic && med && MEDPatternEffect::encode(raw,e,v)) {
		command=raw[0];
		param=raw[1];
	} else if (e==XModule::MEDSynthJump) { command=classic?14:32; param=v; }
	else if (classic && e==MEDEffect::Dump) { command=0x10; param=v; }
	else if (classic && e==0x30 && v<=1) { command=15; param=0xf9-v; }
	else if (e==0x1c) { command=9; param=v; }
	else if (e==0x0c) { command=12; param=(v*64+127)/255; }
	else {
		PatternTools::convertEffectsToFT2(e,v);
		command=e;
		param=v;
	}
	if (decimal && command==12) param=(param/10)*16+param%10;
}

inline void cell(char *out, const mp_ubyte *slot, unsigned effects, bool classic, bool med, bool decimal)
{
	char note[4]="---";
	if (slot[0] && slot[0]<PatternTools::getNoteOffNote())
		PatternTools::getNoteName(note,med && slot[0]>24 ? slot[0]-24 : slot[0]);
	else if (slot[0]) strcpy(note,"OFF");
	int command=0, param=0;
	if (effects) displayEffect(slot+effectOffset(slot,effects),classic,med,decimal,command,param);
	const int number=slot[1];
	if (!classic) {
		// The standard editor uses hexadecimal instrument numbers and a
		// one-character effect column. The classic editor uses MED notation.
		static const char digits[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
		memcpy(out,slot[0]?note:"...",3);
		out[3]=' ';
		out[4]=number?digits[number>>4]:'.';
		out[5]=number?digits[number&15]:'.';
		out[6]=' ';
		out[7]=command || param ? digits[command>=0 && command<36 ? command : 0] : '.';
		out[8]=command || param ? digits[(param>>4)&15] : '.';
		out[9]=command || param ? digits[param&15] : '.';
		return;
	}
	// MED uses a five-bit digit and a leading 1 for instruments 32–63.
	// Use the last blank in the same field for larger tracker numbers.

	if (!slot[0] && number) note[1]='|';
	snprintf(out,10,"%.3s%c%c%02X%02X",note,number<32?' ':TrackerActions::instrumentDigit(number>>5),
	         TrackerActions::instrumentDigit(number),command&255,param&255);
}
}
#endif
