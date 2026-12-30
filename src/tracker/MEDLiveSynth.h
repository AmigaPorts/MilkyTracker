#ifndef TRACKER_MED_LIVE_SYNTH_H
#define TRACKER_MED_LIVE_SYNTH_H

#include "TrackerActions.h"
#include "MEDTableEditor.h"
#include "MEDWaveEditor.h"

class ModuleEditor;
class TrackerUIUpdates;
struct TXMSample;

struct SynthView {
	MEDProgram::Table tables[2];
	int row, column, speedTable, index, count, start, end;
	TrackerActions::Action field;
	MEDWave waves[2];
	bool right, line, blend, hybrid;

	void update(TrackerUIUpdates &ui) const;
	void updateTables(TrackerUIUpdates &ui,bool compact) const;
	void selectField();

	// V4 hunk 30+$14d0 and the six X positions in hunk 31. Split the
	// 10x10 outline at row boundaries so a single gadget can repaint
	// its own part without touching the neighbouring text objects.
	template<class Line>
	void cursor(int cell,Line line) const
	{
		if (!count || cell/6!=column+2 ||
		    field<TrackerActions::SynthCommand || field>TrackerActions::SynthLow) return;
		const int x=3+8*(field-TrackerActions::SynthCommand);
		switch (cell%6) {
		case 1: line(x,7,x+9,7); break;
		case 2: line(x,0,x,7); line(x+9,0,x+9,7); break;
		case 3: line(x,0,x+9,0); break;
		}
	}
	// Returns true only when the program needs to be written back.
	bool editTable(TrackerActions::Action action,int input,bool entry,const char *&notice);
	static TrackerActions::Action cell(int position,int &input)
	{
		input=position<12 ? position%6-2 : position-12;
		return position<12 ? TrackerActions::SynthRow : TrackerActions::SynthColumn;
	}
	TrackerActions::Action shortcut(int code,bool shift,bool entry) const;
	static bool numeric(const char *text,int &input);
	// Hunk 30+$5d0 converts bytes to words before +$1fd4 accepts 1..64.
	static int waveLength(int bytes)
	{
		const int words=bytes/2;
		return words>=1 && words<=64 ? 2*words : 0;
	}
	static int wavePoint(int x,int y)
	{
		return x>=0 && x<256 && y>=0 && y<64 ? x/2+(y<<8) : -1;
	}
	// Hunk 18+$e4a uses pairs of pixels for each of the 128 samples.
	template<class Point>
	static void grid(int side,Point point)
	{
		for (int j=1;j<64;j+=2) {
			int tick=(j&3)==3 || j==29 ? 3 : 2;
			for (int i=0;i<tick;++i) { point(i,j); point(127-i,j); }
		}
		for (int j=side?3:11;j<64;j+=8) for (int i=7;i<127;i+=8) point(i,j);
		for (int i=7;i<=63;i=2*i+1) {
			point(i,62);
			point(i,63);
		}
		for (int i=0;i<128;++i) point(i,31);
		for (int i=1;i<128;i+=2) { point(i,29); point(i,30); }
		for (int i=3;i<128;i+=4) { point(i,32); point(i,33); }
		for (int i=3;i<128;i+=8) if (i<20 || i>106) point(i,34);
	}
};

// Own the editing state separately from MUI objects and the player.
class LiveSynthController
{
	// Undo snapshot of the last edit to either side. The current work
	// wave belongs to the document and survives a change of editor.
	MEDWave beforeWave={};
	int transformStart=0, undoSide=-1, anchor=-1, instrument=-1;
	unsigned noiseSeed=1;

	using Action=TrackerActions::Action;
	const char *notice=nullptr;
	void message(const char *text) { notice=text; }
	const MEDProgram *programFor(ModuleEditor &editor,TXMSample *base);
	void readSynth(ModuleEditor &editor,SynthView &s,bool reset);
public:
	void leave() { instrument=-1; }
	bool canUndo() const { return undoSide>=0; }
	int markedWave() const { return transformStart; }
	struct Result { const char *question,*notice; };
	Result command(ModuleEditor &editor,SynthView &s,bool entry,Action a,int input,bool approved=false);
	void refresh(ModuleEditor &editor,SynthView &s,bool edited);
private:
	void apply(ModuleEditor &editor,SynthView &s,bool entry,Action a,int input);
	void bankCommand(ModuleEditor &editor,SynthView &s,TXMSample &base,Action a,int input);
	void waveCommand(ModuleEditor &editor,SynthView &s,TXMSample &base,Action a,int input);
};

// The standard dialog edits the same live instrument as the classic page.
// Its edit switch is local, independent of pattern recording.
class MEDTablePanel {
	ModuleEditor &doc;
	LiveSynthController controller;
	bool entry=false;
	void updateWave(TrackerUIUpdates &ui,const char *notice) const;
public:
	enum Page { Tables, Wave, Bank };
	Page page=Tables;
	SynthView view={};
	explicit MEDTablePanel(ModuleEditor &module):doc(module) { controller.refresh(doc,view,true); }
	void update(TrackerUIUpdates &ui,const char *notice=nullptr) const;
	bool drawPoint(TrackerUIUpdates &ui,int point);
	const char *handle(TrackerUIUpdates &ui,TrackerActions::Action action,
	                   const char *text=nullptr,bool approved=false);
	TrackerActions::Action shortcut(int code,bool shift) const
	{
		return page==Tables ? view.shortcut(code,shift,entry) : TrackerActions::None;
	}
};
#endif
