#include "ClassicGlyphs.h"
static TextFont arrowFont;
static UWORD arrowRows[6][9];
static ULONG arrowLoc[9];

// Short panel captions use proportional spacing. Keep the two-pixel
// strokes at PAL resolution instead of dropping a column from each stem.
static TextFont panelFont,panelKeyFont,panelNumbers;
static void preparePanelFont()
{
	static UWORD face[5][96];
	static ULONG locations[96];
	static WORD advances[96], keyAdvances[96], kern[96];
	panelFont=small;
	panelFont.tf_Flags|=FPF_PROPORTIONAL;
	panelFont.tf_CharData=face;
	panelFont.tf_CharLoc=locations;
	panelFont.tf_CharSpace=advances;
	panelFont.tf_CharKern=kern;
	for (int c=0;c<96;++c) {
		const int ch=c+32;
		locations[c]=(ULONG(c*16)<<16)|ClassicGlyphs::panelWidth(ch);
		advances[c]=ClassicGlyphs::panelAdvance(ch,false);
		keyAdvances[c]=ClassicGlyphs::panelAdvance(ch,true);
		for (int y=0;y<5;++y) face[y][c]=ClassicGlyphs::panelRow(ch,y);
	}
	panelKeyFont=panelFont;
	panelKeyFont.tf_CharSpace=keyAdvances;

	// Narrow figure strike shared by the range and notation selectors.
	static UWORD figures[5][96];
	static ULONG numberLoc[96];
	static WORD numberWidths[96];
	memcpy(figures,face,sizeof(face));
	memcpy(numberLoc,locations,sizeof(locations));
	memcpy(numberWidths,advances,sizeof(advances));
	static const UBYTE digits[][5]={
		{14,27,27,27,14},{6,14,6,6,15},{30,3,14,24,31},{30,3,14,3,30},{27,27,31,3,3},
		{31,24,30,3,30},{14,24,30,27,14},{31,3,6,12,12},{14,27,14,27,14},{14,27,15,3,14}
	};
	for (int c=0;c<10;++c) {
		int k='0'-32+c, w=c==1?4:5;
		for (int y=0;y<5;++y) figures[y][k]=digits[c][y]<<(16-w);
		numberLoc[k]=(ULONG(k*16)<<16)|w;
		numberWidths[k]=w;
	}
	figures[0]['G'-32]=30<<10;
	panelNumbers=panelFont;
	panelNumbers.tf_CharData=figures;
	panelNumbers.tf_CharLoc=numberLoc;
	panelNumbers.tf_CharSpace=numberWidths;
}

static void prepareLabels()
{
	small=*font;
	small.tf_LoChar=32;
	small.tf_HiChar=126;
	small.tf_CharSpace=small.tf_CharKern=NULL;
	small.tf_XSize=8;
	small.tf_YSize=5;
	small.tf_Baseline=4;
	small.tf_CharData=narrow;
	small.tf_Modulo=sizeof(narrow[0]);
	small.tf_CharLoc=narrowLoc;
	for (int c=0;c<96;++c) {
		int ch=c+32;
		narrowLoc[c]=(ULONG(c*16)<<16)|8;
		for (int y=0;y<5;++y) narrow[y][c]=ClassicGlyphs::captionRow(ch,y)<<9;
	}
	preparePanelFont();
	// Six-pixel face for the eight-character channel mode caption.
	static UWORD compact[5][96];
	static ULONG offsets[96];
	captionFont=small;
	captionFont.tf_XSize=6;
	captionFont.tf_CharData=compact;
	captionFont.tf_CharLoc=offsets;
	for (int c=0;c<96;++c) {
		offsets[c]=(ULONG(c*16)<<16)|6;
		for (int y=0;y<5;++y) compact[y][c]=ClassicGlyphs::narrowRow(c+32,y);
	}
	arrowFont=small;
	arrowFont.tf_LoChar='A';
	arrowFont.tf_HiChar='H';
	arrowFont.tf_XSize=12;
	arrowFont.tf_YSize=6;
	arrowFont.tf_Baseline=5;
	arrowFont.tf_CharData=arrowRows;
	arrowFont.tf_Modulo=sizeof(arrowRows[0]);
	arrowFont.tf_CharLoc=arrowLoc;
	for (int i=0;i<9;++i) {
		arrowLoc[i]=(ULONG(i*16)<<16)|(i==4 || i==5 ? 8:12);
		for (int y=0;y<6;++y) arrowRows[y][i]=ClassicGlyphs::arrows[i][y];
	}
}
