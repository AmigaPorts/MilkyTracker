#ifndef TRACKER_CLASSIC_GLYPHS_H
#define TRACKER_CLASSIC_GLYPHS_H

namespace ClassicGlyphs {
// Fixed-width labels for the short native transport keys. Each row uses
// seven ink columns, with one column left for spacing at PAL resolution.
static const unsigned char capitals[][5]={
	{0x3e,0x63,0x7f,0x63,0x63}, {0x7e,0x63,0x7e,0x63,0x7e},
	{0x3f,0x60,0x60,0x60,0x3f}, {0x7c,0x66,0x63,0x66,0x7c},
	{0x7f,0x60,0x7e,0x60,0x7f}, {0x7f,0x60,0x7e,0x60,0x60},
	{0x3f,0x60,0x67,0x63,0x3e}, {0x63,0x63,0x7f,0x63,0x63},
	{0x3e,0x0c,0x0c,0x0c,0x3e}, {0x1f,0x03,0x03,0x63,0x3e},
	{0x63,0x66,0x7c,0x66,0x63}, {0x60,0x60,0x60,0x60,0x7f},
	{0x63,0x77,0x7f,0x6b,0x63}, {0x63,0x73,0x7b,0x6f,0x67},
	{0x3e,0x63,0x63,0x63,0x3e}, {0x7e,0x63,0x7e,0x60,0x60},
	{0x3e,0x63,0x63,0x67,0x3f}, {0x7e,0x63,0x7e,0x66,0x63},
	{0x3f,0x60,0x3e,0x03,0x7e}, {0x7f,0x0c,0x0c,0x0c,0x0c},
	{0x63,0x63,0x63,0x63,0x3e}, {0x63,0x63,0x36,0x1c,0x08},
	{0x63,0x6b,0x7f,0x77,0x63}, {0x63,0x36,0x1c,0x36,0x63},
	{0x63,0x36,0x1c,0x18,0x18}, {0x7f,0x06,0x1c,0x30,0x7f},
	{0x3e,0x63,0x6b,0x63,0x3e}, {0x0c,0x1c,0x0c,0x0c,0x3e},
	{0x7e,0x03,0x3e,0x60,0x7f}, {0x7e,0x03,0x1e,0x03,0x7e},
	{0x66,0x66,0x7f,0x06,0x06}, {0x7f,0x60,0x7e,0x03,0x7e},
	{0x3e,0x60,0x7e,0x63,0x3e}, {0x7f,0x03,0x06,0x0c,0x18},
	{0x3e,0x63,0x3e,0x63,0x3e}, {0x3e,0x63,0x3f,0x03,0x3e}
};

// The eight symbols are glyphs on native buttons, including distinct end stops.
static const unsigned short arrows[9][6]={
	{0xfff0,0x0600,0x0600,0x0f00,0x1f80,0x3fc0},
	{0x0600,0x0600,0x0f00,0x1f80,0x3fc0,0x7fe0},
	{0x7fe0,0x3fc0,0x1f80,0x0f00,0x0600,0x0600},
	{0x3fc0,0x1f80,0x0f00,0x0600,0x0600,0xfff0},
	{0x0400,0x1c00,0x7c00,0x7c00,0x1c00,0x0400},
	{0x4000,0x7000,0x7c00,0x7c00,0x7000,0x4000},
	// FILES and SLIST have wider repeat arrows than the order controls.
	{0x0600,0x0f00,0x1f80,0x3fc0,0x7fe0,0xfff0},
	{0xfff0,0x7fe0,0x3fc0,0x1f80,0x0f00,0x0600},
	{}
};

inline unsigned char captionRow(char ch,int y)
{
	if (ch>='A' && ch<='Z') return capitals[ch-'A'][y];
	if (ch>='0' && ch<='9') return capitals[26+ch-'0'][y];
	if (ch=='.' && y==4) return 0x18;
	if (ch=='^') return y==0?0x18:y==1?0x3c:y==2?0x7e:0x18;
	if (ch=='v') return y<2 ? 0x18 : y==2 ? 0x7e : y==3 ? 0x3c : 0x18;
	return 0;
}

inline unsigned short narrowRow(char ch,int y)
{
	if (ch=='=' && (y==1 || y==3)) return 0x7800;
	if (ch==':' && (y==1 || y==3)) return 0x6000;
	if (ch=='.' && y==4) return 0x6000;
	unsigned bits=captionRow(ch,y)<<9;
	return (bits&0xc000)|((bits&0x1000)<<1)|((bits&0x600)<<2);
}

// EDIT uses proportional captions and slightly tighter button labels.
// Keep the strike and spacing identical in the MUI TextFont and PPUI.
inline int panelWidth(char ch)
{
	int width=6;
	if (ch=='N' || ch=='M' || ch=='W') width=7;
	if (ch=='C' || ch=='E' || ch=='L' || ch=='F') width=5;
	if (ch=='0' || ch=='5') width=5;
	if (ch=='=' || ch=='1') width=4;
	if (ch=='I' || ch==':' || ch=='.' || ch==' ') width=2;
	return width;
}

inline int panelAdvance(char ch,bool button)
{
	return ch==' ' ? 2 : panelWidth(ch)+(button || ch=='S' ? 1:2);
}

inline unsigned short panelRow(char ch,int y)
{
	const int width=panelWidth(ch);
	const unsigned src=captionRow(ch,y);
	unsigned ink=width==7?src:width==5?((src>>2)&24)|(src&7):((src>>1)&56)|(src&7);
	switch (ch) {
	case 'M': ink=y==1?0x77:y==2?0x6b:0x63; break;
	case '0': ink=y==0 || y==4?14:27; break;
	case '1': ink=y==1?14:y==4?15:6; break;
	case '5': ink=y==0?31:y==1?24:y==3?3:30; break;
	case '-': ink=y==2?63:0; break;
	case 'S': ink=y==0 || y==2?30:y==1?48:y==3?3:62; break;
	case 'W': ink=0x63 | (y==2?8:y==3?20:0); break;
	case '>': ink=y==2?63:y&1?60:48; break;
	case 'N': ink=0x63 | (0x20>>y); break;
	case '/': ink=3u<<y; break;
	case '=': ink=y&1?15:0; break;
	case 'T': ink=y?12:63; break;
	case 'V': ink=y<3?51:y==3?30:12; break;
	case 'R': ink=y==0 || y==2?62:51; break;
	case 'D': ink=y==0 || y==4?62:51; break;
	case 'K': ink=y==2?60:y==1 || y==3?54:51; break;
	case 'Y': ink=y<2?51:y==2?30:12; break;
	case 'I': ink=3; break;
	case ':': ink=y&1?3:0; break;
	case '.': ink=y==4?3:0; break;
	}
	return ink<<(16-width);
}

// TRANS mixes the five-row proportional face with seven-row arrows.
// Native TextFont and PPUI read the same advances and left-aligned rows.
namespace Transpose {
enum Face { Letters, Compact, Symbols };
struct Glyph {
	char ch;
	unsigned width,rows[7];
};
inline const Glyph *symbol(char ch)
{
	static const Glyph glyphs[]={
		{'>',12,{0,48,60,4095,60,48,0}},
		{'=',14,{0,816,3900,16383,3900,816,0}},
		{'[',8,{3,15,63,255,63,15,3}},
		{']',8,{192,240,252,255,252,240,192}},
		{'^',8,{24,60,126,255,24,24,0}},
		{'v',8,{24,24,255,126,60,24,0}},
		{'2',5,{0,30,3,14,24,31,0}}
	};
	for (const auto &g:glyphs) if (g.ch==ch) return &g;
	return nullptr;
}

inline int width(Face face,char c)
{
	if (face==Symbols) if (auto *g=symbol(c)) return g->width;
	return panelWidth(c);
}
inline int advance(Face face,char c)
{
	if (face==Symbols) {
		if (c=='T') return 9;
		if (c=='2') return 8;
		if (auto *g=symbol(c)) return g->width;
	}
	if (face==Letters && c=='S') return 8;
	if (face==Compact && c=='L') return 7;
	return panelAdvance(c,face==Compact);
}
inline unsigned short row(Face face,char c,int y)
{
	if (face==Symbols) {
		if (auto *g=symbol(c)) return g->rows[y]<<(16-g->width);
		if (y==0 || y==6) return 0;
		--y;
	}
	if (face!=Compact) {
		if (c=='G' && !y) return 30<<10;
		if (c=='X') return (y==2?30:51)<<10;
	}
	return panelRow(c,y);
}
}

inline int figureWidth(int n) { return n==1 ? 4 : 5; }

inline unsigned short figureRow(int n,int y)
{
	static const unsigned char digits[][5]={
		{14,27,27,27,14},{6,14,6,6,15},{30,3,14,24,31},{30,3,14,3,30},{27,27,31,3,3},
		{31,24,30,3,30},{14,24,30,27,14},{31,3,6,12,12},{14,27,14,27,14},{14,27,15,3,14}
	};
	return digits[n][y]<<(16-figureWidth(n));
}

inline int spacedAdvance(char ch)
{
	return ch=='S' ? 8 : ch==' ' ? 6 : panelAdvance(ch,false);
}

inline void centerWide(char ch,unsigned short rows[8])
{
	// Centre the ROM glyph in the v4 16-pixel cell. The normal face
	// leaves two pixels on each side, with narrower 1 and dash.
	int bearing=(ch=='4' || ch=='#') ? 1 : ch=='1' ? 4 : ch=='-' ? 3 : 2;
	unsigned ink=0;
	for (int r=0;r<8;++r) ink|=rows[r];
	if (!ink) return;
	int first=0,last=15;
	while (!(ink&(0x8000>>first))) ++first;
	while (!(ink&(0x8000>>last))) --last;
	int width=16-2*bearing;
	for (int r=0;r<8;++r) {
		unsigned short original=rows[r], adjusted=0;
		for (int i=0;i<width;++i) {
			int src=first+((2*i+1)*(last-first+1))/(2*width);
			if (original&(0x8000>>src)) adjusted|=0x8000>>(i+bearing+(ch=='D'));
		}
		rows[r]=adjusted;
	}
}

// BLOCK length controls use seven scanlines, with two triangles for
// ten-row steps. The first column is the most significant bit.
inline unsigned char lengthRow(int symbol,int y)
{
	const int d=y<4?3-y:y-3;
	switch (symbol) {
	case 0: return 255>>(2*d);
	case 1: return (255<<(2*d))&255;
	case 2: return 0x11*(15>>d);
	case 3: return 0x11*((15<<d)&15);
	default: return 0;
	}
}

// Native glyph positions are left-aligned in 32-bit words. Each of the
// seven EDIT icons uses the top 18 bits and has a seven-line baseline.
inline unsigned long advanceRow(int symbol,int y)
{
	const int d=y<4?3-y:y-3;
	const unsigned left=255>>(2*d), right=(255<<(2*d))&255;
	switch (symbol) {
	case 0: {
		const unsigned horn=d==3?7:d==2?27:51;
		const unsigned box=d==0?51:d==1?63:0;
		const unsigned waves=y%3==1?25:y%3==2?6:0;
		return (box<<24) | (horn<<20) | (waves<<14);
	}
	case 1: case 2: {
		const int row=(symbol==1 ? y : 7-y)-2;
		if (row<0 || row>3) return 0;
		return ((1UL<<(2+4*row))-1)<<(21-2*row);
	}
	case 3: return (right*257)<<14;
	case 4: return (left*257)<<15;
	case 5: return right<<18;
	case 6: return left<<19;
	default: return 0;
	}
}
}
#endif
