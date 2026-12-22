#ifndef TRACKER_PPUI_CONTROL_PANEL_H
#define TRACKER_PPUI_CONTROL_PANEL_H

#include "TrackerUI.h"

class PPScreen;
class PPContainer;
class EventListenerInterface;

// Builds a tree of PPUI controls. PPScreen owns completed panels. The
// listener belongs to the application and outlives the controls.
class PPUIControlPanel : public TrackerUI, public TrackerUIUpdates
{
	EventListenerInterface *listener;
	PPContainer *root;
protected:
	PPScreen *screen;
	PPContainer *panel;
public:
	PPUIControlPanel(PPScreen *screen,EventListenerInterface *listener);
	void create(const Item &item) override;
	void endPanel() override;
	void setLabel(int id,const char *label) override;
	void setButtonText(int id,const char *text) override;
	void select(int id,bool on) override;
	void setValue(int id,int value,int maximum) override;
};

#endif
