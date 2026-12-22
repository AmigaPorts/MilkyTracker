#ifndef TRACKER_PPUI_MED_SYNTH_H
#define TRACKER_PPUI_MED_SYNTH_H

#include "MEDLiveSynth.h"
#include "MEDPlayLayout.h"
#include "PPUIMEDBody.h"
#include "Button.h"
#include "Font.h"
#include "GraphicsAbstract.h"
#include "ListBox.h"
#include <vector>

class PPUIMEDSynth : public PPUIMEDBody
{
public:
	struct Palette { const PPColor &theme,&paper,&ink,&cursor,&signal; };
private:
	class WaveView : public PPControl {
		const SynthView &view;
		int side;
		Palette colors;
	public:
		WaveView(int id,PPScreen *screen,EventListenerInterface *owner,PPPoint pos,const SynthView &s,int side,Palette p)
			:PPControl(id,screen,owner,pos,PPSize(256,64)),view(s),side(side),colors(p) {}
		pp_int32 dispatchEvent(PPEvent *event) override
		{
			if (event->getID()!=eLMouseDown && event->getID()!=eLMouseDrag) return 0;
			const auto &p=*static_cast<const PPPoint *>(event->getDataPtr());
			int x=p.x-location.x,y=p.y-location.y;
			if (x<0 || x>=256 || y<0 || y>=64) return 0;
			int point=x/2+(y<<8);
			PPEvent click(eCommand,&point,sizeof(point));
			return eventListener->handleEvent(this,&click);
		}
		void paint(PPGraphicsAbstract *g) override
		{
			if (!isVisible()) return;
			const int x=location.x,y=location.y;
			g->setRect(x,y,x+256,y+64);
			g->setColor(colors.paper);
			g->fill();
			const MEDWave &w=view.waves[side];
			g->setColor(colors.ink);
			if (!side && !w.size) {
				g->setFont(PPFont::getFont(PPFont::FONT_SYSTEM));
				g->drawString(view.hybrid && !view.index ? "HYBRID PCM" : "NEEDS 2-128 BYTE LOOP",x+40,y+28);
				return;
			}
			if (view.count && side==int(view.right) && (view.start || view.end<w.size-1)) {
				g->setColor(colors.cursor);
				g->fill(PPRect(x+2*view.start,y,x+2*view.end+2,y+64));
				g->setColor(colors.ink);
			}
			auto point=[&](int i,int j) {
				g->setPixel(x+2*i,y+j);
				g->setPixel(x+2*i+1,y+j);
			};
			SynthView::grid(side,point);
			if (!view.count && !side) return;
			g->setColor(colors.signal);
			for (int i=0;i<w.size;++i) point(i,31-(w.points[i]>>2));
			if (w.size<128) g->drawLine(x+2*w.size,y,x+2*w.size,y+63);
		}
	};

	Palette palette;
	SynthView view={};
	PPControl *empty;
	std::vector<PPControl *> live;
	std::vector<PPListBox *> fields;

public:
	PPUIMEDSynth(PPScreen *s,EventListenerInterface *listener,int id,PPControl *grid,Palette colors)
		:PPUIMEDBody(s,listener,id,grid,&colors.theme,TrackerActions::LiveSynthPage),palette(colors)
	{
		using namespace TrackerActions;
		buildMEDSynthLayout(*this);
		PPUIControlPanel::create({Panel,SynthEditorPanel,dx+14,dy+79,256,64,"",0});
		empty=panel;
		buildMEDSynthEmpty(*this);
		endPanel();
		endPanel();
	}
	void create(const Item &item) override
	{
		using namespace TrackerActions;
		auto moved=item;
		moved.x+=dx;
		moved.y+=dy;
		if (item.kind==List) {
			for (int i=0;i<6;++i) {
				const int id=item.id+i;
				PPUIControlPanel::create({Button,id,moved.x+2,moved.y+1+8*i,moved.width-4,8,"",Flat|Compact});
				live.push_back(find(id));
			}
			return;
		}
		if (item.kind==Waveform) {
			panel->addControl(new WaveView(base+item.id,screen,owner,PPPoint(moved.x+2,moved.y+1),
			                             view,item.id==WaveDrawRight,palette));
		} else {
			if (item.kind==Label) moved.style|=Compact;
			PPUIControlPanel::create(moved);
			if (item.kind==Entry) {
				auto *field=static_cast<PPListBox *>(find(item.id));
				field->setMaxEditSize(item.style&RaisedFrame ? 4 : 3);
				fields.push_back(field);
			}
		}
		if (item.id>=SynthRow && item.id<=WaveDrawRight) live.push_back(find(item.id));
	}
	bool editing() const
	{
		for (auto *field:fields) if (field->isEditing()) return true;
		return false;
	}
	void setLabel(int id,const char *label) override
	{
		using namespace TrackerActions;
		if (id==WaveIndex || id==WaveLength) {
			auto *field=static_cast<PPListBox *>(find(id));
			if (!field->isEditing()) field->updateItem(0,label);
		} else if (id==SynthVolSpeed || id==SynthWaveSpeed || id>=SynthCell) setButtonText(id,label);
		else PPUIControlPanel::setLabel(id,label);
	}
	void update(const SynthView &s)
	{
		using namespace TrackerActions;
		view=s;
		for (auto *control:live) control->enable(s.count!=0);
		find(WaveDraw)->show(s.count!=0);
		empty->show(!s.count);
		s.update(*this);
		repaint();
	}
};
#endif
