#ifndef TRACKER_PPUI_MED_SAMPLE_H
#define TRACKER_PPUI_MED_SAMPLE_H

#include "MEDSampleEditor.h"
#include "MEDPlayLayout.h"
#include "PPUIMEDBody.h"
#include "GraphicsAbstract.h"
#include "ListBox.h"
#include "VirtualKeys.h"
#include <cstring>

class PPUIMEDSample : public PPUIMEDBody
{
public:
	struct Palette { const PPColor &theme,&paper,&ink,&cursor,&signal; };
private:
	struct Plot {
		PPGraphicsAbstract &g;
		int x,y,width;
		Palette colors;
		void range(int a,int b)
		{
			g.setColor(colors.cursor);
			g.fill(PPRect(x+a,y,x+b,y+64));
		}
		void baseline()
		{
			g.setColor(colors.ink);
			g.drawLine(x,y+32,x+width-1,y+32);
		}
		void marker(int i) { g.drawLine(x+i,y,x+i,y+63); }
		void signal(const unsigned char *points,bool dots)
		{
			g.setColor(colors.signal);
			for (int i=0;i<width;++i)
				if (!i || dots) g.setPixel(x+i,y+points[i]);
				else g.drawLine(x+i-1,y+points[i-1],x+i,y+points[i]);
		}
		void overview(int a,int b)
		{
			g.setColor(colors.ink);
			g.fill(PPRect(x+a,y+59,x+b+1,y+63));
		}
	};
public:
	class Graph : public PPControl {
		const MEDSampleView &view;
		Palette colors;
		MEDSampleStroke &stroke;
	public:
		Graph(int id,PPScreen *screen,EventListenerInterface *owner,PPPoint pos,const MEDSampleView &s,Palette p,MEDSampleStroke &drag,int width=MEDSampleView::Width)
			:PPControl(id,screen,owner,pos,PPSize(width,MEDSampleView::Height)),view(s),colors(p),stroke(drag) {}
		pp_int32 dispatchEvent(PPEvent *event) override
		{
			const auto id=event->getID();
			if (id!=eLMouseDown && id!=eLMouseDrag && id!=eLMouseUp) return 0;
			const auto &p=*static_cast<const PPPoint *>(event->getDataPtr());
			const int x=p.x-location.x,y=p.y-location.y;
			if (id!=eLMouseUp) {
				if (id==eLMouseDown ? stroke.begin(view,x,y) : stroke.move(x,y))
					parentScreen->paintControl(this);
				return 0;
			}
			if (!stroke.finish(x,y)) return 0;
			PPEvent click(eCommand);
			return eventListener->handleEvent(this,&click);
		}
		void paint(PPGraphicsAbstract *g) override
		{
			if (!isVisible()) return;
			Plot plot={*g,location.x,location.y,size.width,colors};
			g->setRect(plot.x,plot.y,plot.x+size.width,plot.y+size.height);
			g->setColor(colors.paper);
			g->fill();
			(stroke.active ? stroke.preview : view).plot(plot);
		}
	};
private:
	Palette palette;
	MEDSampleView view={};
public:
	static TrackerActions::Action recorderAction(MEDRecorder::Mode mode,PPEvent *event)
	{
		const auto id=event->getID();
		if (id==eLMouseDown || id==eRMouseDown)
			return MEDRecorder::control(mode,id==eLMouseDown ? MEDRecorder::Left : MEDRecorder::Right);
		if (id==eKeyDown && event->getDataSize()>=2) {
			const auto key=*static_cast<const pp_uint16 *>(event->getDataPtr());
			if (key==VK_ESCAPE) return MEDRecorder::control(mode,MEDRecorder::Escape);
			if (key=='C' || key=='R')
				return MEDRecorder::control(mode,key=='C' ? MEDRecorder::Clear : MEDRecorder::Retain);
		}
		return TrackerActions::None;
	}
	MEDSampleStroke stroke;
	PPUIMEDSample(PPScreen *s,EventListenerInterface *listener,int id,PPControl *grid,Palette colors)
		:PPUIMEDBody(s,listener,id,grid,&colors.theme,TrackerActions::SamplePage),palette(colors)
	{
		buildMEDSampleLayout(*this);
		endPanel();
	}
	void create(const Item &item) override
	{
		auto moved=item;
		moved.x+=dx;
		moved.y+=dy;
		if (item.kind==Waveform) {
			panel->addControl(new Graph(base+item.id,screen,owner,PPPoint(moved.x,moved.y),view,palette,stroke));
			return;
		}
		PPUIControlPanel::create(moved);
		if (item.kind==Entry)
			static_cast<PPListBox *>(find(item.id))->setMaxEditSize(MEDNumberField(item).digits);
	}
	bool editing() const
	{
		for (int i=TrackerActions::PCMLength;i<=TrackerActions::PCMPhase;++i)
			if (static_cast<PPListBox *>(find(i))->isEditing()) return true;
		return false;
	}
	void setLabel(int id,const char *label) override
	{
		auto *field=static_cast<PPListBox *>(find(id));
		if (!field->isEditing()) field->updateItem(0,label);
	}
	const char *notice() const { return view.notice; }
	void update(const MEDSampleView &state)
	{
		if (state.mode>=MEDRecorder::Monitor && state.mode==view.mode && state.notice==view.notice) {
			view=state;
			screen->paintControl(find(TrackerActions::PCMGraph));
			return;
		}
		if (stroke.active && std::memcmp(&state,&view,sizeof(view))) stroke.active=false;
		view=state;
		view.update(*this);
		repaint();
	}
};
#endif
