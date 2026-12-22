#ifndef TRACKER_PPUI_MED_KEYS_H
#define TRACKER_PPUI_MED_KEYS_H

#include "Event.h"
#include "MEDShortcuts.h"

// Share the same physical key translation for MED and PTKEY shortcuts.
inline unsigned medRawKey(unsigned key,unsigned scan)
{
	switch (scan) {
	case SC_RSHIFT: return 0x61;
	case SC_RALT: return 0x65;
	case SC_RGUI: return 0x67;
	}
	unsigned raw;
	if (key>=VK_F1 && key<=VK_F10) raw=0x50+key-VK_F1;
	else if (key>=VK_NUMPAD0 && key<=VK_NUMPAD9) {
		static const unsigned pad[]={0x0f,0x1d,0x1e,0x1f,0x2d,0x2e,0x2f,0x3d,0x3e,0x3f};
		raw=pad[key-VK_NUMPAD0];
	} else switch (key) {
		case VK_SPACE: raw=0x40; break;
		case VK_ESCAPE: raw=0x45; break;
		case VK_OEM_3: raw=0; break;
		case VK_BACK: raw=0x41; break;
		case VK_DELETE: raw=0x46; break;
		case VK_UP: raw=0x4c; break;
		case VK_DOWN: raw=0x4d; break;
		case VK_LEFT: raw=0x4f; break;
		case VK_RIGHT: raw=0x4e; break;
		case VK_DECIMAL: raw=0x3c; break;
		case VK_TAB: return 0x42;
		default: return 0x7f;
	}
	return raw;
}

// The backend supplies physical keys and generic modifiers. Preserve
// right-hand taps for transport, but leave chords to the shared handler.
class PPUIProTrackerKeys {
	TrackerActions::MEDKeys::PTKeyboard keyboard;
	unsigned held=0;
public:
	void reset() { keyboard.reset(); held=0; }

	bool handle(unsigned key,unsigned scan,unsigned mod,bool release,bool playing,TrackerActions::Action &action)
	{
		using namespace TrackerActions;
		const unsigned raw=medRawKey(key,scan);
		unsigned qualifier=(mod&KeyModifierSHIFT ? 1:0) | (mod&KeyModifierALT ? 16:0) | (mod&KeyModifierCTRL ? 8:0);
		if (raw==0x61) qualifier=(qualifier&~1u)|2;
		if (raw==0x65) qualifier=(qualifier&~16u)|32;
		if (raw==0x67) qualifier=(qualifier&~8u)|128;
		action=keyboard.lookup(raw|(release?128:0),qualifier,playing);
		if (release && raw==held) {
			held=0;
			return true;
		}
		if (action!=None && (raw==0x40 || (raw>=0x52 && raw<=0x54))) {
			// A repeated Space must not turn recording back on after Stop.
			if (held==raw) action=None;
			held=raw;
			return true;
		}
		return action!=None || raw==0x61 || raw==0x65 || raw==0x67;
	}
};
#endif
