#ifndef TRACKER_PPUI_CLASSIC_CONTROLS_H
#define TRACKER_PPUI_CLASSIC_CONTROLS_H

#include "TrackerUI.h"
#include "MEDPlayLayout.h"
#include "ClassicGlyphs.h"
#include "ClassicGrid.h"
#include "MEDScoreSymbols.h"
#include "Container.h"
#include "Font.h"
#include "GraphicsAbstract.h"
#include "TrackerConfig.h"
#include "Slider.h"
#include "Screen.h"
#include "StaticText.h"
#include "ListBox.h"
#include "VirtualKeys.h"
#include "PPUIConfig.h"
#include <algorithm>
#include <cstring>

// Keep PPUI hit testing, capture, repeat and event dispatch. Its standard
// bevel extends outside the hit rectangle, while the MED controls share
// edges and the five order rows have no individual bevels.
namespace PPUIClassic
{
using U=TrackerUI;

inline void bevel(PPGraphicsAbstract &g,PPPoint p,PPSize size,bool inset,bool squareCorner=false)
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
	g.drawVLine(y+(squareCorner ? 0 : 1),bottom-1,x+1);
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
		// The native thumb is clipped to the rail on short sliders.
		g->setRect(x+Inset,y+1,x+w-Inset,y+h-1);
		const int height=10;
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

inline void transposeCaption(PPGraphicsAbstract &g,const PPString &text,PPPoint p,PPSize size,unsigned style)
{
	using namespace ClassicGlyphs::Transpose;
	const Face face=style&U::Caption ? Letters : style&U::Compact ? Compact : Symbols;
	const int height=face==Symbols ? 7 : 5;
	const char *label=text;
	// PPButton stores lowercase strings. Lowercase v is the down arrow
	// only at the end of the semitone and octave controls.
	auto letter=[&](int i) {
		return face==Symbols && label[i]=='v' ? 'v' : capital(label[i]);
	};
	int length=0;
	for (int i=0;label[i];++i) length+=advance(face,letter(i));
	int left=p.x+((style&U::ClassicBevel) ? std::max(2,(size.width-length)/2) : 0);
	const int top=p.y+(size.height-height)/2;
	for (int i=0;label[i];++i) {
		const char c=letter(i);
		const int w=width(face,c);
		for (int j=0;j<height;++j) {
			const auto ink=row(face,c,j);
			for (int k=0;k<w;++k) if (ink&(0x8000>>k)) g.setPixel(left+k,top+j);
		}
		left+=advance(face,c);
	}
}

inline void caption(PPGraphicsAbstract &g,const PPString &text,PPPoint p,PPSize size,unsigned style)
{
	if (style&U::TransposeFont) return transposeCaption(g,text,p,size,style);
	const bool button=style&U::ClassicBevel;
	const bool proportional=style&U::Proportional;
	const bool vertical=style&U::Vertical;
	const bool figures=style&U::NarrowFigures;
	auto spacing=[&](char c) {
		if (figures) return ClassicGlyphs::figureWidth(c-'0');
		if (style&U::SpacedCaption) return ClassicGlyphs::spacedAdvance(c);
		return ClassicGlyphs::panelAdvance(c,style&U::Compact);
	};
	const int advance=(style&U::Tiny) ? 5 : style&U::Caption ? 6 : 8;
	const char *label=text;
	if (button && std::strchr(label,'\n')) {
		int lines=1;
		for (const char *c=label;*c;++c) lines+=*c=='\n';
		int top=p.y+(size.height-5*lines)/2;
		while (*label) {
			const auto count=std::strcspn(label,"\n");
			int left=p.x+(size.width-int(count)*advance)/2;
			for (unsigned i=0;i<count;++i,left+=advance)
				for (int j=0;j<5;++j) {
					const int bits=ClassicGlyphs::captionRow(capital(label[i]),j);
					for (int k=0;k<7;++k) if (bits&(64>>k)) g.setPixel(left+k,top+j);
				}
			top+=5;
			label+=count;
			if (*label) ++label;
		}
		return;
	}
	int width=0;
	for (int k=0;label[k];++k)
		width+=proportional ? spacing(capital(label[k])) : advance;
	// Wider bank numbers need the tighter strike. Proportional labels
	// are left aligned, and their final two pixels are trailing space.
	if (proportional && !button && width>size.width+2) style|=U::Compact;
	if (vertical) width=advance;
	// Narrow modifier labels advance five pixels with a six-pixel strike.
	if (style&U::Tiny) ++width;
	int left=p.x+(proportional && !button ? 0 : std::max(button ? 2 : 0,(size.width-width)/2));
	int top=p.y+((style&U::AlignTop) ? 1 : (size.height-(vertical ? 5*int(text.length()) : 5))/2);
	for (int k=0;label[k];++k) {
		const char ch=(style&U::ClassicCaption) && label[k]=='v' ? 'v' : capital(label[k]);
		const int ink=figures ? spacing(ch) : proportional ? ClassicGlyphs::panelWidth(ch) : advance;
		for (int j=0;j<5;++j) {
			const auto bits=figures ? ClassicGlyphs::figureRow(ch-'0',j) :
			                (style&(U::SpacedCaption|U::Caption)) && proportional && ch=='G' && !j ? 30<<10 :
			                proportional ? ClassicGlyphs::panelRow(ch,j) :
			                advance<=6 ? ClassicGlyphs::narrowRow(ch,j) : ClassicGlyphs::captionRow(ch,j)<<9;
			for (int i=0;i<ink;++i)
				if (bits&(0x8000>>i)) g.setPixel(left+i,top+j);
		}
		if (vertical) top+=5;
		else left+=proportional ? spacing(ch) : advance;
	}
}

inline void paintBitmap(PPGraphicsAbstract &g,const U::Bitmap &bitmap,PPPoint p,PPSize size)
{
	const int left=p.x+(size.width-bitmap.width)/2,top=p.y+(size.height-bitmap.height)/2;
	for (int y=0;y<bitmap.height;++y) {
		for (int x=0;x<bitmap.width;) {
			if (!bitmap.pixel(x,y)) { ++x; continue; }
			const int start=x;
			while (++x<bitmap.width && bitmap.pixel(x,y)) {}
			g.drawHLine(left+start,left+x,top+y);
		}
	}
}

// Captions and counters use the bounds supplied by the layout.
class Label final : public PPStaticText
{
	unsigned style;
	PPSize bounds;
	const U::Bitmap *bitmap;
	bool squareCorner;
public:
	Label(int id,PPScreen *screen,const U::Item &item)
		:PPStaticText(id,screen,nullptr,PPPoint(item.x,item.y),item.text),style(item.style),
		 bounds(item.width,item.height),bitmap(item.bitmap),squareCorner(item.id==TrackerActions::InstrumentNumber) {}
	// PPStaticText measures its default font even when the caption is
	// narrower. Decorative labels must never intercept adjacent gadgets.
	bool isActive() const override { return false; }
	void paint(PPGraphicsAbstract *g) override
	{
		if (!isVisible()) return;
		g->setRect(location.x,location.y,location.x+bounds.width,location.y+bounds.height);
		if (style&(U::RaisedFrame|U::InsetFrame)) bevel(*g,location,bounds,style&U::InsetFrame,squareCorner);
		g->setColor(PPUIConfig::getInstance()->getColor(PPUIConfig::ColorStaticText));
		if (bitmap) paintBitmap(*g,*bitmap,location,bounds);
		else if (style&U::CenterText) {
			auto *face=PPFont::getFixedFace8x8("IDC-Topaz2.0");
			if (!face || int(face->getStrWidth(getText()))>bounds.width) face=PPFont::getFont(PPFont::FONT_TINY);
			g->setFont(face);
			g->drawString(getText(),location.x+(bounds.width-int(face->getStrWidth(getText())))/2,
			              location.y+((style&U::RaisedFrame) ? 1 : (bounds.height-int(face->getCharHeight()))/2));
		} else caption(*g,getText(),location,bounds,style);
	}
};

// Keep the normal editable field and its caret while typing.
class Entry final : public PPListBox
{
	MEDNumberField field;
	bool inset,numeric,signedNumber,fileName,narrow;
public:
	Entry(int id,PPScreen *screen,EventListenerInterface *events,const U::Item &item)
		:PPListBox(id,screen,events,PPPoint(item.x,item.y),PPSize(item.width,item.height),true,true,false),
		 field(item),inset(item.style&U::InsetFrame),numeric(false),
		 signedNumber(item.id==TrackerActions::SamplePitch || item.id==TrackerActions::SampleFine ||
		              item.id==TrackerActions::ScoreTranspose),
		 fileName(item.id==TrackerActions::AcceptFile),narrow(item.style&U::NarrowFigures)
	{
		switch (item.id) {
		case TrackerActions::Directory: setMaxEditSize(MEDFileView::DirectorySize-1); break;
		case TrackerActions::AcceptFile: setMaxEditSize(MEDFileView::FileSize-1); break;
		case TrackerActions::InstrumentName: setMaxEditSize(MEDInstrumentView::NameLength); break;
		case TrackerActions::SetAnnotation: setMaxEditSize(MEDTransposeView::AnnotationLength); break;
		default: numeric=true; setMaxEditSize(field.digits); break;
		}
	}
	pp_int32 dispatchEvent(PPEvent *event) override
	{
		if (numeric && isEditing() && event->getID()==eKeyChar && event->getDataSize()) {
			const auto code=event->getDataSize()==1 ? *static_cast<const pp_uint8 *>(event->getDataPtr()) :
			                *static_cast<const pp_uint16 *>(event->getDataPtr());
			if (code<'0' || code>'9') {
				if (!signedNumber || code!='-' || getEditColumn()!=0 ||
				    (getNumItems() && getItem(0).length() && getItem(0)[0]=='-')) return 0;
			}
		}
		if (isEditing() && event->getID()==eKeyDown && event->getDataSize()>=sizeof(pp_uint16)) {
			switch (*static_cast<const pp_uint16 *>(event->getDataPtr())) {
			case VK_RETURN:
				if (!fileName) return PPListBox::dispatchEvent(event);
				// A focus change commits the text, but only Return requests I/O.
				// Acknowledge even if the filename was already selected.
				PPListBox::dispatchEvent(event);
				{
					PPEvent confirm(eConfirmed);
					return eventListener->handleEvent(static_cast<PPControl *>(this),&confirm);
				}
			case VK_HOME: placeCursorAtStart(); break;
			case VK_END: placeCursorAtEnd(); break;
			default: return PPListBox::dispatchEvent(event);
			}
			parentScreen->paintControl(this);
			return 0;
		}
		return PPListBox::dispatchEvent(event);
	}
	void paint(PPGraphicsAbstract *g) override
	{
		if (!isVisible()) return;
		g->setRect(location.x,location.y,location.x+size.width,location.y+size.height);
		g->setColor(TrackerConfig::colorThemeMain);
		g->fill();
		bevel(*g,location,size,inset);
		g->setColor(PPUIConfig::getInstance()->getColor(PPUIConfig::ColorStaticText));
		g->setFont(getFont());
		if (getNumItems()) {
			const int x=location.x+field.left,y=location.y+field.top;
			g->setRect(x,y,x+field.width,y+8);
			// While editing, PPListBox owns the scroll position and
			// caret. Show all three block digits after it commits.
			if (narrow && !isEditing()) {
				const auto &text=getItem(0);
				for (int i=0;i<int(text.length());++i)
					for (int j=0;j<7;++j) {
						const unsigned bits=TrackerActions::ClassicGrid::thin(text[i],j);
						for (int k=0;k<3;++k) if (bits&(4>>k)) g->setPixel(x+4*i+k,y+j);
					}
				return;
			}
			const int width=getFont()->getCharWidth();
			const int first=isEditing() ? getFirstVisibleColumn() : 0;
			if (isEditing()) {
				const int cursor=x+(getEditColumn()-first)*width;
				g->setColor(TrackerConfig::colorPatternEditorCursor);
				g->fill(PPRect(cursor,y,cursor+width,y+8));
				g->setColor(PPUIConfig::getInstance()->getColor(PPUIConfig::ColorStaticText));
			}
			g->drawString(getItem(0),x-first*width,y);
		}
	}
};

class Button final : public PPButton
{
	unsigned style;
	int symbol;
	const U::Bitmap *bitmap;
public:
	Button(int id,PPScreen *screen,EventListenerInterface *events,const U::Item &item)
		:PPButton(id,screen,events,PPPoint(item.x,item.y),PPSize(item.width,item.height),false),style(item.style),
		 symbol(item.id-(style&U::LengthIcon ? TrackerActions::FewerLines : TrackerActions::AuditionRow)),bitmap(item.bitmap) {}

	void paint(PPGraphicsAbstract *g) override
	{
		if (!isVisible()) return;
		const bool row=(style&U::Flat) && !(style&U::Toggle);
		const bool active=row ? (style&U::Selected)!=0 : isPressed();
		const int x=location.x,y=location.y,w=size.width,h=size.height;
		g->setRect(x,y,x+w,y+h);
		const auto &shadow=TrackerConfig::colorPatternEditorCursorLine;
		const auto &face=row ? TrackerConfig::colorThemeMain : *getColor();
		// Absent tracks retain their number under the disabled pattern.
		const bool stippled=!isEnabled() && (style&U::ClassicDigits);
		if (style&U::Padded) {
			g->setColor(TrackerConfig::colorPatternEditorBackground);
			g->fill();
			g->setRect(x+2,y+1,x+w-2,y+h-1);
		}
		const bool highlight=style&U::Highlight;
		if (stippled || highlight) g->setColor(face);
		else if (!isEnabled() || (row && active)) g->setColor(shadow);
		else g->setColor(active ? TrackerConfig::colorPatternEditorBackground : face);
		g->fill();
		if (style&U::Padded) bevel(*g,PPPoint(x+2,y+1),PPSize(w-4,h-2),false);
		else if (!(style&U::Flat)) bevel(*g,location,size,style&U::InsetFrame);
		const bool lightText=row || (highlight ? !active : active);
		g->setColor(lightText ? TrackerConfig::colorPatternEditorNote : *getTextColor());
		if (bitmap) paintBitmap(*g,*bitmap,location,size);
		else if (style&(U::AdvanceIcon|U::LengthIcon)) {
			const bool length=style&U::LengthIcon;
			const int width=length ? 8 : 18;
			for (int j=0;j<7;++j) {
				const unsigned long bits=length ? (unsigned long)ClassicGlyphs::lengthRow(symbol,j)<<24 :
				                         ClassicGlyphs::advanceRow(symbol,j);
				for (int i=0;i<width;++i)
					if (bits&(0x80000000UL>>i)) g->setPixel(x+(w-width)/2+i,y+(h-7)/2+j);
			}
		} else if (style&U::MusicIcon) {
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
		} else if ((style&U::WideDigit) && getText().length()==1) {
			const char ch=capital(getText()[0]);
			unsigned short rows[8]={};
			for (int j=0;j<8;++j) for (int i=0;i<8;++i)
				if (getFont()->getPixelBit(ch,i,j)) rows[j]|=0xc000>>(2*i);
			ClassicGlyphs::centerWide(ch,rows);
			for (int j=0;j<8;++j) for (int i=0;i<16;++i)
				if (rows[j]&(0x8000>>i)) g->setPixel(x+(w-16)/2+i,y+(h-8)/2+j);
		} else if (style&(U::Compact|U::Caption|U::TransposeFont|U::Proportional)) {
			caption(*g,getText(),location,size,style);
		} else if (getText().length()) {
			int width=getFont()->getStrWidth(getText());
			int left=x+((style&U::AlignRight) ? w-width : (w-width)/2);
			int top=y+((style&U::InsetFrame) ? 1 : std::max((style&U::Flat) ? 0 : 1,(h-int(getFont()->getCharHeight()))/2));
			g->setFont(getFont());
			const char *label=getText();
			for (int i=0;label[i];++i,left+=getFont()->getCharWidth()) {
				g->drawChar(capital(label[i]),left,top);
				if (style&U::Bold) g->drawChar(capital(label[i]),left+1,top);
			}
		}
		if (stippled) {
			g->setColor(shadow);
			for (int j=y+1;j<y+h-1;++j)
				for (int i=x+2;i<x+w-2;++i)
					if ((i&3)==1+2*(j&1)) g->setPixel(i,j);
		}
	}
};
}
#endif
