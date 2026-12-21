#ifndef MILKYTRACKER_MED_SHORTCUTS_H
#define MILKYTRACKER_MED_SHORTCUTS_H

#include "MUIInterface.h"

namespace MUIInterface {
namespace MEDKeys {
// Physical Amiga keys, independent of the Workbench language. Fold both
// shift, alt and Amiga keys. Numeric keypad keys have their own raw codes.
enum Modifier { Shift=1, Control=2, Alt=4, Amiga=8 };
inline Action lookup(unsigned code,unsigned qualifier,bool classic)
{
	const unsigned mod=((qualifier&3)?Shift:0) | ((qualifier&8)?Control:0) |
		((qualifier&48)?Alt:0) | ((qualifier&192)?Amiga:0);
	if (code>=0x80) return None;
	if (code==0x40) {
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
			static const Action panels[]={FilePage,PlayPage,InstrumentPage,BlockPage,EditPage,MiscPage,
				Volume,None,Transpose,Advanced};
			static const Action standard[]={Open,None,Instruments,Advanced,None,Settings,
				Volume,None,Transpose,Advanced};
			return (classic?panels:standard)[code-0x50];
		}
	}
	if (mod==Control || (!mod && (qualifier&4))) {
		switch (code) {
		case 0x0f: return InsertOrder;
		case 0x1d: return LastOrder;
		case 0x1e: return NextOrder;
		case 0x2d: return DecBlock;
		case 0x2e: return InsertAdvance;
		case 0x2f: return IncBlock;
		case 0x3d: return FirstOrder;
		case 0x3e: return PrevOrder;
		case 0x3c: return DeleteOrder;
		}
	}
	switch (mod) {
	case 0:
		switch (code) {
		case 0x00: return AutoSpace;
		case 0x41: return DeleteCell;
		case 0x42: return classic ? MarkRow : None;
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
		case 0x4e: return PrevInstrument;
		case 0x4f: return NextInstrument;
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
