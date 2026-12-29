#ifndef MILKYTRACKER_MED_ADVANCE_H
#define MILKYTRACKER_MED_ADVANCE_H

#include "TrackerActions.h"

// EDIT keeps three independent direction pairs. A field move has priority
// in a data column. The note column combines track and row advance.
struct MEDAdvance
{
	// Move to the next grid multiple even when starting between steps.
	static int advanceRow(int row,int rows,int direction,int spacing,bool wrap)
	{
		if (rows<=0 || !direction) return row;
		if (spacing<1 || spacing>16) spacing=1;
		for (int i=0;i<spacing;++i) {
			row+=direction;
			if (row<0) row=wrap?rows-1:0;
			else if (row>=rows) row=wrap?0:rows-1;
			if (row%spacing==0) break;
		}
		return row;
	}

	bool audition=false;
	int vertical=1,track=0,field=0;
	bool toggle(TrackerActions::Action action)
	{
		using namespace TrackerActions;
		auto flip=[](int &value,int dir) { value=value==dir ? 0 : dir; };
		switch (action) {
		case AuditionRow: audition=!audition; break;
		case AdvanceUp: case AdvanceDown: case ToggleAdvance: flip(vertical,action==AdvanceUp ? -1 : 1); break;
		case AdvanceTrackLeft: case AdvanceTrackRight: flip(track,action==AdvanceTrackLeft ? -1 : 1); break;
		case AdvanceFieldLeft: case AdvanceFieldRight: flip(field,action==AdvanceFieldLeft ? -1 : 1); break;
		default: return false;
		}
		return true;
	}
	bool selected(int index) const
	{
		const bool active[]={audition,vertical<0,vertical>0,track>0,track<0,field>0,field<0};
		return active[index];
	}
	template<class Position,class Column>
	void step(Position &pos,Column &column,int fields,int tracks,int rows,int spacing,bool wrap) const
	{
		if (tracks<1 || rows<1) return;
		if (column && field) {
			const int next=((pos.channel+tracks)*fields+column+field)%(tracks*fields);
			pos.channel=next/fields;
			column=next%fields;
			return;
		}
		if (track) {
			pos.channel=(pos.channel+track+tracks)%tracks;
			column=0;
		}
		pos.row=advanceRow(pos.row,rows,vertical,spacing,wrap);
	}
};
#endif
