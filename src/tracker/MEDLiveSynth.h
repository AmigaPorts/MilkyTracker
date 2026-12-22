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
	MEDWave waves[2];
	bool right, line, blend, hybrid;

	void update(TrackerUIUpdates &ui) const;
	static TrackerActions::Action cell(int position,int &input)
	{
		input=position<12 ? position%6-2 : position-12;
		return position<12 ? TrackerActions::SynthRow : TrackerActions::SynthColumn;
	}
	static TrackerActions::Action shortcut(int code,int digit,bool entry);
	static bool numeric(const char *text,int &input);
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
	// One session-local work buffer, separate from the live instrument. Read
	// the program only on page entry or edits, never on a playback tick.
	MEDWave beforeWave={};
	int transformStart=0, undoSide=-1, anchor=-1, instrument=-1;
	bool firstNibble=true;
	unsigned noiseSeed=1;

	using Action=TrackerActions::Action;
	const char *notice=nullptr;
	void message(const char *text) { notice=text; }
	const MEDProgram *programFor(ModuleEditor &editor,TXMSample *base);
	void readSynth(ModuleEditor &editor,SynthView &s,bool reset);
public:
	void cancelDigit() { firstNibble=true; }
	void leave() { instrument=-1; cancelDigit(); }
	struct Result { const char *question,*notice; };
	Result command(ModuleEditor &editor,SynthView &s,bool entry,Action a,int input,bool approved=false);
	void refresh(ModuleEditor &editor,SynthView &s,bool edited);
private:
	void apply(ModuleEditor &editor,SynthView &s,bool entry,Action a,int input);
	void bankCommand(ModuleEditor &editor,SynthView &s,TXMSample &base,Action a,int input);
	void waveCommand(ModuleEditor &editor,SynthView &s,TXMSample &base,Action a,int input);
};
#endif
