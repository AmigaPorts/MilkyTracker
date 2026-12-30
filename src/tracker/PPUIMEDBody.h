#ifndef TRACKER_PPUI_MED_BODY_H
#define TRACKER_PPUI_MED_BODY_H

#include "PPUIControlPanel.h"
#include "Container.h"
#include "Screen.h"

// The lower pages replace the grid. Their original coordinates start
// at y=77. PPUI can move the grid when tabs or scopes change height.
class PPUIMEDBody : public PPUIControlPanel
{
	PPContainer *body;
protected:
	EventListenerInterface *owner;
	int base,dx,dy;
	PPUIMEDBody(PPScreen *screen,EventListenerInterface *listener,int id,PPControl *grid,
	            const PPColor *color,int page)
		:PPUIControlPanel(screen,listener,id,color),owner(listener),base(id),dx(0),dy(-77)
	{
		const auto pos=grid->getLocation();
		const auto size=grid->getSize();
		dx=pos.x+(size.width-640)/2;
		dy=pos.y-77;
		PPUIControlPanel::create({Panel,page,dx,pos.y,640,size.height,"",0});
		body=panel;
	}
public:
	void show(PPControl *grid,bool on)
	{
		if (on) {
			const auto origin=grid->getLocation();
			const auto size=grid->getSize();
			const auto current=body->getLocation();
			const int x=origin.x+(size.width-640)/2;
			if (x!=current.x || origin.y!=current.y)
				body->move(PPPoint(x-current.x,origin.y-current.y));
			if (size.height!=body->getSize().height)
				body->setSize(PPSize(640,size.height));
		}
		body->show(on);
	}
	void repaint() { if (!screen->getModalControl()) screen->paintControl(body); }
};
#endif
