#ifndef TRACKER_PPUI_MED_SAMPLE_H
#define TRACKER_PPUI_MED_SAMPLE_H

#include "MEDSampleEditor.h"
#include "MEDPlayLayout.h"
#include "PPUIMEDBody.h"
#include "GraphicsAbstract.h"
#include "ListBox.h"

class PPUIMEDSample : public PPUIMEDBody
{
public:
	struct Palette { const PPColor &theme,&paper,&ink,&cursor,&signal; };
private:
	struct Plot {
		PPGraphicsAbstract &g;
		int x,y;
		Palette colors;
		void range(int a,int b)
		{
			g.setColor(colors.cursor);
			g.fill(PPRect(x+a,y,x+b,y+64));
		}
		void baseline()
		{
			g.setColor(colors.ink);
			g.drawLine(x,y+32,x+639,y+32);
		}
		void marker(int i) { g.drawLine(x+i,y,x+i,y+63); }
		void signal(const unsigned char *points,bool dots)
		{
			g.setColor(colors.signal);
			for (int i=0;i<640;++i)
				if (!i || dots) g.setPixel(x+i,y+points[i]);
				else g.drawLine(x+i-1,y+points[i-1],x+i,y+points[i]);
		}
		void overview(int a,int b)
		{
			g.setColor(colors.ink);
			g.fill(PPRect(x+a,y+59,x+b+1,y+63));
		}
	};
	class Graph : public PPControl {
		const MEDSampleView &view;
		Palette colors;
		int anchor=-1;
	public:
		Graph(int id,PPScreen *screen,EventListenerInterface *owner,PPPoint pos,const MEDSampleView &s,Palette p)
			:PPControl(id,screen,owner,pos,PPSize(640,64)),view(s),colors(p) {}
		pp_int32 dispatchEvent(PPEvent *event) override
		{
			if (event->getID()!=eLMouseDown && event->getID()!=eLMouseUp) return 0;
			const auto &p=*static_cast<const PPPoint *>(event->getDataPtr());
			int x=p.x-location.x,y=p.y-location.y;
			int point=x<0 || x>=640 || y<0 || y>=64 ? -1 : int(MEDSampleView::point(x,y));
			if (event->getID()==eLMouseDown) { anchor=point; return 0; }
			int first=anchor;
			anchor=-1;
			if (point<0 || first<0) return 0;
			int stroke=MEDSampleView::stroke(first,point);
			PPEvent click(eCommand,&stroke,sizeof(stroke));
			return eventListener->handleEvent(this,&click);
		}
		void paint(PPGraphicsAbstract *g) override
		{
			if (!isVisible()) return;
			Plot plot={*g,location.x,location.y,colors};
			g->setRect(plot.x,plot.y,plot.x+640,plot.y+64);
			g->setColor(colors.paper);
			g->fill();
			view.plot(plot);
		}
	};
	Palette palette;
	MEDSampleView view={};
public:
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
			panel->addControl(new Graph(base+item.id,screen,owner,PPPoint(moved.x,moved.y),view,palette));
			return;
		}
		PPUIControlPanel::create(moved);
		if (item.kind==Entry)
			static_cast<PPListBox *>(find(item.id))->setMaxEditSize(MEDNumberField(item).digits);
	}
	bool editing() const
	{
		for (int i=TrackerActions::PCMStart;i<=TrackerActions::PCMPhase;++i)
			if (static_cast<PPListBox *>(find(i))->isEditing()) return true;
		return false;
	}
	void setLabel(int id,const char *label) override
	{
		if (id==TrackerActions::PCMLength) PPUIControlPanel::setLabel(id,label);
		else {
			auto *field=static_cast<PPListBox *>(find(id));
			if (!field->isEditing()) field->updateItem(0,label);
		}
	}
	void update(ModuleEditor &doc,MEDSampleEditor &editor)
	{
		editor.refresh(doc,view);
		view.update(*this);
		repaint();
	}
};
#endif
