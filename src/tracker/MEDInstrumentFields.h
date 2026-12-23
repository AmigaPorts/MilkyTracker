#ifndef MILKYTRACKER_MED_INSTRUMENT_FIELDS_H
#define MILKYTRACKER_MED_INSTRUMENT_FIELDS_H

#include "MEDPlayLayout.h"

struct MEDPageState;
class ModuleEditor;
class PlayerController;

// Standard layout counterpart of the INSTR name and repeat gadgets.
// The toolkit owns the live strings until the user accepts the edit.
class MEDInstrumentFields
{
	using Action=TrackerActions::Action;
	MEDPageState &state;
	ModuleEditor &doc;
	PlayerController &player;
	const int instrument,sample;
	char name[MEDInstrumentView::NameLength+1]={};
	char start[12],length[12];
	MEDInstrumentView view;
public:
	MEDInstrumentFields(MEDPageState &state,ModuleEditor &doc,PlayerController &player,Action key);
	void clearName();
	void build(TrackerUI &ui) const { view.buildFields(ui); }
	bool focus(TrackerUIEntries &ui,Action key) const { return view.focusField(ui,key); }
	const char *initial(int id) const;
	const char *apply(const char *newName,const char *newStart,const char *newLength);
};

#endif
