#ifndef TRACKER_PPUI_MED_GRID_H
#define TRACKER_PPUI_MED_GRID_H

#include "ClassicGrid.h"
#include "ClassicMeters.h"
#include "MEDPalette.h"
#include "MEDWelcome.h"
#include "GlobalColorConfig.h"
#include "TrackerConfig.h"
#include "Font.h"
#include "GraphicsAbstract.h"
#include <algorithm>
#include <cstdio>

// Map the PAL editor coordinates to the current PPUI pattern viewport.
// Use the same boundaries for text, the cursor, meters and mouse input.
class PPUIMEDGrid
{
	using Grid=TrackerActions::ClassicGrid;
	using Meters=TrackerActions::ClassicMeters;
	using Trace=TrackerActions::ClassicTrace;
public:
	// The toolbar ends at 640 logical pixels. Desktop PPUI handles
	// high-DPI scaling. Use extra height for whole rows.
	struct Viewport {
		const int width,height,rows,top;
		explicit Viewport(PPSize size) :
			width(std::min<int>(Grid::Width,size.width)),
			height(size.height>=Grid::Height+48 ? size.height-48 : size.height),
			rows(std::max(0,(height-(height>=Grid::Height+16 ? 16 : 0))/Grid::RowHeight)),
			top(height-rows*Grid::RowHeight) {}
		int center() const { return rows/2; }
		int line(int row) const { return top+row*Grid::RowHeight; }
	};
	const Viewport view;
private:
	PPGraphicsAbstract &g;
	PPPoint origin;
	PPSize size;
	PPColor pens[8];
	bool songPalette;
	const PPFont *font=PPFont::getFont(PPFont::FONT_SYSTEM);

	int x(int i) const { return origin.x+i*view.width/Grid::Width; }
	void rect(int left,int top,int width,int h)
	{
		g.fill(PPRect(x(left),origin.y+top,x(left+width),origin.y+top+h));
	}
	void text(int left,int top,int width,const char *s,int length=Grid::Width)
	{
		// The narrow strike has three ink pixels and a blank column.
		// Four-track mode doubles the system font horizontally.
		for (;length>0 && *s;--length,++s,left+=width) {
			if (*s==' ') continue;
			const auto mark=Grid::noteMark(*s,width);
			if (mark.w) {
				rect(left+mark.x,top+mark.y,mark.w,mark.h);
				continue;
			}
			for (int j=0;j<8;++j) {
				const int cols=width==4?4:8;
				const int scale=width/cols;
				const unsigned mask=width==4 ? Grid::thin(*s,j) : 0;
				int start=-1;
				for (int i=0;i<=cols;++i) {
					bool on=width==4 ? i<3 && (mask&(4>>i)) : i<8 && font->getPixelBit(*s,i,j);
					if (on && start==-1) start=i;
					if (!on && start>=0) {
						rect(left+scale*start,top+j,scale*(i-start),1);
						start=-1;
					}
				}
			}
		}
	}
public:
	static PPPoint local(PPPoint p,PPSize size)
	{
		const Viewport view(size);
		if (view.width<=0 || p.x<0 || p.x>=view.width || p.y<view.top || p.y>=view.height)
			return PPPoint(-1,-1);
		return PPPoint(((p.x+1)*Grid::Width-1)/view.width,p.y-view.top);
	}
	PPUIMEDGrid(PPGraphicsAbstract &graphics,PPPoint pos,PPSize bounds)
		:view(bounds),g(graphics),origin(pos),size(bounds)
	{
		const auto *config=GlobalColorConfig::getInstance();
		config->getMEDPens(pens);
		songPalette=config->hasSongPalette();
		g.setRect(pos.x,pos.y,pos.x+size.width,pos.y+size.height);
		g.setColor(pens[MEDPalette::Background]);
		g.fill();
	}
	void welcome()
	{
		const int left=(Grid::Width-MEDWelcome::Width)/2,top=(view.height-MEDWelcome::Height)/2;
		MEDWelcome::paint([&](int start,int line,int length,MEDPalette::Pen shade) {
			g.setColor(pens[shade]);
			rect(left+start,top+line,length,1);
		});
	}
	void row(const Grid &grid,int line,int number,bool invert)
	{
		using namespace MEDPalette;
		const bool center=line==view.center();
		g.setColor(pens[invert ? (center?Light:Text) : (center?Shadow:Background)]);
		if (center || invert) rect(0,view.line(line),Grid::Width,8);
		g.setColor(pens[invert ? (center?Shadow:Background) : (center?Light:Text)]);
		char s[12];
		std::snprintf(s,sizeof(s),"%03d",number);
		text(0,view.line(line),grid.cell,s);
	}
	void cell(const Grid &grid,int line,int c,bool selected,bool highlighted,const char *data,bool volume=false)
	{
		using namespace MEDPalette;
		const bool center=line==view.center();
		const int left=grid.left(c);
		if (!songPalette && !highlighted) {
			if (selected) {
				g.setColor(TrackerConfig::colorPatternEditorSelection);
				rect(left,view.line(line),grid.stride,8);
			}
			auto field=[&](int column,int length,const PPColor &ink) {
				g.setColor(ink);
				text(left+column*grid.cell,view.line(line),grid.cell,data+column,length);
			};
			field(0,3,TrackerConfig::colorPatternEditorNote);
			field(3,2,TrackerConfig::colorPatternEditorInstrument);
			field(5,2,TrackerConfig::colorPatternEditorEffect);
			field(7,2,volume ? TrackerConfig::colorPatternEditorVolume : TrackerConfig::colorPatternEditorOperand);
			return;
		}
		const int fg=center?Light:Text,bg=center?Shadow:Background;
		bool invert=selected!=highlighted;
		if (selected) {
			g.setColor(pens[invert?fg:bg]);
			rect(left,view.line(line),grid.stride,8);
		}
		g.setColor(pens[invert?bg:fg]);
		text(left,view.line(line),grid.cell,data);
	}
	void overlay(const Grid &grid,int tracks,int first,int count,const bool *muted,int cursor,int field,unsigned armed=0)
	{
		using namespace MEDPalette;
		char buf[12];
		g.setColor(pens[Accent]);
		int digits=std::snprintf(buf,sizeof(buf),"%d",tracks);
		for (int i=0;i<digits;++i) {
			char digit[]={buf[i],0};
			text(grid.origin-8,8*(i+2-digits),8,digit);
		}
		for (int i=0;i<count;++i) {
			g.setColor(pens[muted[first+i]?Face:Accent]);
			std::snprintf(buf,sizeof(buf),"%X",first+i);
			const int label=grid.label(i);
			if (armed&(1u<<i)) text(label-8,0,8,"R");
			text(label,0,8,buf);
			g.setColor(pens[Accent]);
			if (i) rect(grid.divider(i),0,1+(grid.columns==4),view.height);
		}
		if (cursor<first || cursor>=first+count) return;
		const int left=grid.left(cursor-first)+field*grid.cell;
		const int top=view.line(view.center())-2,bottom=top+Grid::RowHeight+2;
		const int width=field?grid.cell:3*grid.cell;
		g.setColor(pens[Record]);
		rect(left,top,width+1,1);
		rect(left,bottom,width+1,1);
		rect(left,top,1,bottom-top);
		rect(left+width,top,1,bottom-top);
	}
	void history(const Meters &meters)
	{
		if (view.height==size.height) return;
		const int top=origin.y+view.height,bottom=top+40;
		auto fill=[&](int left,int right,int y,int h) { g.fill(PPRect(x(left),y,x(right),y+h)); };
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
	void signal(const Grid &grid,int c,int level,const signed char *samples)
	{
		if (samples) {
			g.setColor(songPalette ? pens[MEDPalette::Accent] : TrackerConfig::colorScopes);
			for (int i=0;i<Trace::Samples;++i)
				rect(68+144*c+2*i,view.height-32+samples[i],2,1);
		}
		if (!level) return;
		const int left=grid.meter(c);
		const int width=std::min<int>(Meters::MeterWidth,grid.divider(c+1)-left);
		const int rim=std::max(1,(width-16)/2);
		g.setColor(pens[MEDPalette::Face]);
		rect(left,view.height-level,rim,level);
		g.setColor(pens[MEDPalette::Text]);
		rect(left+width-rim,view.height-level,rim,level);
		for (int j=64-level;j<64;++j) {
			Meters::Ramp ramp(j);
			g.setColor(ramp.component(8),ramp.component(4),ramp.component(0));
			rect(left+rim,view.height-64+j,width-2*rim,1);
		}
	}
};
#endif
