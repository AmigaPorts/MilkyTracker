#ifndef MILKYTRACKER_CLASSIC_GRID_H
#define MILKYTRACKER_CLASSIC_GRID_H
#include "TrackerActions.h"

namespace TrackerActions
{
// The PAL editor uses the same cells for hit testing, scrolling and
// positioning overlays. Twelve tracks occupy the first 12 narrow columns.
struct ClassicGrid {
	enum { Top=77, Rows=15, Center=7, RowHeight=8, Width=640, Height=Rows*RowHeight,
	       CursorTop=Center*RowHeight-2, CursorBottom=(Center+1)*RowHeight };
	const int columns, cell, origin, stride, rows;

	explicit ClassicGrid(int tracks,bool eightColumns=false,int visibleRows=Rows) :
		columns(tracks<=4 ? 4 : eightColumns || tracks<=8 ? 8 : 16),
		cell(64/columns), origin(4*cell), stride(9*cell), rows(visibleRows) {}

	static char instrumentDigit(unsigned value) {
		return TrackerActions::instrumentDigit(value);
	}

	// Hunk 18+$b0c/$b2c and +$d06/$d16. Narrow marks use the
	// low bits of a nibble. Eight tracks use the system font.
	struct Stroke {
		int x,y,w,h;
		unsigned bits(int width,int row) const {
			return row>=y && row<y+h ? ((1u<<w)-1)<<(width-x-w) : 0;
		}
	};
	static Stroke noteMark(unsigned char ch,int width)
	{
		if (width==16) {
			if (ch=='|') return {6,0,3,8};
			if (ch=='-') return {3,3,10,1};
		} else if (width==4) {
			if (ch=='|') return {2,0,1,8};
			if (ch=='-') return {1,3,3,1};
		}
		return {};
	}

	static unsigned thin(unsigned char ch,int row)
	{
		static const unsigned glyphs[]={
			07555557,02622227,07117447,07117117,05557111,07447117,07447557,07112222,07557557,07557117,
			02557555,06556556,03444443,06555556,07446447,07446444,03445553,05557555,07222227,01111152,
			05556555,04444447,05777555,06775555,02555552,06556444,02555573,06556555,03442116,07222222,
			05555557,05555552,05557775,05552555,05552222,07112447,05757500,00007000,06112002
		};
		if (row<0 || row>=7) return 0;
		int index;
		if (ch>='0' && ch<='9') index=ch-'0';
		else if (ch>='A' && ch<='Z') index=ch-'A'+10;
		else if (ch=='#') index=36;
		else if (ch=='-') index=37;
		else if (ch=='?') index=38;
		else return 0;
		return (glyphs[index]>>(18-row*3))&7;
	}

	// Hunk 11+$2e3c and 16+$270. A range uses both coordinates.
	// With MOUSE2 off just the track matters.
	Action click(int x,int y,int visible,bool extend,bool mouseCursor,int &input) const {
		input=hit(x,y,visible);
		if (input<0) return None;
		const auto action=TrackerActions::patternClick(extend,mouseCursor);
		if (action==MuteVisible) input%=columns;
		return action;
	}
	int bank(int channel) const { return channel & ~(columns-1); }
	int left(int channel) const { return origin+channel*stride; }
	int label(int channel) const { return left(channel)+4*cell-8; }
	int divider(int channel) const { return left(channel)-1; }
	int meter(int channel) const {
		return (columns==4 ? 150 : columns==8 ? 67 : 33)+stride*channel;
	}
	int hit(int x,int y,int visible) const {
		if (x<origin || x>=Width || y<0 || y>=rows*RowHeight) return -1;
		int track=(x-origin)/stride;
		return track<visible && track<columns ? (y/RowHeight)*columns+track : -1;
	}
};
}

#endif
