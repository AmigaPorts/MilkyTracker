#ifndef MILKYTRACKER_MED_SHORTCUTS_H
#define MILKYTRACKER_MED_SHORTCUTS_H

#include "TrackerActions.h"

namespace TrackerActions {
namespace MEDKeys {
// Physical Amiga keys, independent of the Workbench language. Fold both
// shift, alt and Amiga keys. Numeric keypad keys have their own raw codes.
enum Modifier { Shift=1, Control=2, Alt=4, Amiga=8 };
// Physical keypad order on the original Amiga keyboard (top to bottom).
inline Action keypad(unsigned code,bool instruments,bool map2)
{
	static const unsigned pad[]={0x5a,0x5b,0x5c,0x5d,0x3d,0x3e,0x3f,0x4a,
	                             0x2d,0x2e,0x2f,0x5e,0x1d,0x1e,0x1f,0x3c};
	if (!map2) {
		for (int i=0;i<16;++i)
			if (code==pad[i]) return Action((instruments?PadInstrument0:Mute0)+i);
		return None;
	}
	static const unsigned digits[]={0x0f,0x1d,0x1e,0x1f,0x2d,0x2e,0x2f,0x3d,0x3e,0x3f};
	for (int i=0;i<10;++i)
		if (code==digits[i]) return Action((instruments?PadInstrument0:Mute0)+i);
	if (code==0x3c) return instruments?PadBank:TracksOff;
	if (code==0x43) return instruments?PadAlpha:TracksOn;
	if (!instruments) {
		for (int i=0;i<4;++i) if (code==pad[i]) return Action(Mute0+10+i);
		return None;
	}
	switch (code) {
	case 0x5e: return NextInstrument;
	case 0x4a: return PrevInstrument;
	case 0x5a: return LevelDown;
	case 0x5b: return LevelUp;
	case 0x5c: return LastUsedInstrument;
	case 0x5d: return NearestInstrument;
	}
	return None;
}

static const unsigned letters[]={
	0x20,0x35,0x33,0x22,0x12,0x23,0x24,0x25,0x17,0x26,0x27,0x28,0x37,
	0x36,0x18,0x19,0x10,0x13,0x21,0x14,0x16,0x34,0x11,0x32,0x15,0x31
};
inline int digit(unsigned code)
{
	if (code>=1 && code<=10) return code%10;
	for (int i=0;i<22;++i) if (letters[i]==code) return 10+i;
	return -1;
}

// Hunk 6+$c14. Shift selects the second instrument bank. Alt on
// the second command digit supplies a leading 1 (10..1F).
inline Action fieldKey(unsigned code,unsigned qualifier)
{
	if (qualifier&(8|192)) return None;
	if (code==0x46 && !(qualifier&(3|48))) return FieldDigit0;
	const int n=digit(code);
	if (n<0) return None;
	if (qualifier&3) return Action(FieldDigit0+32+n);
	if ((qualifier&48) && n<16) return Action(FieldAlt0+n);
	return Action(FieldDigit0+n);
}

// Hunk 16+$d78 remaps unmodified Space to Delete only while stopped.
// Delete on a data digit writes zero without touching the note.
inline Action spaceKey(bool enabled,bool playing,int column)
{
	if (!enabled || playing) return Stop;
	return column ? FieldDigit0 : EraseNote;
}

// Hunk 7 contains the physical keys 1..9 and A..V. A non-selecting
// character consumes alpha entry too, so it cannot become a note.
inline Action alphaKey(unsigned code)
{
	if (code>0x3a || (code&15)>=13) return None;
	const int n=digit(code);
	return Action(FieldDigit0+(n>0 ? n : 0));
}

inline int noteOffset(unsigned code)
{
	static const unsigned keys[]={0x31,0x21,0x32,0x22,0x33,0x34,0x24,0x35,0x25,0x36,0x26,0x37,
	                              0x10,2,0x11,3,0x12,0x13,5,0x14,6,0x15,7,0x16};
	for (int i=0;i<24;++i) if (keys[i]==code) return i;
	return -1;
}

// OctaMED v4 hunk 16+$112e and +$2582. The status strip names the
// lower keyboard row first. MIDI splits nine octaves across five F-keys.
inline int selectOctave(Action action,int current,bool midi)
{
	if (action>=EditOctave1 && action<=EditOctave9) return 1+action-EditOctave1;
	if (action==CycleOctave) return current>=9 ? 1 : current+1;
	if (action<Octave12 || action>Octave56) return 0;
	if (!midi) return 1+action-Octave12;
	if (action==Octave12) return current==2 || current==3 ? current-1 : 3;
	if (action==Octave56) return current==7 || current==8 ? current+1 : 7;
	return 3+action-Octave12;
}

// One-based internal notes. MED patterns put displayed C-1 at note 37.
// Fold high notes just as the loader does, before checking for note-off.
inline int notePitch(int octave,int semitones,bool med)
{
	int pitch=octave*12+semitones+1;
	if (med) {
		pitch+=24;
		while (pitch>120) pitch-=12;
	}
	return pitch;
}

// Optional ProTracker overlay. A right-hand modifier used in a chord
// must not fire a second transport command on release.
class PTKeyboard {
	unsigned pending=0;
public:
	void reset() { pending=0; }

	Action lookup(unsigned code,unsigned qualifier,bool playing)
	{
		unsigned mod=qualifier&0xfb;
		if (code>=128) {
			bool tap=(code&127)==pending;
			pending=0;
			if (tap && code==0xe1) return RecordBlock;
			if (tap && code==0xe5) return ContinueSong;
			if (tap && code==0xe7) return PlayBlock;
			return None;
		}
		pending=0;
		if ((code==0x61 && !(mod&~2u)) || (code==0x65 && !(mod&~32u)) ||
		    (code==0x67 && !(mod&~128u))) pending=code;
		if (code==0x40 && !mod) return playing?Stop:ToggleEntry;
		if (code==0x42 && !(mod&~3u)) return mod?CursorLeft:CursorRight;
		if (code>=0x52 && code<=0x54) {
			if (mod==1 || mod==2) return Action(CutTrack+code-0x52);
			if (mod==16 || mod==32) return Action(CutBlock+code-0x52);
		}
		if (code==0x4e || code==0x4f) {
			if (mod==1) return code==0x4f?NextOrder:PrevOrder;
			if (mod==16) return code==0x4f?PrevBlock:NextBlock;
		}
		return None;
	}
};

inline Action lookup(unsigned code,unsigned qualifier,bool classic)
{
	const unsigned mod=((qualifier&3)?Shift:0) | ((qualifier&8)?Control:0) |
		((qualifier&48)?Alt:0) | ((qualifier&192)?Amiga:0);
	if (code>=0x80) return None;
	// Hunk 16+$bb2 and +$cb4 send the same 513..522 commands to
	// hunk 6+$206c. Raw key 10 is program zero.
	if (code>=1 && code<=10) {
		if (mod==(Control|Shift)) return Action(PickKey0+code%10);
		if (mod==Shift || (!mod && (qualifier&4))) return Action(WriteKey0+code%10);
	}
	if (classic) {
		if (!mod && code==0x4f) return FieldLeft;
		if (!mod && code==0x4e) return FieldRight;
		if (mod==Control && code==0x20) return ToggleAdvance;
	}
	if (mod==Alt && noteOffset(code)>=0)
		return Action(((qualifier&16)?LeftAltNote:RightAltNote)+noteOffset(code));
	// Hunk 6+$aea accepts Return and A. Shift uses the last chord's
	// participating tracks instead of the cursor track.
	if (code==0x44 || code==0x20) {
		if (!mod) return HoldNote;
		if (mod==Shift) return HoldChord;
	}
	if (code==0x40) {
		// v4 hunk 16+$6ba checks Control before the transport modifiers.
		if (mod&Control) return ResetMidiEffects;
		switch (mod) {
		case 0: return Stop;
		case Shift: return ContinueSong;
		case Alt: return ContinueBlock;
		case Amiga: return PlayBlock;
		case Shift|Alt: return Play;
		}
	}
	if (code>=0x50 && code<=0x59) {
		if (!mod) return Action(Octave12+code-0x50);
		if (mod==Control) {
			// v4 hunk 16+$8e0 maps Ctrl-F8 separately to the MIDI editor.
			static const Action panels[]={FilePage,PlayPage,InstrumentPage,BlockPage,EditPage,MiscPage,
				VolumePage,MidiSettings,TransposePage,RangePage};
			static const Action standard[]={FilePage,PlayPage,FocusInstrumentName,BlockPage,EditPage,MiscPage,
				VolumePage,MidiSettings,TransposePage,RangePage};
			return (classic?panels:standard)[code-0x50];
		}
	}
	// Hunk 16+$b68 redirects keypad 1..9 only. In particular,
	// Caps Lock must never turn keypad 0 or decimal into insert/delete.
	if (mod==Control && code==0x0f) return InsertOrder;
	if (mod==Control && code==0x3c) return DeleteOrder;
	if (mod==Control || (!mod && (qualifier&4))) {
		switch (code) {
		case 0x1d: return LastOrder;
		case 0x1e: return NextOrder;
		case 0x2d: return DecBlock;
		case 0x2e: return InsertAdvance;
		case 0x2f: return IncBlock;
		case 0x3d: return FirstOrder;
		case 0x3e: return PrevOrder;
		}
	}
	switch (mod) {
	case 0:
		switch (code) {
		case 0x00: return AutoSpace;
		case 0x41: return DeleteCell;
		// Hunk 16+$125a passes the current block and row to 6+$28f6.
		case 0x42: return MarkRow;
		case 0x45: return ToggleEntry;
		case 0x46: return EraseNote;
		case 0x4c: return CursorUp;
		case 0x4d: return CursorDown;
		case 0x4e: return CursorRight;
		case 0x4f: return CursorLeft;
		}
		break;
	case Shift:
		switch (code) {
		case 0x41: return InsertCell;
		case 0x46: return EraseCell;
		case 0x4c: return PrevBlock;
		case 0x4d: return NextBlock;
		// Hunk 16+$fee/$10aa calls the same decrement/increment
		// routines as keypad minus/plus, despite the reversed key sheet.
		case 0x4e: return NextInstrument;
		case 0x4f: return PrevInstrument;
		}
		break;
	case Alt:
		switch (code) {
		case 0x41: return DeleteTrack;
		case 0x4c: return FirstBlock;
		case 0x4d: return LastBlock;
		case 0x4e: return CursorRight;
		case 0x4f: return CursorLeft;
		case 0x1d: return LastInstrument;
		case 0x1e: return NextInstrument;
		case 0x1f: return InstrumentDown;
		case 0x3d: return FirstInstrument;
		case 0x3e: return PrevInstrument;
		case 0x3f: return InstrumentUp;
		}
		break;
	case Alt|Shift:
		if (code==0x41) return InsertTrack;
		if (code==0x4e) return InstrumentDown;
		if (code==0x4f) return InstrumentUp;
		break;
	case Control:
		if (code==0x4e) return ScreenRight;
		if (code==0x4f) return ScreenLeft;
		break;
	case Amiga:
	case Amiga|Shift:
		switch (code) {
		// Hunk 16+$992 opens INSTR for I. +$ade accepts R on INSTR only.
		case 0x17: return mod==Amiga ? FocusInstrumentName : ClearInstrumentName;
		case 0x13: return classic ? FocusLoopStart : None;
		// Hunk 16+$a9c checks Shift for T. +$ac0 accepts either O.
		case 0x18: return RangeSlideVolume;
		case 0x14: return mod==Amiga ? RangeSlide1 : RangeSlide2;
		case 0x19: return mod==Amiga ? Play : None;
		case 0x23: return mod==Amiga ? SampleFilter : WriteFilter;
		case 0x32: return mod==Amiga ? CutTrack : CutBlock;
		case 0x33: return mod==Amiga ? CopyTrack : CopyBlock;
		case 0x34: return mod==Amiga ? PasteTrack : PasteBlock;
		}
		break;
	}
	return None;
}

inline int destination(Action action,int rows)
{
	return action==RowLast ? rows-1 : (action-RowStart)*rows/4;
}
}
}
#endif
