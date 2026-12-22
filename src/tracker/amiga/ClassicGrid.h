#ifndef MILKYTRACKER_AMIGA_CLASSIC_GRID_H
#define MILKYTRACKER_AMIGA_CLASSIC_GRID_H
#include "../TrackerActions.h"

namespace MUIInterface
{
// The PAL editor uses the same cells for hit testing, scrolling and
// positioning overlays. Twelve tracks occupy the first 12 narrow columns.
struct ClassicGrid {
	enum { Top=77, Rows=15, Center=7, RowHeight=8, Width=640, Height=Rows*RowHeight,
	       CursorTop=Center*RowHeight-2, CursorBottom=(Center+1)*RowHeight };
	const int columns, cell, origin, stride;

	explicit ClassicGrid(int tracks,bool eightColumns=false) :
		columns(tracks<=4 ? 4 : eightColumns || tracks<=8 ? 8 : 16),
		cell(64/columns), origin(4*cell), stride(9*cell) {}

	static char instrumentDigit(unsigned value) {
		return TrackerActions::instrumentDigit(value);
	}

	int bank(int channel) const { return channel & ~(columns-1); }
	int left(int channel) const { return origin+channel*stride; }
	int label(int channel) const { return left(channel)+4*cell-8; }
	int divider(int channel) const { return left(channel)-1; }
	int meter(int channel) const {
		return (columns==4 ? 150 : columns==8 ? 67 : 33)+stride*channel;
	}
	int hit(int x,int y,int visible) const {
		if (x<origin || x>=Width || y<0 || y>=Height) return -1;
		int track=(x-origin)/stride;
		return track<visible && track<columns ? (y/RowHeight)*columns+track : -1;
	}
};
}

#endif
