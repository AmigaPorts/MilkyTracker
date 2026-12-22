#ifndef TRACKER_MED_SCORE_SYMBOLS_H
#define TRACKER_MED_SCORE_SYMBOLS_H

namespace MEDScore {
static const unsigned short icon[4][7]={
	{6,5,4,4,28,60,24},{60,102,230,102,14,24,48},
	{36,126,36,36,126,36,36},{32,32,32,60,38,44,48}
};

// Ten selector glyphs, four downward stems and three staff accidentals.
enum { NaturalGlyph=14, SharpGlyph, FlatGlyph, GlyphCount };
inline int symbolWidth(int glyph)
{
	static const int widths[GlyphCount]={10,10,10,15,15,12,12,6,8,9,10,10,10,10,10,12,11};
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
		// Copy only the head. The last flag of the up-stem sixteenth
		// reaches the head's first row, outside its ten columns.
		for (int y=0;y<5;++y) bits[y][9+i]=bits[y+9][i]&0xffc0;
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

	// Staff accidentals occupy the preceding 16-pixel cell. Their
	// centre is five rows below the top, unlike the toolbar icons.
	for (int y=0;y<11;++y) {
		bits[y][NaturalGlyph]=(y<9 ? 0x0c00 : 0) | (y>=2 ? 0x00c0 : 0);
		bits[y][SharpGlyph]=0x0cc0;
		if (y==3 || y==7) bits[y][SharpGlyph]|=0x3ff0;
	}
	bits[3][NaturalGlyph]|=bits[7][NaturalGlyph]|=0x03c0;
	bits[4][NaturalGlyph]|=bits[8][NaturalGlyph]|=0x0f00;
	for (int y=0;y<9;++y) bits[y][FlatGlyph]=0x0c00;
	bits[4][FlatGlyph]|=0x03c0;
	bits[5][FlatGlyph]|=0x0060;
	bits[6][FlatGlyph]|=0x00c0;
	bits[7][FlatGlyph]|=0x0380;
}

// Hunk 36+$54 masks alternating pixels before adding a ghost to
// the staff. Transparent holes must leave an earlier voice intact.
inline void makeGhostSymbols(SymbolBits &ghost,const SymbolBits &normal)
{
	for (int i=0;i<GlyphCount;++i)
		for (int y=0;y<14;++y) {
			// A whole note has no stem, so its strike starts at row 9.
			const bool odd=(y&1)^(i==0);
			ghost[y][i]=normal[y][i]&(odd ? 0x5555 : 0xaaaa);
		}
}
}
#endif
