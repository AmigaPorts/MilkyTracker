#ifndef MILKY_COMPACT_TRACKER_H
#define MILKY_COMPACT_TRACKER_H

#include "MEDPlayLayout.h"
#include "MEDNavigation.h"
#include "CompactSample.h"
#include "MEDChordEntry.h"

// The 68000 profile keeps a writable module in chip memory. It consumes the
// same control descriptions and actions as the full tracker.
struct CompactTracker : CompactSequence {
	using Action=TrackerActions::Action;
	enum { Width=640, Height=256 };
	enum Layout { Standard, Classic, Octamed } layout=Standard;
	MEDNavigation pages;
	CompactSample sample;
private:
	struct Free { void operator()(void *p) const { std::free(p); } };
	std::unique_ptr<unsigned char,Free> clipboard;
	std::unique_ptr<unsigned,Free> marks;
	unsigned clipWidth=0,clipRows=0;
	bool allocateClip(unsigned width,unsigned rows);
	MEDChordEntry chordKeys;
	int anchorTrack=-1,anchorRow=-1;
	void clearSelection();
	bool editBlock(Action action);
	static void noteName(char *out,int pitch);
public:
	MEDTransposeView transpose={};
	MEDTransposeView transposeView() const;
	bool pickTransposeNote(int note);
	const char *editTranspose(Action action,int value=0,const char *text=nullptr,bool (*confirmSong)()=nullptr);
	unsigned playPeriod(unsigned period) const;
	static bool blockCommand(int id);
	static bool rangeCommand(int id);
	const char *editRange(Action action,int value=0);
	MEDRangeView range={0,-1,-1,-1,-1,0xffff,false,true,4,1};
	bool highlighted(int position,int line) const;
	MEDVolumeView volume={0,0,64,{64,64,64,64,64,64,64,64,64,64,64,64,64,64,64,64}};
	// v4 hunk 41+$64 applies both gains before truncating to Paula units.
	unsigned outputVolume(int track,unsigned note) const {
		// Avoid long multiplies on the 68000, especially at unity gain.
		const unsigned short gain=volume.levels[track];
		if (gain==64 && volume.master==64) return note;
		const unsigned short scaled=static_cast<unsigned short>(note)*gain;
		return (scaled*static_cast<unsigned short>(volume.master))>>12;
	}
	bool navigate(Action target);
	bool showingSample() const { return pages.shows(TrackerActions::SamplePage); }
	MEDPlayOptions options={{true,false,false,false}};
	MEDFileView files;
	bool palPage() const { return layout==Octamed || pages.active!=TrackerActions::PlayPage || showingSample(); }
	TrackerPanelState panels;
	void build(TrackerUI &ui,const char *title) const;
	Action command(int id,int &input,bool shift=false);
	CompactMOD song;
	int channel=0, instrument=1, octave=0, step=1;
	unsigned muted=0;
	bool editing=false, dirty=false, decimal=false;
	MEDStatusView status() const;
	void updateTempo(TrackerUIUpdates &ui,int previousBPM,int previousSpeed) const;
	void update(TrackerUIUpdates &ui,unsigned long freeChip) const;
	bool action(Action a,int input=0);
	bool editOrder(Action a);
	bool supports(int id) const;
	MEDInstrumentView instrumentView(char (&name)[23]) const;
	bool changeLoop(const char *start,const char *length);
	void renameInstrument(const char *name);
	bool point(int track,int line,bool extend=false);
	void input(int note,int source=-1);
	bool release(int source);
	void cancelChord() { chordKeys.cancel(); }
	void advance();
	void format(int index,char *line,int first=0,int position=-1) const;
};
#endif
