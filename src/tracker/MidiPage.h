#ifndef TRACKER_MIDI_PAGE_H
#define TRACKER_MIDI_PAGE_H

#include "TrackerUI.h"
#ifdef MILKY_LINK
#include "LiveArrangement.h"
#endif

class ModuleEditor;

// The page supplies the same ordered fields, units and bounds to every
// toolkit. Editing is local until Apply. Zero clock division means off.
class MidiPage
{
public:
	enum Kind { Sync, Instrument, ClockOnly, LinkOnly };
	enum Parameter { Source, Follow, Divide, BeatRows, Ports, Dumps, Link, Scale, Transport, Launch, FirstBeat, LoopBeats,
	                 OutChannel, OutputMode, Preset, Suppress, Volume, InChannel, MaxFields };
	struct Field {
		Parameter parameter;
		const char *label;
		TrackerUI::Range range;
		int value;
	};
	MidiPage(ModuleEditor &doc,Kind kind);
	const char *title() const;
	int count() const { return rows; }
	int heightInRows() const;
	bool visible(int row) const;
	const Field &field(int i) const { return fields[i]; }
	void build(TrackerUI &ui) const;
	const char *const *choices(int row) const;
	void change(int i,int value);
	void describe(char *text,unsigned size);
	bool statusChanged() const;
	const char *apply();
private:
	ModuleEditor &doc;
	const Kind kind;
	const int instrument;
	int rows=0;
	Field fields[MaxFields]={};
	unsigned displayedLink=0,displayedSong=0;
#ifdef MILKY_LINK
	LiveArrangement displayedRange;
#endif
	bool hasSelector() const { return rows && fields[0].parameter==Source; }
	bool linkSelected() const { return !hasSelector() || get(Source)==1; }
	unsigned songPeriod() const;
	void add(Parameter p,const char *label,int max,int value);
	int get(Parameter p) const;
	bool changed(Parameter p) const;
};
#endif
