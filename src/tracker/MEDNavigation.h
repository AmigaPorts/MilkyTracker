#ifndef TRACKER_MED_NAVIGATION_H
#define TRACKER_MED_NAVIGATION_H

#include "TrackerActions.h"

// The two page selectors are independent. In v4 hunk 16+$141a..$14dc
// FILES saves both selections. Choosing a top tool restores the old
// lower tool, and choosing a lower tool restores the old top tool.
class MEDNavigation
{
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
	// A repeated page key leaves the current selection, fields and
	// scroll position alone. An explicit file operation is independent.
	bool navigate(Action target)
	{
		using namespace TrackerActions;
		if (!isPage(target) || shows(target)) return false;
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
