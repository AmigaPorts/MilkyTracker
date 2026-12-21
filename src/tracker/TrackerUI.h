// The tracker supplies geometry, semantic IDs and initial state. Backends own
// their widgets, fonts, event subscriptions and lifetime. No toolkit headers.
#ifndef TRACKER_UI_H
#define TRACKER_UI_H

// Shared section routing. A control chooses a section, never a toolkit
// window. Synth editing is an explicit action within the editors.
enum class TrackerSection { None, Configuration, Help, Instrument, Sample, Advanced, Transpose, Optimize };
TrackerSection trackerSectionFor(int control);

class TrackerUI
{
public:
	enum Kind { Panel, Button, Label, List, Peak, Scopes, Tabs, Pattern, Piano, InputPanel };
	enum Style {
		Tiny=1, Flat=2, Toggle=4, Selected=8, Hidden=16, Caption=32,
		Accent=64, Vertical=128, Compact=256, Highlight=512
	};
	struct Item {
		Kind kind;
		int id, x, y, width, height;
		const char *text;
		unsigned style;
	};
	virtual ~TrackerUI() {}
	// Each panel is followed by its children, in drawing order. Coordinates
	// are absolute so a backend can also implement the layout with gadgets.
	virtual void create(const Item &item)=0;
	virtual void endPanel()=0;
};

void buildTrackerLayout(TrackerUI &ui, int width, int height, bool classic, int scopeHeight);

// Resolve alternate toolbar positions from the original layout each time.
struct TrackerPanelState {
	bool extendedOrders=false, flippedSpeed=false;
	TrackerUI::Item resolve(int panel,TrackerUI::Item item) const;
};
#endif
