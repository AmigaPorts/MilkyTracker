#ifndef MILKY_COMPACT_TRACKER_H
#define MILKY_COMPACT_TRACKER_H

#include "MEDPlayLayout.h"
#include "MEDNavigation.h"
#include "CompactSample.h"

// The 68000 profile keeps a writable module in chip memory. It consumes the
// same control descriptions and actions as the full tracker.
struct CompactTracker {
	using Action=TrackerActions::Action;
	enum { Width=640, Height=256 };
	enum Layout { Standard, Classic, Octamed } layout=Standard;
	MEDNavigation pages;
	CompactSample sample;
private:
	struct Free { void operator()(void *p) const { std::free(p); } };
	std::unique_ptr<unsigned char,Free> clipboard;
	std::unique_ptr<unsigned,Free> marks;
	unsigned clipWidth=0;
	bool editBlock(Action action);
public:
	static bool blockCommand(int id);
	bool highlighted(int position,int line) const;
	MEDVolumeView volume={0,0,64,{64,64,64,64,64,64,64,64,64,64,64,64,64,64,64,64}};
	// v4 hunk 41+$64 applies both gains before truncating to Paula units.
	unsigned outputVolume(int track,unsigned note) const {
		return (note*volume.levels[track]*volume.master)>>12;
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
	int order=0, row=0, channel=0, instrument=1, octave=0, speed=6, bpm=125, step=1;
	unsigned muted=0;
	bool editing=false, playing=false, loop=false, dirty=false, decimal=false;
	int nextOrder=-1, nextRow=-1;
	MEDStatusView status() const;
	void updateTempo(TrackerUIUpdates &ui,int previousBPM,int previousSpeed) const;
	void update(TrackerUIUpdates &ui,unsigned long freeChip) const;
	void effect(unsigned command,unsigned value);
	bool action(Action a,int input=0);
	bool editOrder(Action a);
	bool supports(int id) const;
	MEDInstrumentView instrumentView(char (&name)[23]) const;
	bool changeLoop(const char *start,const char *length);
	void renameInstrument(const char *name);
	bool point(int track,int line);
	void input(int note);
	void advance();
	void format(int index,char *line,int first=0,int position=-1) const;
};
#endif
