#ifndef TRACKER_PPUI_CLASSIC_CONTROLS_H
#define TRACKER_PPUI_CLASSIC_CONTROLS_H

#include "TrackerUI.h"
#include "ClassicGlyphs.h"
#include "MEDStaff.h"
#include "Container.h"
#include "Font.h"
#include "GraphicsAbstract.h"
#include "TrackerConfig.h"
#include "Slider.h"
#include "Screen.h"
#include "StaticText.h"
#include "PPUIConfig.h"
#include <algorithm>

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

// The separate arrow buttons belong to the layout. Use the full inner
// width for the range and preserve where the user grabbed the thumb.
class Slider final : public PPSlider
{
	enum { Thumb=8, Inset=2 };
	int grab=-1;
	int travel() const { return size.width-2*Inset-Thumb; }
	int values() const { return getMaxValue()-getMinValue()+1; }
	// MUI centres each discrete value within its share of the available
	// thumb positions, including both ends. Low-resolution ranges such
	// as the 16 colour levels therefore have a small margin at each end.
	int offset()
	{
		int step=std::max(0,std::min(values()-1,int(getCurrentValue()-getMinValue())));
		return (2*step+1)*(travel()+1)/(2*values());
	}

	pp_int32 change(int value)
	{
		if (value<getMinValue()) value=getMinValue();
		if (value>getMaxValue()) value=getMaxValue();
		if (value==getCurrentValue()) return 0;
		setCurrentValue(value);
		parentScreen->paintControl(this);
		PPEvent changed(eValueChanged);
		return eventListener->handleEvent(static_cast<PPControl *>(this),&changed);
	}

public:
	Slider(int id,PPScreen *screen,EventListenerInterface *events,const U::Item &item)
		:PPSlider(id,screen,events,PPPoint(item.x,item.y),item.width,true)
	{
		size.height=item.height;
	}
	void setLocation(const PPPoint &pos) override { PPControl::setLocation(pos); }
	void paint(PPGraphicsAbstract *g) override
	{
		if (!isVisible()) return;
		const int x=location.x,y=location.y,w=size.width,h=size.height;
		g->setRect(x,y,x+w,y+h);
		bevel(*g,location,size,false);
		const auto &ink=TrackerConfig::colorPatternEditorBackground;
		const auto &shadow=TrackerConfig::colorPatternEditorCursorLine;
		for (int j=y+1;j<y+h-1;++j)
			for (int i=x+Inset;i<x+w-Inset;++i)
				g->setPixel(i,j,((i^j)&1) ? ink : shadow);

		const int left=x+Inset+offset();
		const int height=h-2<10 ? h-2 : 10;
		g->setColor(TrackerConfig::colorThemeMain);
		g->fill(PPRect(left,y+1,left+Thumb,y+height+1));
		// Native slider thumbs are lit along the left and top edges.
		g->setColor(TrackerConfig::colorPatternEditorNote);
		g->drawHLine(left,left+Thumb-1,y+1);
		g->drawVLine(y+2,y+height+1,left);
		g->drawVLine(y+2,y+height,left+1);
		g->setColor(shadow);
		g->drawHLine(left+1,left+Thumb,y+height);
		g->drawVLine(y+1,y+height,left+Thumb-1);
		g->drawVLine(y+2,y+height,left+Thumb-2);
	}
	pp_int32 dispatchEvent(PPEvent *event) override
	{
		if (!eventListener || !isEnabled()) return 0;
		switch (event->getID()) {
		case eLMouseDown: case eRMouseDown: {
			const auto &point=*static_cast<const PPPoint *>(event->getDataPtr());
			int dx=point.x-location.x-Inset-offset();
			grab=-1;
			if (dx<0 || dx>=Thumb) return change(getCurrentValue()+(dx<0 ? -1 : 1));
			grab=dx;
			break;
		}
		case eLMouseDrag: case eRMouseDrag:
			if (grab>=0) {
				const auto &point=*static_cast<const PPPoint *>(event->getDataPtr());
				int dx=point.x-location.x-Inset-grab;
				if (dx<=0) return change(getMinValue());
				if (dx>=travel()) return change(getMaxValue());
				if (dx==offset()) return 0;
				return change(getMinValue()+(2*dx+1)*values()/(2*(travel()+1)));
			}
			break;
		case eLMouseUp: case eRMouseUp: grab=-1; break;
		default: break;
		}
		return 0;
	}
};

inline char capital(char c) { return c>='a' && c<='z' ? c-'a'+'A' : c; }

inline void caption(PPGraphicsAbstract &g,const PPString &text,PPPoint p,PPSize size,unsigned style)
{
	const int advance=style&U::Caption ? 6 : 8;
	int left=p.x+std::max(style&U::ClassicBevel ? 2 : 0,(size.width-int(text.length())*advance)/2);
	const int top=p.y+((style&U::AlignTop) ? 1 : (size.height-5)/2);
	const char *label=text;
	for (int k=0;label[k];++k,left+=advance) {
		const char ch=(style&U::ClassicCaption) && label[k]=='v' ? 'v' : capital(label[k]);
		for (int j=0;j<5;++j) {
			const auto bits=advance==6 ? ClassicGlyphs::narrowRow(ch,j) : ClassicGlyphs::captionRow(ch,j)<<9;
			for (int i=0;i<advance;++i)
				if (bits&(0x8000>>i)) g.setPixel(left+i,top+j);
		}
	}
}

// Captions and counters use the bounds supplied by the layout.
class Label final : public PPStaticText
{
	unsigned style;
	PPSize bounds;
public:
	Label(int id,PPScreen *screen,const U::Item &item)
		:PPStaticText(id,screen,nullptr,PPPoint(item.x,item.y),item.text),style(item.style),bounds(item.width,item.height) {}
	void paint(PPGraphicsAbstract *g) override
	{
		if (!isVisible()) return;
		g->setRect(location.x,location.y,location.x+bounds.width,location.y+bounds.height);
		g->setColor(PPUIConfig::getInstance()->getColor(PPUIConfig::ColorStaticText));
		if (style&U::CenterText) {
			auto *face=PPFont::getFixedFace8x8("IDC-Topaz2.0");
			if (!face || int(face->getStrWidth(getText()))>bounds.width) face=PPFont::getFont(PPFont::FONT_TINY);
			g->setFont(face);
			g->drawString(getText(),location.x+(bounds.width-int(face->getStrWidth(getText())))/2,
			              location.y+(bounds.height-int(face->getCharHeight()))/2);
		} else caption(*g,getText(),location,bounds,style);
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
		g->setColor(!isEnabled() || (row && active) ? shadow : active ? TrackerConfig::colorPatternEditorBackground : face);
		g->fill();
		if (!row) bevel(*g,location,size,false);
		g->setColor(row || active ? TrackerConfig::colorPatternEditorNote : *getTextColor());
		if (style&U::MusicIcon) {
			for (int k=0;k<4;++k)
				for (int j=0;j<7;++j)
					for (int i=0;i<10;++i)
						if (MEDScore::icon[k][j]&(512>>i))
							g->setPixel(x+(w-48)/2+12*k+i,y+(h-7)/2+j);
		} else if (const unsigned arrow=style&U::ArrowMask) {
			const auto &glyph=ClassicGlyphs::arrows[arrow/U::First-1];
			const int left=x+(w-(w<16 ? 8:12))/2,top=y+(h-6)/2;
			for (int j=0;j<6;++j)
				for (int i=0;i<12;++i)
					if (glyph[j]&(0x8000>>i)) g->setPixel(left+i,top+j);
		} else if (style&(U::Compact|U::Caption)) {
			caption(*g,getText(),location,size,style);
		} else if (getText().length()) {
			int width=getFont()->getStrWidth(getText());
			int left=x+((style&U::AlignRight) ? w-width : (w-width)/2);
			int top=y+std::max(row ? 0 : 1,(h-int(getFont()->getCharHeight()))/2);
			g->setFont(getFont());
			const char *label=getText();
			for (int i=0;label[i];++i,left+=getFont()->getCharWidth()) {
				g->drawChar(capital(label[i]),left,top);
				if (style&U::Bold) g->drawChar(capital(label[i]),left+1,top);
			}
		}
	}
};
}
#endif
