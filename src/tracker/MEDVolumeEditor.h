#ifndef MILKYTRACKER_MED_VOLUME_EDITOR_H
#define MILKYTRACKER_MED_VOLUME_EDITOR_H

#include "MEDPlayLayout.h"

struct MEDPageState;
class ModuleEditor;
class PlayerController;

// Keep the bank fixed while playback moves the pattern cursor.
class MEDVolumeEditor
{
	MEDPageState &state;
	ModuleEditor &doc;
	PlayerController &player;
	MEDVolumeView view;
public:
	MEDVolumeEditor(MEDPageState &state,ModuleEditor &doc,PlayerController &player);
	void update(TrackerUIUpdates &ui) const { view.update(ui); }
	void handle(TrackerUIUpdates &ui,TrackerActions::Action action,const char *text);
};

#endif
