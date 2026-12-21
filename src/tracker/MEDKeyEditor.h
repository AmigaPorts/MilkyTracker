#ifndef MILKYTRACKER_MED_KEY_EDITOR_H
#define MILKYTRACKER_MED_KEY_EDITOR_H

#include "BlockEditor.h"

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
#endif
