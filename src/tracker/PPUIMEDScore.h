#ifndef TRACKER_PPUI_MED_SCORE_H
#define TRACKER_PPUI_MED_SCORE_H

#include "MEDStaff.h"
#include "PPUIMEDBody.h"
#include "PPUIClassicControls.h"
#include "MEDPlayLayout.h"
#include "Button.h"
#include "Container.h"
#include "Font.h"
#include "GraphicsAbstract.h"
#include "ListBox.h"
#include "Screen.h"

class PPUIMEDScore : public PPUIMEDBody
{
public:
	struct Palette {
		const PPColor &theme,&paper,&ink,&cursor;
	};
private:
	struct Symbols {
		MEDScore::SymbolBits bits={},ghost={};
		Symbols()
		{
			MEDScore::makeSymbols(bits);
			MEDScore::makeGhostSymbols(ghost,bits);
		}
		void draw(PPGraphicsAbstract &g,int x,int y,int index,bool shaded) const
		{
			const auto &strike=shaded ? ghost : bits;
			for (int j=0;j<14;++j)
				for (int i=0;i<MEDScore::symbolWidth(index);++i)
					if (strike[j][index]&(0x8000>>i)) g.setPixel(x+i,y+j);
		}
	};
	static const Symbols &symbols() { static const Symbols s; return s; }
public:
	class StaffView : public PPControl {
		bool dialog,compact;
	public:
		Palette palette;
		MEDScore::Settings settings={};
		MEDScore::Bar bar={};
		int row=-1;
		StaffView(int id,PPScreen *screen,EventListenerInterface *owner,PPPoint pos,PPSize size,Palette colors,bool standard=false,bool small=false)
			:PPControl(id,screen,owner,pos,size),dialog(standard),compact(small),palette(colors) {}
		pp_int32 dispatchEvent(PPEvent *event) override
		{
			if (event->getID()!=(dialog ? eLMouseUp : eLMouseDown)) return 0;
			const auto &p=*static_cast<const PPPoint *>(event->getDataPtr());
			const MEDScore::Window view={settings.notation.rows(),row,compact};
			int point=dialog ? view.point(p.x-location.x,p.y-location.y) : (p.x-location.x)+((p.y-location.y+77)<<10);
			PPEvent click(eCommand,&point,sizeof(point));
			return eventListener->handleEvent(this,&click);
		}
		void paint(PPGraphicsAbstract *g) override
		{
			if (!isVisible() || row<0) return;
			const int x=location.x,y=location.y-77;
			const int rows=settings.notation.rows();
			const MEDScore::Window view={rows,row,compact};
			const int cursor=x+(dialog ? view.cursor() : (rows==12 ? 144 : 112)+32*(row%rows));
			g->setRect(x,y+77,x+size.width,y+153);
			g->setColor(palette.paper);
			g->fill();
			g->setColor(palette.cursor);
			g->fill(PPRect(cursor,y+77,cursor+32,y+152));
			bool shaded=false;
			auto line=[&](int a,int b,int c,int d) {
				if (!shaded) g->drawLine(x+a,y+b,x+c,y+d);
				else for (int i=a;i<=c;i+=2) g->setPixel(x+i,y+b);
			};
			auto type=[&](MEDScore::Face face,int a,int b,const char *label) {
				if (face==MEDScore::Symbol) symbols().draw(*g,x+a,y+b-13,*label-'A',shaded);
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
			g->setColor(palette.ink);
			auto ghost=[&](bool on) { shaded=on; };
			MEDScore::drawBar(settings,bar,line,type,fill,ghost,dialog ? &view : nullptr);
		}
	};
private:
	StaffView *staff=nullptr;
	PPListBox *entries[3]={};
	Palette palette;
public:
	PPUIMEDScore(PPScreen *s,EventListenerInterface *listener,int id,PPControl *grid,Palette colors)
		:PPUIMEDBody(s,listener,id,grid,&colors.theme,TrackerActions::NotationPage),palette(colors)
	{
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
		} else {
			// Both duration banks share one ink frame around all five buttons.
			const bool bank=item.id==ScoreNotes || item.id==ScoreRests;
			if (bank) moved.style=ClassicBevel;
			PPUIControlPanel::create(moved);
			if (item.id>=ScoreValue && item.id<=ScoreValueLast) {
				auto *button=static_cast<PPButton *>(find(item.id));
				button->setColor(palette.paper);
				button->setTextColor(palette.ink);
			}
			if (item.kind==Panel) {
				if (bank) panel->setColor(palette.ink);
				buildMEDPageLayout(*this,Action(item.id));
				endPanel();
			}
		}
	}
	void setLabel(int id,const char *label) override
	{
		using namespace TrackerActions;
		if (id<ScoreTranspose || id>ScoreEnd) return PPUIControlPanel::setLabel(id,label);
		auto &entry=entries[id-ScoreTranspose];
		if (!entry) entry=static_cast<PPListBox *>(find(id));
		if (!entry->isEditing()) entry->updateItem(0,label);
	}
	bool editing() const {
		for (auto *entry:entries) if (entry && entry->isEditing()) return true;
		return false;
	}
	const MEDScore::Bar &bar() const { return staff->bar; }
	void update(const MEDScore::Settings &settings,const TXMPattern &pattern,int tracks,const XModule &module,
	            int instrument,int row,bool force)
	{
		MEDScore::Bar next;
		MEDScore::read(next,settings,pattern,row,tracks,module);
		if (!force && staff->row==row && !std::memcmp(&next,&staff->bar,sizeof(next))) return;
		staff->bar=next;
		staff->settings=settings;
		staff->row=row;
		MEDScore::update(*this,settings,next,instrument,row,force,true);
		repaint();
	}
};
#endif
