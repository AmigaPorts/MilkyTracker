// Fixed 640 x 256 canvas. Coordinates are PAL high resolution scanlines.
// All text is drawn from the system Topaz font, including double-width notes.
static const int Width=640, Height=256;
enum Pen { Paper, Ink, White, Shadow, Light, Rose, Green, Lime, Yellow, Orange, Red, Grey, Blue };

static bool openClassic()
{
	TextAttr attr={(STRPTR)"topaz.font",8,FS_NORMAL,FPF_ROMFONT};
	font=OpenFont(&attr);
	pixels=new(std::nothrow) UBYTE[Width*Height];
	if (!font || !pixels) return false;
	classicScreen=OpenScreenTags(NULL,
#ifndef MILKY_AMIGA_PPC
		SA_DisplayID,HIRES_KEY,
#endif
		SA_Width,Width,SA_Height,Height,SA_Depth,4,SA_Type,CUSTOMSCREEN,
		SA_Quiet,TRUE,SA_ShowTitle,FALSE,SA_Title,(ULONG)MILKYTRACKER_VERSION_STRING,TAG_DONE);
	if (!classicScreen) { std::puts("MUI screen allocation failed"); return false; }
	if (!show(canvas(true),MILKYTRACKER_VERSION_STRING,classicScreen)) { std::puts("MUI window failed"); return false; }
	struct Window *w=nativeWindow();
	if (!w || w->Width<Width || w->Height<Height) return false;
	scratch=AllocBitMap(Width,1,GetBitMapAttr(w->RPort->BitMap,BMA_DEPTH),BMF_CLEAR,w->RPort->BitMap);
	if (!scratch) return false;
	UWORD palette[]={0x99a,0x000,0xddd,0x556,0xcce,0xf99,0x0b0,0x8e0,0xff3,0xf93,0xf22,0x888,0x77c};
	LoadRGB4(&classicScreen->ViewPort,palette,sizeof(palette)/sizeof(palette[0]));
	return true;
}

static void fill(int x,int y,int w,int h,UBYTE pen)
{
	if (x<0 || y<0 || w<1 || h<1 || x+w>Width || y+h>Height) return;
	for (; h>0; --h,++y) memset(pixels+y*Width+x,pen,w);
}

static void label(int x,int y,const char *s,UBYTE pen=Ink,int scale=1)
{
	if (y<0 || y+8>Height || x<0) return;
	for (; *s && x+8*scale<=Width; ++s,x+=8*scale) {
		unsigned ch=(UBYTE)*s;
		if (ch<font->tf_LoChar || ch>font->tf_HiChar) continue;
		ULONG loc=((ULONG *)font->tf_CharLoc)[ch-font->tf_LoChar];
		const UBYTE *bits=(UBYTE *)font->tf_CharData;
		for (int row=0; row<8; ++row,bits+=font->tf_Modulo) {
			UBYTE *dest=pixels+(y+row)*Width+x;
			for (unsigned col=0; col<8 && col<(loc&65535); ++col) {
				unsigned bit=(loc>>16)+col;
				if (bits[bit/8] & (128>>(bit&7))) {
					dest[col*scale]=pen;
					if (scale==2) dest[col*scale+1]=pen;
				}
			}
		}
	}
}

static void bevel(int x,int y,int w,int h,bool down=false)
{
	const int a=down?Shadow:Light, b=down?Light:Shadow;
	fill(x,y,w,h,Paper);
	fill(x,y,w,1,a);
	fill(x,y,2,h,a);
	fill(x,y+h-1,w,1,b);
	fill(x+w-2,y,2,h,b);
}

// Use one set of bounds for painting and hit testing.
struct Key { int x,y,w,h; Action id; const char *label; };
static const Key keys[]={
	{49,18,19,12,PrevOrder,"^"},{49,30,19,11,PrevOrder,"^"},
	{49,41,19,11,NextOrder,"v"},{49,52,19,11,NextOrder,"v"},
	{68,18,18,12,IncBlock,"+"},{86,18,18,12,DecBlock,"-"},
	{68,30,36,11,InsertOrder,"INS"},{68,41,36,11,DeleteOrder,"DEL"},{68,52,36,11,InsertOrder,"INS+"},
	{294,18,18,15,PrevTracks,"<"},{312,18,18,15,NextTracks,">"},
	{420,18,18,15,FewerTicks,"<"},{438,18,18,15,MoreTicks,">"},
	{132,33,30,11,Hex,"HEX"},{162,33,30,11,Decimal,"DEC"},
	{192,33,52,11,SampleFilter,"FILTER"},{244,33,26,11,Instruments,"E1"},
	{270,33,26,11,Samples,"E2"},{296,33,26,11,Advanced,"E3"},{322,33,29,11,Settings,"STS"},
	{351,33,42,11,Slower,"BPM"},{393,33,63,11,Faster,""},
	{106,53,15,10,Channels4,"4"},{121,53,15,10,Channels5,"5"},
	{136,53,15,10,Channels6,"6"},{151,53,15,10,Channels7,"7"},{166,53,15,10,Channels8,"8"},
	{182,44,49,19,Stop,"STOP"},{231,44,113,10,Play,"PLAY SONG"},
	{344,44,112,10,ContinueSong,"CONT. SONG"},{231,54,113,10,PlayBlock,"PLAY BLOCK"},
	{344,54,112,10,ContinueBlock,"CONT. BLOCK"},
	{463,15,57,10,Disk,"FILES"},{520,15,58,10,Quick,"MISC"},{578,15,58,10,Editor,"===="},
	{463,25,57,10,Play,"PLAY"},{520,25,58,10,Volume,"VOL"},{578,25,58,10,Instruments,"NOTES"},
	{463,35,57,10,Instruments,"INSTR"},{520,35,58,10,Settings,"MIDI"},{578,35,58,10,SynthEditor,"SYNTH"},
	{463,45,57,10,PlayBlock,"BLOCK"},{520,45,58,10,Transpose,"TRANS"},{578,45,58,10,Samples,"SMPED"},
	{463,55,57,10,Editor,"EDIT"},{520,55,58,10,Advanced,"RANGE"},{578,55,58,10,Samples,"SLIST"},
	{560,65,14,11,PrevInstrument,"<"},{574,65,14,11,NextInstrument,">"}
};

static Action hit(int x,int y)
{
	if (y<14) return Editor;
	for (const Key &k:keys)
		if (x>=k.x && x<k.x+k.w && y>=k.y && y<k.y+k.h) return k.id;
	if (y>=77 && y<100 && x>=64) return Action(Mute0+(x-64)/144);
	if (y>=100 && y<197) return Editor;
	if (x<49 && y>=18 && y<63) return y<40 ? PrevOrder : NextOrder;
	return None;
}

static void paintClassic(const View &v)
{
	struct Window *w=nativeWindow();
	if (!w) return;
	char t[64];
	memset(pixels,Paper,Width*Height);
	fill(0,0,640,13,Ink);
	snprintf(t,sizeof(t),"TIMER %02d:%02d",v.seconds/60,v.seconds%60);
	label(2,3,t,White);
	fill(103,5,423,1,Paper);
	fill(103,7,423,1,Shadow);
	fill(144,0,352,13,Ink);
	label(320-8*strlen(MILKYTRACKER_VERSION_STRING),3,MILKYTRACKER_VERSION_STRING,White,2);
	label(543,3,v.playing ? "PLAYING" : "STOPPED",White);
	bevel(6,16,455,49);
	bevel(10,18,39,45,true);
	for (int i=0; i<5; ++i) {
		if (i==2) fill(12,37,35,9,Shadow);
		if (v.orders[i]<0) continue;
		snprintf(t,sizeof(t),"%03d",v.orders[i]);
		label(21,19+9*i,t,White);
	}
	fill(105,18,189,15,Ink);
	fill(332,18,87,15,Ink);
	for (int c=0;c<4;++c) {
		int height=v.levels[c]*12/512;
		if (height>12) height=12;
		fill(106+c*47,32-height,45,height,Grey);
	}
	for (const Key &k:keys) {
		bevel(k.x,k.y,k.w,k.h,(k.id==Stop && !v.playing)||(k.id==Play && v.playing)||
		      (k.id>=Channels4 && k.id<=Channels8 && k.id-Channels4+4==v.tracks));
		label(k.x+(k.w-int(strlen(k.label))*8)/2,k.y+(k.h-8)/2,k.label);
	}
	label(106,35,"VOL");
	label(106,45,"CH.MODE");
	snprintf(t,sizeof(t),"%03d/%02d",v.bpm,v.ticks);
	label(397,35,t);
	bevel(0,65,86,11,true);
	bevel(86,65,73,11,true);
	snprintf(t,sizeof(t),"%04d/%04d",v.order,v.orderCount);
	label(4,67,t);
	snprintf(t,sizeof(t),"%03d/%03d",v.block,v.blockCount);
	label(90,67,t);
	label(161,67,"E SP CHRD");
	for (int i=0;i<8;++i) {
		fill(245+7*i,65,6,11,White);
		fill(245+7*i,65,1,11,Ink);
		if (i%4!=3) fill(250+7*i,65,4,6,Ink);
	}
	bevel(304,65,256,11,true);
	snprintf(t,sizeof(t),"%02X %-20.20s",v.ins,v.instrument);
	label(306,67,t);
	label(589,67,"01/01");
	fill(0,77,640,120,Ink);
	fill(0,132,640,9,Shadow);
	for (int i=0;i<12;++i) {
		int y=100+i*8;
		if (!v.rows[i][0][0]) continue;
		snprintf(t,sizeof(t),"%03d",v.row+i-4);
		label(0,y,t,White,2);
		for (int c=0;c<4;++c)
			label(64+144*c,y,v.rows[i][c],v.muted[c]?Grey:White,2);
	}
	for (int c=0;c<4;++c) {
		int x=64+c*144;
		if (v.firstTrack+c>=v.tracks) break;
		snprintf(t,sizeof(t),"%d",v.firstTrack+c);
		label(x+60,77,t,v.muted[c]?Grey:Rose);
		fill(x+142,100,2,96,Paper);
		int level=v.levels[c];
		for (int j=0;j<28 && j*18<level;++j) {
			int pen=j<12?Green:j<17?Lime:j<21?Yellow:j<25?Orange:Red;
			fill(x+91,195-2*j,16,2,pen);
			fill(x+93,195-2*j,12,1,pen+1);
		}
	}
	label(4,198,"Mem");
	snprintf(t,sizeof(t),"%7lu/%8lu",(unsigned long)AvailMem(MEMF_CHIP),(unsigned long)AvailMem(MEMF_FAST));
	label(33,198,t);
	fill(175,198,228,9,Ink);
	fill(405,198,203,9,Ink);
	label(407,198,v.title,White);
	label(612,198,"NRM");
	static UBYTE history[2][34];
	for (int side=0;side<2;++side) {
		const int x=side?280:16;
		int level=0;
		for (int c=0;c<4;++c)
			if (((v.firstTrack+c+1)&2)==side*2 && v.levels[c]>level) level=v.levels[c];
		memmove(history[side]+1,history[side],33);
		history[side][0]=level>511?32:level/16;
		for (int i=0;i<34;++i) {
			int h=history[side][i];
			fill(x+i*7,248-h,6,h,Red);
			fill(x+i*7+2,248-h,2,h,White);
		}
		fill(x-2,248,244,1,Ink);
		for (int j=0;j<30;++j) fill(x+j*8,249,1,3,Ink);
	}
	for (int x : {8,264,624}) {
		fill(x,216,2,33,Ink);
		for (int i=0;i<9;++i) fill(x,216+4*i,8,1,Ink);
	}
	struct RastPort tmp=*w->RPort;
	tmp.Layer=NULL;
	tmp.BitMap=scratch;
	const int x=(w->Width-Width)/2, y=(w->Height-Height)/2;
	if (x+Width<=w->Width && y+Height<=w->Height)
		WritePixelArray8(w->RPort,x,y,x+Width-1,y+Height-1,pixels,&tmp);
}
