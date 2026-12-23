#ifndef MILKYTRACKER_MED_SCORE_EDITOR_H
#define MILKYTRACKER_MED_SCORE_EDITOR_H

#include "MEDPageState.h"
#include "MEDStaff.h"

// The dialog is a view onto the same notation state as the classic panel.
// On a narrow screen keep the clefs and key signature fixed and page by
// four cells. Accidentals and ties are computed over the entire bar.
class MEDScoreEditor
{
	using Action=TrackerActions::Action;
	MEDPageState &state;
	ModuleEditor &doc;
	int row,tracks;
	bool compact,editing;
	void refresh();
public:
	MEDScore::Bar bar={};
	MEDScoreEditor(MEDPageState &state,ModuleEditor &doc,bool compact,bool entry);
	const MEDScore::Settings &settings() const { return state.score; }
	MEDScore::Window window() const { return {settings().notation.rows(),row,compact}; }
	void update(TrackerUIUpdates &ui,const char *error=nullptr) const;
	const char *command(Action action,int value=0);
	const char *fields(const char *transpose,const char *first,const char *end);
	MEDPageState::Result print(const std::string &name,bool approved=false) const {
		return state.printScore(doc,name,approved);
	}
};
#endif
