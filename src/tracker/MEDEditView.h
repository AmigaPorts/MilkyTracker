#ifndef MILKYTRACKER_MED_EDIT_VIEW_H
#define MILKYTRACKER_MED_EDIT_VIEW_H

#include "MEDPreferences.h"
#include "TrackerUI.h"

// Both EDIT layouts read the same keyboard, cursor and programmed-key state.
// The compact dialog uses the eight octaves of the standard pattern editor.
struct MEDEditView : TrackerActions::MEDKeySettings {
	int spacing,program,column,octave,bank,tracks;
	unsigned muted;
	bool entry,automatic;
	char contents[10];
	void readTracks(const bool *mute,int first,int count);
	void update(TrackerUIUpdates &ui,const MEDEditView *previous,bool compact,
	            bool refreshSpacing=false) const;
};

// The compact native tracker shows "C-2 01 F20". The PPUI grid also
// exposes the two volume columns, numbered 3 and 4 by PatternEditor.
struct MEDStandardFields {
	enum { Count=6 };
	static int offset(int column)
	{
		static const int positions[]={0,4,5,7,8,9};
		return column>0 && column<Count ? positions[column] : 0;
	}
	static int at(int character)
	{
		for (int i=1;i<Count;++i) if (character==offset(i)) return i;
		return 0;
	}
	static int inner(int column) { return column>2 ? column+2 : column; }
};

struct MEDEditDialog {
	enum { Width=308, Height=220, RowCount=10, MaxItems=9 };
	static void build(TrackerUI &ui);
};

#endif
