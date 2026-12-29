#ifndef TRACKER_PPUI_MED_SYNTH_H
#define TRACKER_PPUI_MED_SYNTH_H

#include "MEDLiveSynth.h"
#include "MEDPlayLayout.h"
#include "PPUIMEDBody.h"
#include "PPUIClassicControls.h"
#include "Font.h"
#include "GraphicsAbstract.h"
#include "ListBox.h"
#include <vector>

class PPUIMEDSynth : public PPUIMEDBody
{
public:
	struct Palette { const PPColor &theme,&paper,&ink,&cursor,&signal; };
private:
	class TableCell final : public PPUIClassic::Button {
		const SynthView &view;
		const PPColor &cursorColor;
		int cell;
	public:
		TableCell(int base,PPScreen *screen,EventListenerInterface *owner,const Item &item,
		          const SynthView &view,const PPColor &cursorColor)
			:PPUIClassic::Button(base+item.id,screen,owner,item),view(view),cursorColor(cursorColor),
			 cell(item.id-TrackerActions::SynthCell)
		{
			// The address columns fit the exact glyph width with no padding.
			setAutoSizeFont(false);
			if (auto *font=PPFont::getFixedFace8x8("IDC-Topaz2.0")) setFont(font);
		}
		void paint(PPGraphicsAbstract *g) override
		{
			if (!isVisible()) return;
			PPUIClassic::Button::paint(g);
			view.cursor(cell,[&](int x,int y,int right,int bottom) {
				g->setColor(cursorColor);
				if (x==right) g->drawVLine(location.y+y,location.y+bottom+1,location.x+x);
				else g->drawHLine(location.x+x,location.x+right+1,location.y+y);
			});
		}
	};

public:
	class WaveView : public PPControl {
		const SynthView &view;
		int fixedSide;
		Palette colors;
	public:
		WaveView(int id,PPScreen *screen,EventListenerInterface *owner,PPPoint pos,const SynthView &s,int side,Palette p)
			:PPControl(id,screen,owner,pos,PPSize(256,64)),view(s),fixedSide(side),colors(p) {}
		pp_int32 dispatchEvent(PPEvent *event) override
		{
			if (event->getID()!=eLMouseDown && event->getID()!=eLMouseDrag) return 0;
			const auto &p=*static_cast<const PPPoint *>(event->getDataPtr());
			int x=p.x-location.x,y=p.y-location.y;
			int point=SynthView::wavePoint(x,y);
			if (point<0) return 0;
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
			const int side=fixedSide<0 ? int(view.right) : fixedSide;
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

private:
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
				Item cell={Button,id,moved.x+2,moved.y+1+8*i,moved.width-4,8,"",Flat};
				if (i==2) cell.style|=Selected;
				auto *control=new TableCell(base,screen,owner,cell,view,palette.signal);
				panel->addControl(control);
				live.push_back(control);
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
