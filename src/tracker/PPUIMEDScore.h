#ifndef TRACKER_PPUI_MED_SCORE_H
#define TRACKER_PPUI_MED_SCORE_H

#include "MEDStaff.h"
#include "PPUIControlPanel.h"
#include "MEDPlayLayout.h"
#include "Button.h"
#include "Container.h"
#include "Font.h"
#include "GraphicsAbstract.h"
#include "ListBox.h"
#include "Screen.h"

class PPUIMEDScore : public PPUIControlPanel
{
public:
	struct Palette {
		const PPColor &theme,&paper,&ink,&cursor;
	};
private:
	struct Symbols {
		unsigned short bits[14][11]={};
		Symbols() { MEDScore::makeSymbols(bits); }
		void draw(PPGraphicsAbstract &g,int x,int y,int index) const
		{
			for (int j=0;j<14;++j)
				for (int i=0;i<15;++i)
					if (bits[j][index]&(0x8000>>i)) g.setPixel(x+i,y+j);
		}
	};
	static const Symbols &symbols() { static const Symbols s; return s; }
	class Duration : public PPButton {
		int index;
	public:
		Duration(int id,PPScreen *screen,EventListenerInterface *owner,PPPoint pos,PPSize size,int index)
			:PPButton(id,screen,owner,pos,size,false),index(index) {}
		void paint(PPGraphicsAbstract *g) override
		{
			if (!isVisible()) return;
			PPButton::paint(g);
			g->setRect(location.x,location.y,location.x+size.width,location.y+size.height);
			g->setColor(isPressed() ? PPColor(255,255,255) : PPColor(0,0,0));
			symbols().draw(*g,location.x+1,location.y+1,index);
		}
	};
	class StaffView : public PPControl {
	public:
		Palette palette;
		MEDScore::Settings settings={};
		MEDScore::Bar bar={};
		int row=-1;
		StaffView(int id,PPScreen *screen,EventListenerInterface *owner,PPPoint pos,PPSize size,Palette colors)
			:PPControl(id,screen,owner,pos,size),palette(colors) {}
		pp_int32 dispatchEvent(PPEvent *event) override
		{
			if (event->getID()!=eLMouseDown) return 0;
			const auto &p=*static_cast<const PPPoint *>(event->getDataPtr());
			int point=(p.x-location.x)+((p.y-location.y+77)<<10);
			PPEvent click(eCommand,&point,sizeof(point));
			return eventListener->handleEvent(this,&click);
		}
		void paint(PPGraphicsAbstract *g) override
		{
			if (!isVisible() || row<0) return;
			const int x=location.x,y=location.y-77;
			const int rows=settings.notation.rows();
			const int cursor=x+(rows==12 ? 144 : 112)+32*(row%rows);
			g->setRect(x,y+77,x+640,y+153);
			g->setColor(palette.paper);
			g->fill();
			g->setColor(palette.cursor);
			g->fill(PPRect(cursor,y+77,cursor+32,y+152));
			auto line=[&](int a,int b,int c,int d) { g->drawLine(x+a,y+b,x+c,y+d); };
			auto type=[&](MEDScore::Face face,int a,int b,const char *label) {
				if (face==MEDScore::Symbol) symbols().draw(*g,x+a,y+b-13,*label-'A');
				else if (face==MEDScore::Music) {
					for (int j=0;j<7;++j)
						for (int i=0;i<10;++i)
							if (MEDScore::icon[*label-'A'][j]&(512>>i)) g->setPixel(x+a+i,y+b+j-6);
				} else {
					g->setFont(PPFont::getFont(PPFont::FONT_SYSTEM));
					g->drawString(label,x+a,y+b-6);
				}
			};
			auto fill=[&](int a,int b,int c,int d) { g->fill(PPRect(x+a,y+b,x+c+1,y+d+1)); };
			auto ink=[&](bool ghost) {
				g->setColor(ghost ? palette.theme : palette.ink);
			};
			ink(false);
			MEDScore::drawBar(settings,bar,line,type,fill,ink);
		}
	};
	StaffView *staff=nullptr;
	PPContainer *body=nullptr;
	PPListBox *transpose=nullptr;
	EventListenerInterface *owner;
	Palette palette;
	int base,dx,dy;
public:
	PPUIMEDScore(PPScreen *s,EventListenerInterface *listener,int id,PPControl *grid,Palette colors)
		:PPUIControlPanel(s,listener,id,&colors.theme),owner(listener),palette(colors),base(id)
	{
		const auto pos=grid->getLocation();
		const auto size=grid->getSize();
		dx=pos.x+(size.width-640)/2;
		dy=pos.y-77;
		PPUIControlPanel::create({Panel,TrackerActions::NotationPage,dx,pos.y,640,size.height,"",0});
		body=panel;
		buildMEDPageLayout(*this,TrackerActions::NotationPage);
		endPanel();
	}
	void create(const Item &item) override
	{
		using namespace TrackerActions;
		auto moved=item;
		moved.x+=dx;
		moved.y+=dy;
		const PPPoint pos(moved.x,moved.y);
		const PPSize size(item.width,item.height);
		if (item.kind==Staff) {
			staff=new StaffView(base+item.id,screen,owner,pos,size,palette);
			panel->addControl(staff);
		} else if (item.id>=ScoreValue && item.id<=ScoreValueLast) {
			panel->addControl(new Duration(base+item.id,screen,owner,pos,size,item.id-ScoreValue));
		} else if (item.kind==Button && item.id==None) {
			auto *button=new PPButton(PP_DEFAULT_ID,screen,nullptr,pos,size);
			button->setFont(PPFont::getFont(PPFont::FONT_TINY));
			button->setText(item.text);
			button->enable(false);
			panel->addControl(button);
		} else {
			if (item.kind==Label) moved.style|=Compact;
			PPUIControlPanel::create(moved);
			if (item.kind==Panel) {
				buildMEDPageLayout(*this,Action(item.id));
				endPanel();
			}
		}
	}
	void setLabel(int id,const char *label) override
	{
		if (id!=TrackerActions::ScoreTranspose) return PPUIControlPanel::setLabel(id,label);
		if (!transpose) transpose=static_cast<PPListBox *>(find(id));
		if (!editing()) transpose->updateItem(0,label);
	}
	bool editing() const { return transpose && transpose->isEditing(); }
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
	const MEDScore::Bar &bar() const { return staff->bar; }
	void update(const MEDScore::Settings &settings,const TXMPattern &pattern,int tracks,int offset,
	            int instrument,int row,bool force)
	{
		MEDScore::Bar next;
		MEDScore::read(next,settings,pattern,row,tracks,offset);
		if (!force && staff->row==row && !std::memcmp(&next,&staff->bar,sizeof(next))) return;
		staff->bar=next;
		staff->settings=settings;
		staff->row=row;
		MEDScore::update(*this,settings,next,instrument,row,force,true);
		if (!screen->getModalControl()) screen->paintControl(body);
	}
};
#endif
