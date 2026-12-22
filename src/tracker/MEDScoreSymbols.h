#ifndef TRACKER_MED_SCORE_SYMBOLS_H
#define TRACKER_MED_SCORE_SYMBOLS_H

namespace MEDScore {
static const unsigned short icon[4][7]={
	{6,5,4,4,28,60,24},{60,102,230,102,14,24,48},
	{36,126,36,36,126,36,36},{32,32,32,60,38,44,48}
};

// Ten selector glyphs, four additional downward stems and the font fallback.
enum { GlyphCount=14 };
inline int symbolWidth(int glyph)
{
	static const int widths[GlyphCount]={10,10,10,15,15,12,12,6,8,9,10,10,10,10};
	return widths[glyph];
}
typedef unsigned short SymbolBits[14][GlyphCount+1];

inline void makeSymbols(SymbolBits &bits)
{
	for (int i=0;i<5;++i) {
		for (int y=9;y<14;++y) {
			unsigned head=(y==9 || y==13)?0x3f00:(y==10 || y==12)?0x7f80:0xffc0;
			if (i<2 && y>9 && y<13) head&=~0x1e00;
			bits[y][i]=head;
		}
		if (i) for (int y=0;y<12;++y) bits[y][i]|=0x00c0;
		for (int flag=3;flag<=i;++flag)
			for (int y=0;y<6;++y) bits[y+4*(flag-3)][i]|=0xc0>>(y<4?y+1:4);
	}
	for (int i=1;i<5;++i) {
		for (int y=0;y<5;++y) bits[y][9+i]=bits[y+9][i];
		for (int y=2;y<14;++y) bits[y][9+i]|=0xc000;
		for (int flag=3;flag<=i;++flag)
			for (int y=0;y<6;++y) bits[13-y-4*(flag-3)][9+i]|=0xc000>>(y<4?y+1:4);
	}
	bits[6][5]=bits[8][6]=0xfff0;
	bits[7][5]=bits[8][5]=bits[6][6]=bits[7][6]=0x1f80;
	for (int y=2;y<12;++y) {
		bits[y][7]=0xe000>>((y-1)%4);
		bits[y][8]=bits[y][9]=0x0300<<((y-2)/2);
	}
	bits[3][8]|=0x7800;
	bits[3][9]|=bits[7][9]|=0x7800;
}
}
#endif
