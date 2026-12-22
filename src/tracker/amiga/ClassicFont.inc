// Fixed-width labels for the short native transport keys. Each row uses
// seven ink columns, with one column left for spacing at PAL resolution.
static const UBYTE capitals[][5]={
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
static const UWORD arrows[9][6]={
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
		int width=6;
		if (ch=='N' || ch=='M' || ch=='W') width=7;
		if (ch=='C' || ch=='E' || ch=='L' || ch=='F') width=5;
		if (ch=='0' || ch=='5') width=5;
		if (ch=='=' || ch=='1') width=4;
		if (ch=='I' || ch==':' || ch=='.' || ch==' ') width=2;
		locations[c]=(ULONG(c*16)<<16)|width;
		advances[c]=ch==' '?2:width+(ch=='S'?1:2);
		keyAdvances[c]=ch==' '?2:width+1;
		for (int y=0;y<5;++y) {
			unsigned src=narrow[y][c]>>9;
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
			face[y][c]=ink<<(16-width);
		}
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
		int index=ch>='A' && ch<='Z' ? ch-'A' : ch>='0' && ch<='9' ? 26+ch-'0' : -1;
		for (int y=0;y<5;++y) {
			UBYTE bits=index>=0 ? capitals[index][y] : 0;
			if (ch=='.' && y==4) bits=0x18;
			if (ch=='^') bits=y==0?0x18:y==1?0x3c:y==2?0x7e:0x18;
			if (ch=='v') bits=y<2 ? 0x18 : y==2 ? 0x7e : y==3 ? 0x3c : 0x18;
			narrow[y][c]=bits<<9;
		}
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
		for (int y=0;y<5;++y) {
			UWORD bits=narrow[y][c];
			compact[y][c]=(bits&0xc000)|((bits&0x1000)<<1)|((bits&0x600)<<2);
		}
	}
	compact[1]['='-32]=compact[3]['='-32]=0x7800;
	compact[1][':'-32]=compact[3][':'-32]=0x6000;
	compact[4]['.'-32]=0x6000;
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
		for (int y=0;y<6;++y) arrowRows[y][i]=arrows[i][y];
	}
}
