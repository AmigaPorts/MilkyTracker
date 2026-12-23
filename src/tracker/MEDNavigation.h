#ifndef TRACKER_MED_NAVIGATION_H
#define TRACKER_MED_NAVIGATION_H

#include "TrackerActions.h"
#include "TrackerUI.h"

// The two page selectors are independent. In v4 hunk 16+$141a..$14dc
// FILES saves both selections. Choosing a top tool restores the old
// lower tool, and choosing a lower tool restores the old top tool.
class MEDNavigation
{
	TrackerActions::Action pendingEntry=TrackerActions::None;
	TrackerActions::Action previous=TrackerActions::PlayPage;
public:
	using Action=TrackerActions::Action;
	Action active=TrackerActions::PlayPage;
	Action lower=TrackerActions::PatternPage;
	bool welcome=false;

	static bool isLower(Action target)
	{
		using namespace TrackerActions;
		return target==PatternPage || target==SampleList || target==SamplePage || target==NotationPage || target==LiveSynthPage;
	}
	static bool isPage(Action target)
	{
		using namespace TrackerActions;
		return target==About || (target>=PlayPage && target<=RangePage) || isLower(target);
	}
	bool shows(Action target) const
	{
		using namespace TrackerActions;
		if (welcome) return target==About;
		return target==active || (active!=FilePage && target==lower);
	}
	static bool instrumentShortcut(Action key)
	{
		using namespace TrackerActions;
		return key==FocusInstrumentName || key==ClearInstrumentName || key==FocusLoopStart;
	}
	// The v4 REP gadget is only available on the current INSTR page.
	// Defer activation until the page and its edited value are on screen.
	bool requestInstrumentEntry(Action key)
	{
		using namespace TrackerActions;
		if (!instrumentShortcut(key) || (key==FocusLoopStart && !shows(InstrumentPage))) return false;
		pendingEntry=key==FocusLoopStart ? LoopStart : InstrumentName;
		return true;
	}
	void focusInstrumentEntry(TrackerUIEntries &ui)
	{
		using namespace TrackerActions;
		if (pendingEntry==None || !shows(InstrumentPage)) return;
		const Action field=pendingEntry;
		pendingEntry=None;
		ui.focusEntry(field);
	}
	// A repeated page key leaves the current selection, fields and
	// scroll position alone. An explicit file operation is independent.
	bool navigate(Action target)
	{
		using namespace TrackerActions;
		if (!isPage(target) || shows(target)) return false;
		if (target!=InstrumentPage) pendingEntry=None;
		welcome=target==About;
		if (welcome) {
			active=PlayPage;
			lower=PatternPage;
		} else if (isLower(target)) {
			if (active==FilePage) active=previous;
			lower=target;
		} else {
			if (target==FilePage) previous=active;
			active=target;
		}
		return true;
	}
};

#endif
