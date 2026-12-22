#ifndef TRACKER_MED_PLAY_LAYOUT_H
#define TRACKER_MED_PLAY_LAYOUT_H

#include "TrackerActions.h"
#include "TrackerUI.h"
#include "TempoReadout.h"

// Shared control rectangles for the v4 page selector and track switches.
TrackerUI::Item medToolbarPanel();
TrackerUI::Item medPageKey(int index);
TrackerUI::Item medMuteKey(int channel);

struct MEDPlayView {
	TempoReadout link;
	unsigned char orders[256];
	int order,orderCount,soundMode,bpm,ticks;
	bool filter,stSlides,splitHQ,spd,playing,patternPlay,decimal;
};

struct MEDStatusView : MEDPlayView {
	int block,blockCount,ins,octave,step;
	unsigned songNumber,songCount;
	bool entry,chord;
	char instrument[24];
};

void buildMEDStatusLayout(TrackerUI &ui);
void updateMEDStatusLayout(TrackerUIUpdates &ui,const MEDStatusView &view,const MEDStatusView *previous);

struct MEDPlayOptions {
	bool effects[4];
	TrackerActions::Action resolve(TrackerActions::Action action,int &input,const MEDPlayView &view);
};

void buildMEDWelcomeLayout(TrackerUI &ui);
void buildMEDSynthEmpty(TrackerUI &ui);
void buildMEDSynthLayout(TrackerUI &ui);
void buildMEDLibraryLayout(TrackerUI &ui,bool scrollGadgets,bool amigaPaths);
void buildMEDBrowserLayout(TrackerUI &ui,int x,int y,int width,int height,bool volumes);
void buildMEDPageLayout(TrackerUI &ui,TrackerActions::Action page);
void buildMEDEditorLayout(TrackerUI &ui,int width,const char *title);
void buildMEDPlayLayout(TrackerUI &ui);
void updateMEDPlayLayout(TrackerUIUpdates &ui,const MEDPlayOptions &options,
                         const MEDPlayView &view,const MEDPlayView *previous);

#endif
