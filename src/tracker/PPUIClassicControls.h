#ifndef TRACKER_PPUI_CLASSIC_CONTROLS_H
#define TRACKER_PPUI_CLASSIC_CONTROLS_H

#include "TrackerUI.h"
#include "ClassicGlyphs.h"
#include "Container.h"
#include "Font.h"
#include "GraphicsAbstract.h"
#include "TrackerConfig.h"

// Keep PPUI hit testing, capture, repeat and event dispatch. Its standard
// bevel extends outside the hit rectangle, while the MED controls share
// edges and the five order rows have no individual bevels.
namespace PPUIClassic
{
using U=TrackerUI;

inline void bevel(PPGraphicsAbstract &g,PPPoint p,PPSize size,bool inset)
{
	const auto &light=TrackerConfig::colorPatternEditorNote;
	const auto &shadow=TrackerConfig::colorPatternEditorCursorLine;
	const int x=p.x,y=p.y,right=x+size.width,bottom=y+size.height;
	g.setColor(inset ? shadow : light);
	g.drawHLine(x+1,right,y);
	g.drawVLine(y+1,bottom,right-1);
	g.drawVLine(y+1,bottom-1,right-2);
	g.setColor(inset ? light : shadow);
	g.drawHLine(x,right-1,bottom-1);
	g.drawVLine(y,bottom-1,x);
	g.drawVLine(y+1,bottom-1,x+1);
}

class Panel final : public PPContainer
{
	unsigned style;
public:
	Panel(int id,PPScreen *screen,EventListenerInterface *events,const U::Item &item)
		:PPContainer(id,screen,events,PPPoint(item.x,item.y),PPSize(item.width,item.height),false),style(item.style) {}
	void paint(PPGraphicsAbstract *g) override
	{
		if (!isVisible()) return;
		g->setRect(location.x,location.y,location.x+size.width,location.y+size.height);
		g->setColor(getColor());
		g->fill();
		if (style&(U::RaisedFrame|U::InsetFrame)) bevel(*g,location,size,style&U::InsetFrame);
		paintControls(g);
	}
};

class Button final : public PPButton
{
	unsigned style;
public:
	Button(int id,PPScreen *screen,EventListenerInterface *events,const U::Item &item)
		:PPButton(id,screen,events,PPPoint(item.x,item.y),PPSize(item.width,item.height),false),style(item.style) {}

	void paint(PPGraphicsAbstract *g) override
	{
		if (!isVisible()) return;
		const bool row=style&U::Flat;
		const bool active=row ? (style&U::Selected)!=0 : isPressed();
		const int x=location.x,y=location.y,w=size.width,h=size.height;
		g->setRect(x,y,x+w,y+h);
		const auto &shadow=TrackerConfig::colorPatternEditorCursorLine;
		const auto &face=row ? TrackerConfig::colorThemeMain : *getColor();
		g->setColor(!isEnabled() || (row && active) ? shadow : active ? *getTextColor() : face);
		g->fill();
		if (!row) bevel(*g,location,size,false);
		g->setColor(row ? TrackerConfig::colorPatternEditorNote : active ? *getColor() : *getTextColor());
		if (const unsigned arrow=style&U::ArrowMask) {
			const auto &glyph=ClassicGlyphs::arrows[arrow/U::First-1];
			const int left=x+(w-(arrow>=U::Left ? 8:12))/2,top=y+(h-6)/2;
			for (int j=0;j<6;++j)
				for (int i=0;i<12;++i)
					if (glyph[j]&(0x8000>>i)) g->setPixel(left+i,top+j);
		} else if (style&U::ClassicCaption) {
			const char *label=getText();
			const int left=x+(w-int(getText().length())*8)/2,top=y+(h-5)/2;
			for (int k=0;label[k];++k) {
				// PPButton folds its labels to lowercase. The final v
				// represents the insertion arrow in the compact font.
				char ch=label[k];
				if (ch>='a' && ch<='z' && ch!='v') ch-='a'-'A';
				for (int j=0;j<5;++j) {
					const auto bits=ClassicGlyphs::captionRow(ch,j);
					for (int i=0;i<7;++i)
						if (bits&(64>>i)) g->setPixel(left+k*8+i,top+j);
				}
			}
		} else if (getText().length()) {
			int width=getFont()->getStrWidth(getText());
			int left=x+((style&U::AlignRight) ? w-width : (w-width)/2);
			int top=y+(h-int(getFont()->getCharHeight()))/2;
			g->setFont(getFont());
			g->drawString(getText(),left,top);
			if (style&U::Bold) g->drawString(getText(),left+1,top);
		}
	}
};
}
#endif
