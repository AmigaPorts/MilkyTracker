#ifndef TRACKER_PPUI_CONTROL_PANEL_H
#define TRACKER_PPUI_CONTROL_PANEL_H

#include "TrackerUI.h"

struct PPColor;
class PPScreen;
class PPContainer;
class PPControl;
class EventListenerInterface;

// Builds a tree of PPUI controls. PPScreen owns completed panels. The
// listener belongs to the application and outlives the controls.
class PPUIControlPanel : public TrackerUI, public TrackerUIUpdates
{
	EventListenerInterface *listener;
	PPContainer *root;
	PPContainer *host=nullptr;
	const int idBase;
	const PPColor *panelColor;
protected:
	PPScreen *screen;
	PPContainer *panel;
public:
	PPUIControlPanel(PPScreen *screen,EventListenerInterface *listener,int idBase=0,const PPColor *panelColor=nullptr);
	static PPControl *messageButton(PPContainer &dialog,int key);
	void mount(PPContainer *parent) { host=parent; }
	PPControl *find(int id) const;
	void paintExposed(PPControl *control) const;
	void create(const Item &item) override;
	void endPanel() override;
	void setLabel(int id,const char *label) override;
	void setButtonText(int id,const char *text) override;
	void select(int id,bool on) override;
	void setEnabled(int id,bool enabled) override;
	void setVisible(int id,bool visible) override;
	void setValue(int id,int value,int maximum) override;
};

#endif
