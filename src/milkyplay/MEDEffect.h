#ifndef MILKYPLAY_MED_EFFECT_H
#define MILKYPLAY_MED_EFFECT_H

// A MED effect can control both halves of a sample + MIDI instrument.
// Preserve its original byte in the pattern and translate only at playback
// or XM export. In particular 04xx loses bits when converted to vibrato.
namespace MEDEffect {
enum { Base=0xa0, Dump=Base+0x10, Preset=Base+0x1c };
inline bool dual(unsigned command,unsigned value)
{
	return (!command && value) || (command>=1 && command<=5) || command==0x0a || command==0x0d ||
	       (command==0x0f && (value==0xfa || value==0xfb)) ||
	       command==0x10 || command==0x13 || command==0x17 || command==0x1c;
}
inline bool stored(unsigned effect) { return effect>=Base && effect<=Preset; }

inline void sample(unsigned char &effect,unsigned char &value)
{
	if (!stored(effect)) return;
	effect-=Base;
	switch (effect) {
	case 0: effect=0x20; break;
	case 1: case 2: case 10:
		if (!value) effect=0;
		break;
	case 3: break;
	case 4: {
		unsigned depth=(value&15)*2;
		value=(value&240)|(depth>15 ? 15 : depth);
		break;
	}
	case 5: if (!value) effect=3; break;
	case 13: effect=value ? 10 : 0; break;
	default: effect=value=0; break;
	}
}
}
#endif
