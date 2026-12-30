#ifndef MILKY_COMPACT_TRACKER_H
#define MILKY_COMPACT_TRACKER_H

#include "TrackerUI.h"
#include "TrackerActions.h"
#include "CompactMOD.h"

// The two-plane editor pages the pattern instead of scrolling the display
// at audio rate. The view and the controller use the normal tracker IDs.
struct CompactTracker {
	enum { Width=640, Height=256, Rows=16, PatternTop=88, Column=72, Left=32 };
	static void layout(TrackerUI &ui);
	static TrackerActions::Action command(int id);
	CompactMOD song;
	int order=0, row=0, channel=0, instrument=1, octave=0, speed=6, bpm=125;
	unsigned muted=0;
	bool editing=false, playing=false, loop=false, dirty=false;
	int nextOrder=-1, nextRow=-1;
	void update(TrackerUIUpdates &ui, const char *version, unsigned long freeChip) const;
	void updatePosition(TrackerUIUpdates &ui) const;
	void effect(unsigned command,unsigned value);
	bool action(TrackerActions::Action a);
	bool point(int x,int y);
	void input(int note);
	void advance();
	void format(int index,char *line,int position=-1) const;
};
#endif
