#ifndef TRACKER_PPUI_MED_FOOTER_H
#define TRACKER_PPUI_MED_FOOTER_H

#include "ClassicMeters.h"
#include "GlobalColorConfig.h"
#include "GraphicsAbstract.h"
#include "MEDPalette.h"
#include "MEDPlayLayout.h"
#include "PPUIControlPanel.h"
#include "Container.h"
#include "Screen.h"
#include <algorithm>
#include <cstdio>
#if defined(__AMIGA__) && !defined(MILKY_AMIGA_PPC)
#include <proto/exec.h>
#include <exec/memory.h>
#endif

// The history has its own paint cycle. It remains visible when a lower
// page replaces the pattern, and can decay without redrawing the page.
class PPUIMEDHistory : public PPControl
{
	using Meters=TrackerActions::ClassicMeters;
	const Meters &meters;
public:
	PPUIMEDHistory(int id,PPScreen *screen,PPPoint pos,PPSize size,const Meters &values)
		:PPControl(id,screen,nullptr,pos,size),meters(values) {}
	bool isActive() const override { return false; }
	void paint(PPGraphicsAbstract *graphics) override
	{
		if (!isVisible()) return;
		auto &g=*graphics;
		const int x=location.x,top=location.y,bottom=top+40;
		g.setRect(x,top,x+size.width,top+size.height);
		PPColor pens[8];
		GlobalColorConfig::getInstance()->getMEDPens(pens);
		auto fill=[&](int left,int right,int y,int h) { g.fill(PPRect(x+left,y,x+right,y+h)); };
		g.setColor(pens[MEDPalette::Face]);
		fill(0,640,top,48);
		g.setColor(GlobalColorConfig::getInstance()->getColor(GlobalColorConfig::ColorForegroundText));
		for (int edge:{14,264,278,624}) fill(edge,edge+2,top+8,33);
		for (int t=top+8;t<bottom;t+=4) {
			fill(8,14,t,1); fill(264,280,t,1); fill(626,632,t,1);
		}
		fill(14,266,bottom,1);
		fill(278,626,bottom,1);
		for (int i=16;i<620;i+=8) {
			if (i==264 || i==272) continue;
			fill(i,i+1,bottom+1,i>=280 && (i-280)%96==0?5:3);
			fill(i+7,i+8,bottom+1,3);
		}
		auto bank=[&](int left,const unsigned char *levels,int n) {
			for (int i=0;i<n;++i) if (levels[i]) {
				for (int j=0;j<8;++j) {
					g.setColor(pens[4+std::min(j,7-j)]);
					fill(left+8*i+j,left+8*i+j+1,bottom-levels[i],levels[i]);
				}
			}
		};
		bank(16,meters.instruments,Meters::Instruments);
		bank(280,meters.pitches,Meters::Pitches);
	}
};

class PPUIMEDFooter : public PPUIControlPanel
{
	PPContainer *strip;
	PPUIMEDHistory *history;
	const TrackerActions::ClassicMeters &meters;
	int base;
public:
	PPUIMEDFooter(PPScreen *s,int id,const PPColor *theme,const TrackerActions::ClassicMeters &levels)
		:PPUIControlPanel(s,nullptr,id,theme),meters(levels),base(id)
	{
		MEDPALScreen::buildFooter(*this);
		strip->show(false);
	}
	void create(const Item &item) override
	{
		auto field=item;
		if (field.kind==Panel) {
			field.height+=MEDPALScreen::region(MEDPALScreen::Meters).height;
			field.style|=ClassicBevel;
			PPUIControlPanel::create(field);
			strip=panel;
		} else if (field.kind==Scopes) {
			history=new PPUIMEDHistory(base+field.id,screen,PPPoint(field.x,field.y),
			                          PPSize(field.width,field.height),meters);
			strip->addControl(history);
		} else {
			field.style|=CenterText;
			PPUIControlPanel::create(field);
		}
	}
	int height() const { return strip->isVisible() ? strip->getSize().height : 0; }
	int layout(bool active,int top,int available)
	{
		const int h=strip->getSize().height;
		const bool visible=active && available>=MEDPALScreen::region(MEDPALScreen::Body).height+h;
		if (visible) {
			const int dy=top+available-h-strip->getLocation().y;
			if (dy) strip->move(PPPoint(0,dy));
		}
		if (visible!=strip->isVisible()) strip->show(visible);
		return available-height();
	}
	void repaint(bool all)
	{
		if (all) paintExposed(strip);
		else paintExposed(history);
	}
	void update(const char *title,const char *notice,bool editing,int tracks)
	{
		using namespace TrackerActions;
		char text[64];
#if defined(__AMIGA__) && !defined(MILKY_AMIGA_PPC)
		std::snprintf(text,sizeof(text),"Mem %lu/%lu",(unsigned long)AvailMem(MEMF_CHIP),(unsigned long)AvailMem(MEMF_FAST));
#else
		std::snprintf(text,sizeof(text),"%d tracks",tracks);
#endif
		setLabel(MemoryValue,text);
		setLabel(StatusText,notice ? notice : "");
		setLabel(SongTitleValue,title);
		setLabel(ModeText,editing ? "EDT" : "NRM");
		repaint(true);
	}
};
#endif
