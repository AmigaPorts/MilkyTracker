// Shared by the MMD reader, writer and input maps. Conversion adapted from
// OpenMPT soundlib/Load_med.cpp. See docs/OpenMPT-LICENSE.txt.
#ifndef MILKYPLAY_MED_PATTERN_EFFECT_H
#define MILKYPLAY_MED_PATTERN_EFFECT_H

#include "XModule.h"
#include "MEDEffect.h"
#include <algorithm>

namespace MEDPatternEffect {
using Byte=mp_ubyte;
inline void decode(Byte *note, Byte *out, int cmd, int arg, const TXMHeader &h,
                   bool midi, bool sevenBit, int legacyTempo)
{
	if (MEDEffect::dual(cmd,arg)) {
		out[0]=MEDEffect::Base+cmd;
		out[1]=arg;
		if (!midi && cmd<=0x0d) MEDEffect::sample(out[0],out[1]);
		return;
	}
	int lo = std::min(arg,15);
	switch (cmd)
	{
	case 0: return;
	case 7: case 11: break;
	case 6: if (!arg) cmd -= 2; break;
	// 0900 is a no-op in PlayerSTD. Keep it editable between
		// entering the command and entering its speed.
		case 9: if (arg > 32) return; cmd = 0x1c; break;
	case 12:
		if (h.med.decimalVolume && arg >= 0x99) return;
		if (h.med.decimalVolume) arg = (arg>>4)*10 + (arg&15);
		else arg = sevenBit ? ((arg&127)+1)/2 : arg&127;
		arg = XModule::vol64to255(arg);
		break;
	case 14: cmd=XModule::MEDSynthJump; break;
	case 15:
		if (!arg) cmd = 13;
		else if (arg<=0xf0 && (h.medSPD() || h.medRowsPerBeat)) cmd=XModule::MEDTempo;
		else if (arg <= 0xf0)
		{
			cmd = 0x16;
			arg = legacyTempo;
		}
		else switch (arg)
		{
		case 0xf1: cmd=0x39; arg=3; break;
		case 0xf2: cmd=0x3d; arg=3; break;
		case 0xf3: cmd=0x39; arg=2; break;
		case 0xf8: case 0xf9: cmd=0x30; arg=0xf9-arg; break;
		// OctaMED Pro 4 Commands describes FFD as 3FF without
		// retrigger, and FFE as an explicit end of playback.
		case 0xfd: cmd=3; arg=255; break;
		case 0xfe: arg=0; break;
		case 0xff: *note=XModule::NOTE_CUT; return;
		default: return;
		}
		break;
	case 0x11: case 0x12: case 0x16: case 0x1a: case 0x1b: case 0x1e:
		cmd+=0x20; arg=lo; break;
	case 0x14: cmd=4; break;
	case 0x15: cmd=0x35; arg&=15; break;
	case 0x18: cmd=0x3c; arg=lo; break;
	case 0x19: cmd=9; break;
	case 0x1d: cmd=13; arg=(arg/10)*16+arg%10; break;
	case 0x1f:
		if (arg>>4) { cmd=0x3d; arg>>=4; }
		else cmd=0x39;
		break;
	case 0x20: if (arg || !*note) return; cmd=0x23; arg=2; break;
	case 0x2e: if (arg>16 && arg<240) return; cmd=8; arg=std::min(255,128+(arg<128?arg:arg-256)*8); break;
	default: return;
	}
	out[0]=cmd;
	out[1]=arg;
}

inline bool encode(Byte *dest, unsigned cmd, unsigned arg)
{
	if (MEDEffect::stored(cmd)) {
		if (!MEDEffect::dual(cmd-MEDEffect::Base,arg)) return false;
		dest[0]=cmd-MEDEffect::Base;
		dest[1]=arg;
		return true;
	}
	switch (cmd)
	{
	case 0: case 1: case 2: case 3: case 5: case 6: case 7: case 11: break;
	case 4: cmd=0x14; break;
	case 8: cmd=0x2e; arg=(arg+4)/8-16; break;
	case 9: cmd=0x19; break;
	case 10: cmd=13; break;
	case 12: arg=std::min(64u,(arg*64+127)/255); break;
	case 13: cmd=0x1d; arg=(arg>>4)*10+(arg&15); break;
	case 15:
		if (!arg) arg=0xfe;
		else if (arg<32) cmd=9;
		else if (arg>0xf0) return false;
		break;
	case XModule::MEDTempo:
	case 0x16: if (!arg || arg>0xf0) return false; cmd=15; break;
	case 0x1c: if (arg>32) return false; cmd=9; break;
	case XModule::MEDSynthJump: cmd=0x0e; break;
	case 0x20: cmd=0; break;
	case 0x23: if (arg!=2) return false; cmd=0x20; arg=0; break;
	case 0x30: cmd=15; arg=arg ? 0xf8 : 0xf9; break;
	case 0x31: case 0x32: case 0x35: case 0x36: case 0x3a: case 0x3b: case 0x3e:
		cmd-=0x20; break;
	case 0x39: cmd=0x1f; break;
	case 0x3c: cmd=0x18; break;
	case 0x3d: cmd=0x1f; arg<<=4; break;
	default: return false;
	}
	dest[0]=cmd;
	dest[1]=arg;
	return true;
}
}
#endif
