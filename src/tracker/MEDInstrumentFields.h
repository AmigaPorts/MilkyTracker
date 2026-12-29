#ifndef MILKYTRACKER_MED_INSTRUMENT_FIELDS_H
#define MILKYTRACKER_MED_INSTRUMENT_FIELDS_H

#include "MEDPlayLayout.h"

struct MEDPageState;
class ModuleEditor;
class PlayerController;

// Standard layout counterpart of the INSTR controls.
// The toolkit owns the live strings until the user accepts the edit.
class MEDInstrumentFields
{
	using Action=TrackerActions::Action;
	MEDPageState &state;
	ModuleEditor &doc;
	PlayerController &player;
	const int instrument,sample;
	char name[MEDInstrumentView::NameLength+1]={};
	char numbers[MEDInstrumentView::FieldCount-1][MEDInstrumentView::NumericLength+1]={};
	MEDInstrumentView view;
	MEDInstrumentView::FieldLayout layout;
public:
	MEDInstrumentFields(MEDPageState &state,ModuleEditor &doc,PlayerController &player,Action key);
	void clearName();
	void build(TrackerUI &ui) const { layout.build(ui); }
	int height() const { return layout.height(); }
	int count() const { return layout.count; }
	int id(int row) const { return layout.rows[row].id; }
	bool focus(TrackerUIEntries &ui,Action key) const { return view.focusField(ui,key); }
	const char *initial(int id) const;
	const char *apply(const MEDInstrumentView::Fields &fields);
};

#endif
