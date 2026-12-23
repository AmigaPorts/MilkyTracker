#ifndef MILKYTRACKER_MED_KEY_EDITOR_H
#define MILKYTRACKER_MED_KEY_EDITOR_H

#include "BlockEditor.h"
#include "TrackerActions.h"

// Ten numbered keys and two Alt modifiers. A picked range owns its data,
// so later changes to the pattern or the block clipboard cannot affect it.
class MEDKeyEditor
{
	BlockEditor::Clipboard keys[12];
	int number=0, selected=0;

public:
	int current() const { return selected; }
	void select(int index)
	{
		if (index<0 || index>=12) return;
		selected=index;
		if (index<10) number=index;
	}
	void cycle(int delta) { select((number+delta+10)%10); }
	void clear() { keys[selected].clear(); }
	const BlockEditor::Clipboard &key() const { return keys[selected]; }
	void pickBuffer(const BlockEditor::Clipboard &buffer)
	{
		if (!buffer.empty()) keys[selected]=buffer;
	}
	bool pick(const TXMPattern &p,int channel,int row,int lastChannel,int lastRow)
	{
		if (lastChannel<channel) std::swap(channel,lastChannel);
		if (lastRow<row) std::swap(row,lastRow);
		if (row<0 || channel<0 || lastRow>=p.rows || lastChannel>=p.channum) return false;
		return keys[selected].capture(p,channel,row,lastChannel-channel+1,lastRow-row+1);
	}
	bool apply(TXMPattern &p,int index,int channel,int row,int tracks) const
	{
		return index>=0 && index<12 && keys[index].place(p,channel,row,tracks,index>=10);
	}

	// Hunk 6+$2c7a searches backwards on this track, including the
	// cursor row. Return the one-based instrument or zero for no match.
	static int nearestInstrument(const TXMPattern &p,int channel,int row)
	{
		if (!p.patternData || channel<0 || channel>=p.channum || row<0 || row>=p.rows) return 0;
		for (;row>=0;--row) {
			const auto *slot=p.patternData+row*BlockEditor::stride(p)+channel*BlockEditor::slotSize(p);
			if (slot[1]) return slot[1];
		}
		return 0;
	}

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
};

// The v4 cursor table in hunk 12 has stops at characters 0,4,5,6,7,8.
// Larger tracker instruments also need an editable base-32 prefix.
struct MEDFields
{
	enum { Note=0, Prefix=3, Instrument=4, CommandHigh=5, CommandLow=6, ParamHigh=7, ParamLow=8 };
	const int count;
	explicit MEDFields(int instruments) : count(instruments>63 ? 7 : 6) {}
	int offset(int column) const { return column>0 && column<count ? column+9-count : Note; }

	bool move(TrackerActions::Action action,int &channel,int &column,int tracks,int width) const
	{
		using namespace TrackerActions;
		if (tracks<1) return false;
		int c=channel>=0 && channel<tracks ? channel : 0;
		const int i=offset(column)==Note ? 0 : column;
		switch (action) {
		case FieldLeft: case FieldRight: {
			int next=((c+tracks)*count+i+(action==FieldRight ? 1 : -1))%(tracks*count);
			channel=next/count;
			column=next%count;
			return true;
		}
		case CursorLeft: channel=i ? c : (c+tracks-1)%tracks; break;
		case CursorRight: channel=(c+1)%tracks; break;
		case ScreenLeft: channel=std::max(0,c-width); break;
		case ScreenRight: channel=std::min(tracks-1,c+width); break;
		default: return false;
		}
		column=0;
		return true;
	}
};

// EDIT keeps three independent direction pairs. A field move has priority
// in a data column. The note column combines track and row advance.
struct MEDAdvance
{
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
		pos.row=MEDKeyEditor::advanceRow(pos.row,rows,vertical,spacing,wrap);
	}
};
#endif
