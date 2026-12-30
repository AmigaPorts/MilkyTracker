#ifndef TRACKER_PPUI_MED_KEYS_H
#define TRACKER_PPUI_MED_KEYS_H

#include "PPUIKeyEvent.h"
#include "MEDShortcuts.h"

// Share the same physical key translation for MED and PTKEY shortcuts.
inline unsigned medRawKey(unsigned key,unsigned scan)
{
	switch (scan) {
	case SC_KP_LEFTPAREN: return 0x5a;
	case SC_KP_RIGHTPAREN: return 0x5b;
	case SC_KP_DIVIDE: return 0x5c;
	case SC_KP_MULTIPLY: return 0x5d;
	case SC_KP_MINUS: return 0x4a;
	case SC_KP_PLUS: return 0x5e;
	case SC_KP_ENTER: return 0x43;
	case SC_KP_DECIMAL: return 0x3c;
	case SC_A: return 0x20;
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
		case VK_RETURN: raw=0x44; break;
		case VK_SPACE: raw=0x40; break;
		case VK_ESCAPE: raw=0x45; break;
		case VK_OEM_3: raw=0; break;
		case VK_BACK: raw=0x41; break;
		case VK_DELETE: raw=0x46; break;
		case VK_UP: raw=0x4c; break;
		case VK_DOWN: raw=0x4d; break;
		case VK_LEFT: raw=0x4f; break;
		case VK_RIGHT: raw=0x4e; break;
		case VK_DIVIDE: raw=0x5c; break;
		case VK_MULTIPLY: raw=0x5d; break;
		case VK_SUBTRACT: raw=0x4a; break;
		case VK_ADD: raw=0x5e; break;
		case VK_SEPARATOR: raw=0x43; break;
		case VK_DECIMAL: raw=0x3c; break;
		case VK_TAB: return 0x42;
		default: return 0x7f;
	}
	return raw;
}

// Prefer physical rows, as on the Amiga. Some desktop drivers only
// supply a virtual key, so fall back to the corresponding raw code.
inline unsigned medTypingKey(unsigned key,unsigned scan)
{
	if (key==VK_SPACE) return 0x40;
	if (scan>=SC_1 && scan<=SC_TICK) return 1+scan-SC_1;
	if (scan>=SC_Q && scan<=SC_PLUS) return 0x10+scan-SC_Q;
	if (scan>=SC_A && scan<=SC_AE) return 0x20+scan-SC_A;
	if (scan>=SC_Y && scan<=SC_MINUS) return 0x31+scan-SC_Y;
	if (key>='A' && key<='Z') return TrackerActions::MEDKeys::letters[key-'A'];
	if (key>='0' && key<='9') return key=='0' ? 10 : key-'0';
	return 0x7f;
}

inline unsigned medSynthKey(unsigned key,unsigned scan)
{
	const unsigned raw=medRawKey(key,scan);
	return raw==0x7f ? medTypingKey(key,scan) : raw;
}

inline unsigned medQualifier(const PPEvent &event,unsigned mod,bool space=false)
{
	return (mod&KeyModifierSHIFT ? 1:0) | (mod&KeyModifierALT ? 16:0) |
	       (mod&KeyModifierCTRL ? (space ? 64:8):0) | (ppCapsLock(event) ? 4:0);
}

// PPUI supplies Control on Linux and Command on macOS. Translate
// letter commands and Space, leaving Ctrl-A, F-keys and the keypad on their own maps.
inline TrackerActions::Action medCommandKey(unsigned raw,unsigned mod,bool classic=true)
{
	using namespace TrackerActions;
	if (!(mod&KeyModifierCTRL) || (mod&KeyModifierALT)) return None;
	// PPUI has one modifier for Control and Amiga. Keep Ctrl-Space
	// for Play Block and use Ctrl-Shift-Space for the MIDI reset.
	if (raw==0x40) return MEDKeys::lookup(raw,mod&KeyModifierSHIFT ? 9 : 64,classic);
	if (raw<0x10 || raw>0x3a) return None;
	// Keep the desktop Open shortcut. Shift-O remains the volume slide.
	if (raw==0x18 && !(mod&KeyModifierSHIFT)) return None;
	return MEDKeys::lookup(raw,64 | (mod&KeyModifierSHIFT ? 1:0),classic);
}

inline TrackerActions::Action medAlphaKey(unsigned key,unsigned scan)
{
	return TrackerActions::MEDKeys::alphaKey(medTypingKey(key,scan));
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
