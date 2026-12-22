#ifndef TRACKER_MED_PLAY_LAYOUT_H
#define TRACKER_MED_PLAY_LAYOUT_H

#include "TrackerActions.h"

class TrackerUI;
class TrackerUIUpdates;

struct MEDPlayView {
	unsigned char orders[256];
	int order,orderCount,soundMode,bpm,ticks;
	bool filter,stSlides,splitHQ,spd,playing,patternPlay,decimal;
};

struct MEDPlayOptions {
	bool effects[4];
	TrackerActions::Action resolve(TrackerActions::Action action,int &input,const MEDPlayView &view);
};

void buildMEDPlayLayout(TrackerUI &ui);
void updateMEDPlayLayout(TrackerUIUpdates &ui,const MEDPlayOptions &options,
                         const MEDPlayView &view,const MEDPlayView *previous);

#endif
