// The controls are MUI objects. Only the note grid and scope use a RastPort.
namespace {
enum Pen { Ink=0, White=1, Shadow=2, Paper=3, Light=3, Red=4, Rose=6, Grey=2 };
static const UWORD defaults[]={0x000,0xccc,0x667,0x99a,0xf00,0xf88,0xfaa,0xfcc};
enum Layout { Horizontal, Vertical, Pages };
static TextFont small;
static UWORD narrow[5][96];
static ULONG narrowLoc[96];
#include "ClassicFont.inc"
#include "ClassicLogo.inc"
struct Binding { Object *object; ULONG attr, trigger; Action action; };
struct ClassicUI {
	Object *body, *pages, *orders, *bpm, *ticks, *instrument, *row, *clock, *playSong, *playBlock, *hex, *dec;
	Object *position, *block, *speed, *name, *number, *memory, *title, *scope;
	UBYTE bars[2][37];
	Object *quality, *tempoMode, *effectKeys[4];
	bool effects[4];
	Object *switches[16], *pageKeys[6], *trackKeys[5];
	Object *info, *colorIndex, *widths[4], *swatches[8], *rgb[3];
	UWORD colors[8], original[8];
	char backgrounds[8][16];
	int selected;
	bool includeInfo;
	Binding bindings[192];
	unsigned count;
	View last;
	int page;
	bool welcome;
} ui;

static Object *group(Layout layout, std::initializer_list<Object *> children, int width=0, int height=0)
{
	TagItem tags[28];
	int n=0;
	tags[n++]={MUIA_Group_Horiz,layout==Horizontal};
	tags[n++]={MUIA_Group_PageMode,layout==Pages};
	tags[n++]={MUIA_Group_Spacing,0};
	tags[n++]={MUIA_InnerTop,0};
	tags[n++]={MUIA_InnerBottom,0};
	tags[n++]={MUIA_InnerLeft,0};
	tags[n++]={MUIA_InnerRight,0};
	if (width) tags[n++]={MUIA_FixWidth,ULONG(width)};
	if (height) tags[n++]={MUIA_FixHeight,ULONG(height)};
	bool ok=children.size()+n<sizeof(tags)/sizeof(tags[0]);
	for (Object *child:children) {
		if (!child) ok=false;
		if (ok) tags[n++]={MUIA_Group_Child,ULONG(child)};
	}
	tags[n]={TAG_DONE,0};
	if (ok) return MUI_NewObjectA(MUIC_Group,tags);
	for (Object *child:children) if (child) MUI_DisposeObject(child);
	return NULL;
}

static Object *bindControl(Object *obj, Action action, ULONG attr=MUIA_Pressed, ULONG trigger=FALSE)
{
	if (!obj) return NULL;
	if (ui.count>=sizeof(ui.bindings)/sizeof(ui.bindings[0])) {
		MUI_DisposeObject(obj);
		return NULL;
	}
	ui.bindings[ui.count++]={obj,attr,trigger,action};
	return obj;
}

// MUI's KeyButton construction with a compact font and no mnemonic decoration.
// The user's ButtonFrame, selection feedback and focus handling remain native.
static Object *key(Action action,const char *label,int width=0,int height=0)
{
	const bool compact=action==Play || action==PlayBlock || action==ContinueSong || action==ContinueBlock ||
		action==Hex || action==Decimal || action==SampleFilter || action==InsertOrder ||
		action==DeleteOrder || action==InsertAdvance || action==Settings || action==Advanced ||
		(action>=History && action<=Trace);
	Object *obj=MUI_NewObject(MUIC_Text,ButtonFrame,InnerSpacing(0,0),
		MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_Background,MUII_ButtonBack,
		MUIA_Font,(ULONG)(compact?&small:font),MUIA_Text_PreParse,(ULONG)(action==Stop?"\33c\33b":"\33c"),
		MUIA_Text_SetVMax,FALSE,MUIA_Text_SetMax,FALSE,height ? MUIA_FixHeight : TAG_IGNORE,height,
		MUIA_Text_Contents,(ULONG)label,MUIA_Text_SetMin,FALSE,
		MUIA_CycleChain,TRUE,width ? MUIA_FixWidth : TAG_IGNORE,width,TAG_DONE);
	if (action>=History && action<=FromRow) ui.effectKeys[action-History]=obj;
	if (action==Play) ui.playSong=obj;
	if (action==PlayBlock) ui.playBlock=obj;
	if (action==Hex) ui.hex=obj;
	if (action==Decimal) ui.dec=obj;
	if (action>=PlayPage && action<=MiscPage) ui.pageKeys[action-PlayPage]=obj;
	if (action>=Width4 && action<=Width16) ui.widths[action-Width4]=obj;
	if (action>=Channels4 && action<=Channels8) ui.trackKeys[action-Channels4]=obj;
	return bindControl(obj,action);
}

static Object *field(const char *text,int width=0,bool inset=true)
{
	return MUI_NewObject(MUIC_Text,MUIA_Frame,inset ? MUIV_Frame_Text : MUIV_Frame_None,
		InnerSpacing(0,0),MUIA_Font,(ULONG)(!inset && *text && strlen(text)<=7 ? &small:font),MUIA_Text_PreParse,(ULONG)"\33c",
		MUIA_Text_SetVMax,FALSE,MUIA_Text_Contents,(ULONG)text,MUIA_Text_SetMin,FALSE,
		width ? MUIA_FixWidth : TAG_IGNORE,width,TAG_DONE);
}

static Object *slider(Action action,int min,int max,int initial,const char *help)
{
	const bool rgb=action>=RedLevel && action<=BlueLevel;
	return bindControl(MUI_NewObject(MUIC_Slider,MUIA_Frame,rgb?MUIV_Frame_None:MUIV_Frame_Slider,InnerSpacing(0,0),
		rgb ? MUIA_FixHeight : TAG_IGNORE,11,MUIA_Font,(ULONG)(rgb ? &small : font),MUIA_Slider_Horiz,TRUE,MUIA_Numeric_Min,min,
		(action==SetBPM || action==SetTicks)?MUIA_Numeric_Format:TAG_IGNORE,(ULONG)" ",
		MUIA_Numeric_Max,max,MUIA_Numeric_Value,initial,MUIA_ShortHelp,(ULONG)help,
		MUIA_CycleChain,TRUE,TAG_DONE),action,MUIA_Numeric_Value,MUIV_EveryTime);
}

static Object *muteKey(int channel)
{
	Object *obj=MUI_NewObject(MUIC_Rectangle,ButtonFrame,InnerSpacing(0,0),
		MUIA_FixWidth,7,MUIA_InputMode,MUIV_InputMode_Toggle,
		MUIA_Background,MUII_FILL,MUIA_ShortHelp,(ULONG)"Mute or enable track",TAG_DONE);
	ui.switches[channel]=obj;
	return bindControl(obj,Action(Mute0+channel),MUIA_Selected,MUIV_EveryTime);
}

static Object *arrow(Action action,int image,int width=18)
{
	const char *symbol=image==MUII_TapeUp?"A":image==MUII_ArrowUp?"B":
		image==MUII_ArrowDown?"C":image==MUII_TapeDown?"D":image==MUII_ArrowLeft?"E":"F";
	return bindControl(MUI_NewObject(MUIC_Text,ButtonFrame,InnerSpacing(0,0),
		MUIA_Text_SetVMax,FALSE,MUIA_Text_SetMin,FALSE,MUIA_Text_PreParse,(ULONG)"\33c",
		MUIA_Text_Contents,(ULONG)symbol,MUIA_Font,(ULONG)&arrowFont,
		MUIA_FixWidth,width,MUIA_Background,MUII_ButtonBack,
		MUIA_InputMode,MUIV_InputMode_RelVerify,TAG_DONE),action);
}

static Object *frame(Object *content,int type,int gap)
{
	if (!content) return NULL;
	return MUI_NewObject(MUIC_Group,MUIA_Frame,type,InnerSpacing(gap,0),Child,(ULONG)content,TAG_DONE);
}

static Object *playPage()
{
	ui.orders=MUI_NewObject(MUIC_List,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
		MUIA_List_ConstructHook,MUIV_List_ConstructHook_String,
		MUIA_List_DestructHook,MUIV_List_DestructHook_String,TAG_DONE);
	if (!ui.orders) return NULL;
	Object *list=MUI_NewObject(MUIC_Listview,MUIA_Listview_List,(ULONG)ui.orders,
		MUIA_Listview_ScrollerPos,MUIV_Listview_ScrollerPos_None,MUIA_FixWidth,36,TAG_DONE);
	bindControl(ui.orders,SetOrder,MUIA_List_Active,MUIV_EveryTime);
	Object *arrows=group(Vertical,{arrow(FirstOrder,MUII_TapeUp),arrow(PrevOrder,MUII_ArrowUp),
		arrow(NextOrder,MUII_ArrowDown),arrow(LastOrder,MUII_TapeDown)},18);
	Object *sequence=group(Vertical,{
		group(Horizontal,{key(IncBlock,"+"),key(DecBlock,"-")}),
		key(InsertOrder,"INS"),key(DeleteOrder,"DEL"),key(InsertAdvance,"INSv")},36);
	Object *rates=group(Horizontal,{
		ui.bpm=slider(SetBPM,1,624,125,"Tempo in beats per minute"),
		arrow(Slower,MUII_ArrowLeft),arrow(Faster,MUII_ArrowRight),
		ui.ticks=slider(SetTicks,1,32,6,"Lines per beat in MED BPM mode, otherwise ticks per line"),arrow(FewerTicks,MUII_ArrowLeft),arrow(MoreTicks,MUII_ArrowRight)});
	Object *options=group(Horizontal,{field("VOL",25,false),key(Hex,"HEX",28),key(Decimal,"DEC",28),
		key(SampleFilter,"FILTER",52),key(History,"E1",23),key(Meters,"E2",23),
		key(Trace,"E3",23),key(Settings,"STS",29),ui.tempoMode=field("BPM",28,false),ui.speed=field("125/06")});
	Object *mode=group(Vertical,{group(Horizontal,{field("CH.MODE",0,false),ui.quality=key(SplitHQ,"HQ",23)}),group(Horizontal,{
		key(Channels4,"4"),key(Channels5,"5"),key(Channels6,"6"),key(Channels7,"7"),key(Channels8,"8")})},80);
	Object *transport=group(Horizontal,{mode,key(Stop,"STOP",48,18),group(Vertical,{
		group(Horizontal,{key(Play,"PLAY SONG"),key(ContinueSong,"CONT. SONG")}),
		group(Horizontal,{group(Horizontal,{key(PlayBlock,"PLAY BLOCK"),key(FromRow,"D",18)}),key(ContinueBlock,"CONT. BLOCK")})})});
	return frame(group(Horizontal,{list,arrows,sequence,group(Vertical,{rates,options,transport})}),MUIV_Frame_Text,2);
}

static void highlight(Object *obj,bool active);
#include "MUIFiles.inc"

static Object *swatch(int i)
{
	snprintf(ui.backgrounds[i],sizeof(ui.backgrounds[i]),"2:p%lu",pen(i));
	return ui.swatches[i]=bindControl(MUI_NewObject(MUIC_Rectangle,ButtonFrame,
		InnerSpacing(0,0),MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_CycleChain,TRUE,
		MUIA_Background,(ULONG)ui.backgrounds[i],MUIA_FixHeight,10,MUIA_ShowSelState,FALSE,
		TAG_DONE),Action(Color0+i));
}

static Object *toolPages()
{
	Object *files=browser.toolbar();
	Object *blocks=group(Vertical,{
		group(Horizontal,{field("TRK",41,false),key(CutTrack,"CUT"),key(CopyTrack,"COPY"),key(PasteTrack,"PASTE"),key(InsertLine,"INS.L"),
			field("TRKS",38,false),key(Width4,"4",28),key(Width8,"8",28),key(Width12,"12",28),key(Width16,"16",28)}),
		group(Horizontal,{field("BLK",41,false),key(CutBlock,"CUT"),key(CopyBlock,"COPY"),key(PasteBlock,"PASTE"),key(DeleteLine,"DEL.L")}),
		group(Horizontal,{key(Expand,"EXPAND"),key(Shrink,"SHRINK"),key(Undo,"UNDO"),key(Redo,"REDO")})});
	Object *edit=group(Vertical,{
		group(Horizontal,{field("LINE",48,false),ui.row=slider(SetRow,0,63,0,"Cursor line"),key(PlayRow,"PLAY ROW",84)}),
		group(Horizontal,{key(InsertLine,"INSERT LINE"),key(DeleteLine,"DELETE LINE"),key(Undo,"UNDO"),key(Redo,"REDO")}),
		group(Horizontal,{key(Advanced,"ADVANCED EDIT"),key(Editor,"PATTERN EDITOR")})});
	Object *instruments=group(Vertical,{
		group(Horizontal,{key(PrevInstrument,"<",26),ui.instrument=slider(SetInstrument,1,128,1,"Instrument"),key(NextInstrument,">",26)}),
		group(Horizontal,{key(LoadInstrument,"LOAD INSTR"),key(Instruments,"EDIT INSTR"),key(Samples,"SAMPLE EDITOR")}),
		group(Horizontal,{key(SynthEditor,"SYNTH"),key(Volume,"VOLUME"),key(SampleFilter,"FILTER")})});
	Object *misc=group(Horizontal,{
		group(Vertical,{
			group(Horizontal,{field("R",14,false),ui.rgb[0]=slider(RedLevel,0,15,0,"Red")}),
			group(Horizontal,{field("G",14,false),ui.rgb[1]=slider(GreenLevel,0,15,0,"Green")}),
			group(Horizontal,{field("B",14,false),ui.rgb[2]=slider(BlueLevel,0,15,0,"Blue")}),
			group(Horizontal,{swatch(0),swatch(1),swatch(2),swatch(3),swatch(4),swatch(5),swatch(6),swatch(7)})},164),
		group(Vertical,{ui.colorIndex=field("0",0,false),key(ResetColors,"RES"),key(UndoColors,"UNDO")},42),
		group(Vertical,{
			group(Horizontal,{key(Settings,"SETTINGS"),key(Quick,"QUICK OPTIONS")}),
			group(Horizontal,{key(Optimize,"OPTIMIZE"),key(About,"ABOUT")}),
			key(Editor,"MAIN EDITOR")})});
	Object *welcome=group(Vertical,{
		field(MILKYTRACKER_VERSION_STRING,0,false),
		field("The MilkyTracker team",0,false),
		key(PlayPage,"CLICK TO CONTINUE")});
	return group(Pages,{playPage(),files,blocks,edit,instruments,misc,welcome});
}

static Object *banner(const char *text,int width=0)
{
	return MUI_NewObject(MUIC_Text,InnerSpacing(0,0),MUIA_Background,MUII_FILL,
		MUIA_Font,(ULONG)font,MUIA_Text_PreParse,(ULONG)"\33c\338",
		MUIA_Text_SetVMax,FALSE,MUIA_Text_Contents,(ULONG)text,MUIA_Text_SetMin,FALSE,
		width ? MUIA_FixWidth : TAG_IGNORE,width,TAG_DONE);
}

static Object *classicRoot()
{
	Object *head=group(Horizontal,{banner("TIMER",49),ui.clock=field("00:00",50),
		banner(MILKYTRACKER_VERSION_STRING),banner("",104)},0,14);
	Object *menu=group(Vertical,{
		group(Horizontal,{key(FilePage,"FILES"),key(MiscPage,"MISC"),key(Quit,"====")}),
		group(Horizontal,{key(PlayPage,"PLAY"),key(Volume,"VOL"),key(Instruments,"NOTES")}),
		group(Horizontal,{key(InstrumentPage,"INSTR"),key(Settings,"CONFIG"),key(SynthEditor,"SYNTH")}),
		group(Horizontal,{key(BlockPage,"BLOCK"),key(Transpose,"TRANS"),key(Samples,"SMPED")}),
		group(Horizontal,{key(EditPage,"EDIT"),key(Advanced,"RANGE"),key(Samples,"SLIST")})},174);
	ui.pages=toolPages();
	if (ui.pages) SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.page,TAG_DONE);
	Object *toolbar=frame(group(Horizontal,{ui.pages,menu},0,54),MUIV_Frame_Button,2);
	Object *switches=group(Vertical,{
		group(Horizontal,{muteKey(0),muteKey(1),muteKey(2),muteKey(3),muteKey(4),muteKey(5),muteKey(6),muteKey(7)}),
		group(Horizontal,{muteKey(8),muteKey(9),muteKey(10),muteKey(11),muteKey(12),muteKey(13),muteKey(14),muteKey(15)})},56);
	Object *status=group(Horizontal,{ui.position=field("",84),ui.block=field("",68),
		arrow(PrevTracks,MUII_ArrowLeft,15),arrow(NextTracks,MUII_ArrowRight,15),
		key(Advanced,"E",14),key(PlayRow,"SP",22),field("CHRD",34,false),switches,
		ui.number=field("",20),ui.name=field(""),arrow(PrevInstrument,MUII_ArrowLeft,14),
		arrow(NextInstrument,MUII_ArrowRight,14),field("01/01",52)},0,12);
	pattern=bindControl((Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_InputMode,MUIV_InputMode_RelVerify,
		MUIA_ShowSelState,FALSE,MUIA_Background,MUII_SHADOW,MUIA_FixHeight,120,TAG_DONE),GridSelect);
	ui.body=group(Pages,{pattern,browser.body()},640,120);
	Object *info=group(Horizontal,{ui.memory=field("",176,false),banner("",224),ui.title=banner(""),field("NRM",34)},0,11);
	ui.scope=(Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_Background,MUII_BACKGROUND,TAG_DONE);
	return group(Vertical,{head,toolbar,status,ui.body,info,ui.scope},640,256);
}

// Expand the system strike once. graphics.library can then blit a complete
// tracker row with a single Text() operation, including the highlight.
// A four-pixel fixed strike for the 12 and 16 column block layouts.
// Each octal digit is one row of three pixels plus a blank separator.
static TextFont compactGridFont;
static UWORD thinStrike[8][24];
static ULONG thinLoc[96];
static void prepareThinFont()
{
	static const char keys[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ#-?";
	static const ULONG glyphs[]={
		07555557,02622227,07117447,07117117,05557111,07447117,07447557,07112222,07557557,07557117,
		02557555,06556556,03444443,06555556,07446447,07446444,03445553,05557555,07222227,01111152,
		05556555,04444447,05777555,06775555,02555552,06556444,02555573,06556555,03442116,07222222,
		05555557,05555552,05557775,05552555,05552222,07112447,05757500,00007000,06112002
	};
	compactGridFont=*font;
	compactGridFont.tf_XSize=4;
	compactGridFont.tf_LoChar=32;
	compactGridFont.tf_HiChar=126;
	compactGridFont.tf_CharData=thinStrike;
	compactGridFont.tf_CharLoc=thinLoc;
	compactGridFont.tf_CharSpace=compactGridFont.tf_CharKern=NULL;
	compactGridFont.tf_Modulo=sizeof(thinStrike[0]);
	for (int c=0;c<96;++c) thinLoc[c]=(ULONG(c*4)<<16)|4;
	for (unsigned i=0;i<sizeof(keys)-1;++i) {
		int c=keys[i]-32;
		for (int row=0;row<7;++row)
			thinStrike[row][c/4]|=((glyphs[i]>>(18-row*3))&7)<<(13-(c%4)*4);
	}
}

static TextFont wide;
static UWORD strike[8][96];
static ULONG locations[96];
static void prepareFont()
{
	wide=*font;
	wide.tf_XSize=16;
	wide.tf_LoChar=32;
	wide.tf_HiChar=126;
	wide.tf_CharData=strike;
	wide.tf_CharLoc=locations;
	wide.tf_CharSpace=wide.tf_CharKern=NULL;
	wide.tf_Modulo=sizeof(strike[0]);
	prepareLabels();
	prepareThinFont();
	for (int c=0;c<96;++c) {
		const ULONG loc=((ULONG *)font->tf_CharLoc)[c+32-font->tf_LoChar];
		locations[c]=(ULONG(c*16)<<16)|16;
		for (int row=0; row<8; ++row) {
			UWORD mask=0;
			for (int k=0;k<8;++k) {
				unsigned bit=(loc>>16)+k;
				mask<<=2;
				if (((UBYTE *)font->tf_CharData)[row*font->tf_Modulo+bit/8] & (128>>(bit&7))) mask|=3;
			}
			strike[row][c]=mask;

		}
	}
}

static bool openClassic(bool welcome)
{
	ui=ClassicUI();
	ui.includeInfo=true;
	for (int i=History;i<=Trace;++i) ui.effects[i-History]=true;
	ui.welcome=welcome;
	ui.page=welcome ? 6 : 0;
	TextAttr attr={(STRPTR)"topaz.font",8,FS_NORMAL,FPF_ROMFONT};
	font=OpenFont(&attr);
	if (!font || font->tf_YSize!=8 || font->tf_LoChar>32 || font->tf_HiChar<127) return false;
	prepareFont();
	static UWORD pens[]={Ink,Paper,Ink,White,Shadow,Ink,White,Paper,White,Ink,White,Ink,(UWORD)~0};
	UWORD palette[]={0,0,0,0,0,0,0,0,0x090,0x0b0,0x2d0,0x7f0,0xae0,0xff2,0xfe2,0xf92};
	memcpy(palette,defaults,sizeof(defaults));
	if (!editorScreen(pens,palette,256)) return false;
	// Precompute one dithered gradient in chip RAM. One blit per visible
	// channel suffices even on the four-bit OCS screen.
	meter=AllocBitMap(16,56,GetBitMapAttr(classicScreen->RastPort.BitMap,BMA_DEPTH),BMF_CLEAR,classicScreen->RastPort.BitMap);
	if (meter) {
		RastPort rp;
		InitRastPort(&rp);
		rp.BitMap=meter;
		static const UBYTE ramp[]={8,9,10,11,12,13,14,15,Red};
		static const UBYTE bayer[]={0,4,1,5,6,2,7,3};
		for (int y=0;y<56;++y) for (int x=0;x<16;++x) {
			int k=(y*64)/55;
			int n=k/8+((k%8)>bayer[(y%2)*4+x%4]);
			SetAPen(&rp,MUIInterface::pen(ramp[n]));
			WritePixel(&rp,x,55-y);
		}
	}
	if (!show(classicRoot(),MILKYTRACKER_VERSION_STRING,classicScreen)) return false;
	for (unsigned i=0;i<ui.count;++i) {
		const Binding &b=ui.bindings[i];
		notify(b.object,b.attr,b.trigger,b.action);
	}
	static const struct { const char *key; Action action; } shortcuts[]={
		{"control f1",FilePage},{"control f2",PlayPage},{"control f3",InstrumentPage},
		{"control f4",BlockPage},{"control f5",EditPage},{"control f6",MiscPage},
		{"control numericpad 1",LastOrder},{"control numericpad 2",NextOrder},
		{"control numericpad 4",DecBlock},{"control numericpad 5",InsertAdvance},
		{"control numericpad 6",IncBlock},{"control numericpad 7",FirstOrder},
		{"control numericpad 8",PrevOrder},{"control numericpad 0",InsertOrder},
		{"control numericpad .",DeleteOrder}
	};
	for (const auto &entry:shortcuts)
		notify(window,MUIA_Window_InputEvent,(ULONG)entry.key,entry.action);
	return nativeWindow()!=NULL;
}

static void updateColors(bool apply)
{
	if (apply) mapColors(ui.colors,8);
	char number[]={char('0'+ui.selected),0};
	SetAttrs(ui.colorIndex,MUIA_Text_Contents,(ULONG)number,TAG_DONE);
	for (int c=0;c<8;++c) {
		if (windowed && apply) {
			snprintf(ui.backgrounds[c],sizeof(ui.backgrounds[c]),"2:p%lu",pen(c));
			SetAttrs(ui.swatches[c],MUIA_Background,(ULONG)ui.backgrounds[c],TAG_DONE);
		}
		if (c==ui.selected) for (int j=0;j<3;++j)
			DoMethod(ui.rgb[j],MUIM_NoNotifySet,MUIA_Numeric_Value,(ui.colors[c]>>(8-4*j))&15);
	}
}

static Action classicAction(Action action,Action fileAction=Open)
{
	if (action==FileInfo) {
		ui.includeInfo=!ui.includeInfo;
		highlight(ui.info,ui.includeInfo);
		return None;
	}
	if (action==MiscPage && ui.page!=MiscPage-PlayPage)
		memcpy(ui.original,ui.colors,sizeof(ui.colors));
	if (action>=Color0 && action<=Color7) {
		ui.selected=action-Color0;
		updateColors(false);
		return None;
	}
	if (action>=RedLevel && action<=UndoColors) {
		if (action==ResetColors || action==UndoColors)
			memcpy(ui.colors,action==ResetColors ? defaults : ui.original,sizeof(ui.colors));
		else {
			int i=action-RedLevel, shift=8-4*i;
			UWORD &color=ui.colors[ui.selected];
			color=(color&~(15<<shift))|((value(ui.rgb[i],MUIA_Numeric_Value)&15)<<shift);
		}
		updateColors(true);
		return PaletteChanged;
	}
	if (action>=Directory && action<=FormatMOD) return browser.handle(action);
	if (action==LoadInstrument && ui.page!=FilePage-PlayPage) return classicAction(FilePage,action);
	if (action==Disk) action=FilePage;
	if (action==Editor) action=EditPage;
	if (action==About || (action>=PlayPage && action<=MiscPage)) {
		SetAttrs(ui.body,MUIA_Group_ActivePage,action==FilePage?1:0,TAG_DONE);
		if (action==FilePage) browser.begin(fileAction);
	}
	if (action==About) {
		ui.welcome=true;
		ui.page=6;
		SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.page,TAG_DONE);
		return None;
	}
	if (ui.welcome) {
		ui.welcome=false;
		if (action==GridSelect) action=PlayPage;
		ui.page=0;
		SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.page,TAG_DONE);
	}
	if (action>=PlayPage && action<=MiscPage) {
		ui.page=action-PlayPage;
		SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.page,TAG_DONE);
		return None;
	}
	if (action>=History && action<=FromRow) {
		bool &enabled=ui.effects[action-History];
		enabled=!enabled;
		return None;
	}
	switch (action) {
	case PlayBlock: return ui.effects[FromRow-History] ? ContinueBlock : PlayBlock;
	case SetOrder:
		input=int(value(ui.orders,MUIA_List_Active))-2;
		if (input<0 || input>ui.last.orderCount) return None;
		break;
	case SetBPM: input=value(ui.bpm,MUIA_Numeric_Value); break;
	case SetTicks: input=value(ui.ticks,MUIA_Numeric_Value); break;
	case SetInstrument: input=value(ui.instrument,MUIA_Numeric_Value); break;
	case SetRow: input=value(ui.row,MUIA_Numeric_Value); break;
	case GridSelect: {
		struct Window *w=nativeWindow();
		int x=w->MouseX-int(WORD(value(pattern,MUIA_LeftEdge)));
		int y=w->MouseY-int(WORD(value(pattern,MUIA_TopEdge)));
		int cols=classicColumns(ui.last.tracks), cell=64/cols;
		if (x<4*cell || x>=640 || y<24 || y>=120) return None;
		int track=(x-4*cell)/(9*cell);
		if (track>=cols || ui.last.firstTrack+track>=ui.last.tracks) return None;
		input=((y-24)/8)*cols+track;
		break;
	}
	default: break;
	}
	return action;
}

static void textField(Object *obj,const char *s)
{
	SetAttrs(obj,MUIA_Text_Contents,(ULONG)s,TAG_DONE);
}

static void quiet(Object *obj,ULONG attr,ULONG n)
{
	DoMethod(obj,MUIM_NoNotifySet,attr,n);
}

static void highlight(Object *obj,bool active)
{
	SetAttrs(obj,MUIA_Text_PreParse,(ULONG)(active?"\33c\338":"\33c\332"),MUIA_Selected,active,TAG_DONE);
}

static void syncControls(const View &v,bool all)
{
	const View &old=ui.last;
	char buf[64];
	if (all || v.seconds!=old.seconds) {
		snprintf(buf,sizeof(buf),"%02d:%02d",v.seconds/60,v.seconds%60);
		textField(ui.clock,buf);
		snprintf(buf,sizeof(buf),"Mem %lu/%lu",(unsigned long)AvailMem(MEMF_CHIP),(unsigned long)AvailMem(MEMF_FAST));
		textField(ui.memory,buf);
	}
	if (all || v.playing!=old.playing || v.patternPlay!=old.patternPlay) {
		highlight(ui.playSong,v.playing && !v.patternPlay);
		highlight(ui.playBlock,v.playing && v.patternPlay);
	}
	if (all || v.decimal!=old.decimal) {
		highlight(ui.hex,!v.decimal);
		highlight(ui.dec,v.decimal);
	}
	if (all || strcmp(v.title,old.title)) textField(ui.title,v.title);
	if (all || strcmp(v.instrument,old.instrument)) textField(ui.name,v.instrument);
	if (all || v.ins!=old.ins) {
		snprintf(buf,sizeof(buf),"%02X",v.ins);
		textField(ui.number,buf);
	}
	if (all || v.block!=old.block || v.blockCount!=old.blockCount) {
		snprintf(buf,sizeof(buf),"%03d/%03d",v.block,v.blockCount-1);
		textField(ui.block,buf);
	}
	if (all || v.order!=old.order || v.orderCount!=old.orderCount) {
		snprintf(buf,sizeof(buf),"%04d/%04d",v.order+1,v.orderCount);
		textField(ui.position,buf);
	}
	bool changed=v.orderCount!=old.orderCount || memcmp(v.orders,old.orders,sizeof(v.orders));
	if (changed) {
		SetAttrs(ui.orders,MUIA_List_Quiet,TRUE,TAG_DONE);
		DoMethod(ui.orders,MUIM_List_Clear);
		for (int i=-2;i<v.orderCount+3;++i) {
			buf[0]=0;
			if (i>=0 && i<v.orderCount) snprintf(buf,sizeof(buf),"\33r\338%02d",v.orders[i]);
			DoMethod(ui.orders,MUIM_List_InsertSingle,(ULONG)buf,MUIV_List_Insert_Bottom);
		}
		SetAttrs(ui.orders,MUIA_List_Quiet,FALSE,TAG_DONE);
	}
	if (all || changed || v.order!=old.order) {
		quiet(ui.orders,MUIA_List_Active,v.order+2);
		quiet(ui.orders,MUIA_List_First,v.order);
	}
	if (all || v.bpm!=old.bpm || v.ticks!=old.ticks) {
		snprintf(buf,sizeof(buf),"%03d/%02d",v.bpm,v.ticks);
		textField(ui.speed,buf);
		quiet(ui.bpm,MUIA_Numeric_Value,v.bpm);
		quiet(ui.ticks,MUIA_Numeric_Value,v.ticks);
	}
	if (all || v.instruments!=old.instruments) quiet(ui.instrument,MUIA_Numeric_Max,v.instruments);
	if (all || v.ins!=old.ins) quiet(ui.instrument,MUIA_Numeric_Value,v.ins);
	if (all || v.rowCount!=old.rowCount) quiet(ui.row,MUIA_Numeric_Max,v.rowCount>1 ? v.rowCount-1 : 1);
	if (ui.page==EditPage-PlayPage && (all || v.row!=old.row)) quiet(ui.row,MUIA_Numeric_Value,v.row);
	for (int i=0;i<16;++i) {
		if (all || v.muted[i]!=old.muted[i] || v.tracks!=old.tracks || v.firstTrack!=old.firstTrack)
			SetAttrs(ui.switches[i],MUIA_Background,
				(v.firstTrack&~15)+i>=v.tracks ? MUII_SHADOW : v.muted[i] ? MUII_BACKGROUND : MUII_FILL,TAG_DONE);
	}
	if (all) highlight(ui.info,ui.includeInfo);
	if (all || v.tracks!=old.tracks)
		for (int i=0;i<4;++i) highlight(ui.widths[i],v.tracks==4*(i+1));
	if (all || v.soundMode!=old.soundMode)
		for (int i=0;i<5;++i) highlight(ui.trackKeys[i],i+4==v.soundMode);
	if (all || v.splitHQ!=old.splitHQ) highlight(ui.quality,v.splitHQ);
	if (all || v.splitTiming!=old.splitTiming) {
		textField(ui.tempoMode,v.splitTiming?"SPD":"BPM");
		quiet(ui.bpm,MUIA_Numeric_Max,v.splitTiming?240:624);
	}
	if (all) {
		for (int i=0;i<6;++i) highlight(ui.pageKeys[i],i==ui.page);
		for (int i=0;i<4;++i) highlight(ui.effectKeys[i],ui.effects[i]);
	}
}

static void paintGrid(RastPort &rp,const View &v,bool all)
{
	const View &old=ui.last;
	const int x=WORD(value(pattern,MUIA_LeftEdge)),y=WORD(value(pattern,MUIA_TopEdge));
	if (value(pattern,MUIA_Width)<640 || value(pattern,MUIA_Height)<120) return;
	SetDrMd(&rp,JAM2);
	const int cols=classicColumns(v.tracks), cell=64/cols, origin=4*cell, stride=9*cell;
	const int visible=v.tracks-v.firstTrack<cols ? v.tracks-v.firstTrack : cols;
	const bool header=all || v.firstTrack!=old.firstTrack || v.tracks!=old.tracks ||
	                  memcmp(v.muted,old.muted,sizeof(v.muted));
	if (header) {
		SetAPen(&rp,MUIInterface::pen(Ink));
		RectFill(&rp,x,y,x+639,y+23);
		SetFont(&rp,font);
		SetBPen(&rp,MUIInterface::pen(Ink));
		char width[4];
		snprintf(width,sizeof(width),"%d",v.tracks);
		SetAPen(&rp,MUIInterface::pen(Rose));
		for (int i=0;width[i];++i) {
			Move(&rp,x+8,y+7+8*i);
			Text(&rp,width+i,1);
		}
		for (int c=0;c<visible;++c) {
			char label[20];
			const bool mute=v.muted[(v.firstTrack&15)+c];
			snprintf(label,sizeof(label),mute && cols<16 ? "%X MUTE" : "%X",v.firstTrack+c);
			SetAPen(&rp,MUIInterface::pen(mute ? Grey : Rose));
			Move(&rp,x+8*cell-8+stride*c,y+7);
			Text(&rp,label,strlen(label));
		}
	}
	TextFont *rowFont=cols==4 ? &wide : cols==8 ? font : &compactGridFont;
	SetFont(&rp,rowFont);
	const bool lines=header || v.row!=old.row || v.block!=old.block || v.cursor!=old.cursor ||
	                 memcmp(v.rows,old.rows,sizeof(v.rows));
	if (lines || ((ui.effects[Trace-History] || ui.effects[Meters-History]) && (v.playing || old.playing))) {
		for (int i=lines ? 0 : 5;i<12;++i) {
			char line[160];
			memset(line,' ',640/cell);
			if (v.rows[i][0][0]) {
				snprintf(line,5,"%03d",v.row+i-4);
				if (line[3]==0) line[3]=' ';
				for (int c=0;c<visible;++c)
					if (v.rows[i][c][0]) memcpy(line+4+9*c,v.rows[i][c],9);
			}
			SetAPen(&rp,MUIInterface::pen(i==4 ? Light : White));
			SetBPen(&rp,MUIInterface::pen(i==4 ? Shadow : Ink));
			Move(&rp,x,y+24+i*8+rowFont->tf_Baseline);
			Text(&rp,line,640/cell);
		}
		SetAPen(&rp,MUIInterface::pen(Rose));
		for (int c=1;c<visible;++c) {
			int left=x+origin+stride*c;
			RectFill(&rp,left-1,y,left-(cols>4),y+119);
		}
		if (v.cursor>=v.firstTrack && v.cursor<v.firstTrack+visible) {
			SetAPen(&rp,MUIInterface::pen(Red));
			int edge=x+origin+stride*(v.cursor-v.firstTrack);
			RectFill(&rp,edge,y+56,edge+3*cell-1,y+56);
			RectFill(&rp,edge,y+63,edge+3*cell-1,y+63);
		}
	}
	for (int c=0;c<visible;++c) {
		if (!v.levels[c]) continue;
		const int edge=x+origin+stride*c;
		if (ui.effects[Trace-History] && c<4 && v.soundMode<=4) {
			SetAPen(&rp,MUIInterface::pen(Rose));
			for (int i=0;i<48;++i)
				WritePixel(&rp,edge+i*stride/48,y+91-v.trace[c][i]*26/32);
		}
		if (!ui.effects[Meters-History]) continue;
		int h=v.levels[c]*56/320;
		if (h>56) h=56;
		if (h && meter)
			BltBitMapRastPort(meter,0,56-h,&rp,edge+cell*23/4,y+120-h,cell,h,0xc0);
	}
}

static void paintScope(RastPort &rp,const View &v,bool all)
{
	if (!all && (!ui.effects[0] || (!v.playing && !ui.last.playing))) return;
	int x=WORD(value(ui.scope,MUIA_LeftEdge)),y=WORD(value(ui.scope,MUIA_TopEdge));
	int width=value(ui.scope,MUIA_Width),height=value(ui.scope,MUIA_Height);
	if (height<10 || width<64) return;
	SetBPen(&rp,MUIInterface::pen(Paper));
	if (all || !v.playing) {
		memset(ui.bars,0,sizeof(ui.bars));
		SetAPen(&rp,MUIInterface::pen(Paper));
		RectFill(&rp,x,y,x+width-1,y+height-1);
		SetAPen(&rp,MUIInterface::pen(Ink));
		int bottom=y+height-8;
		for (int edge : {x+14,x+width/2-8,x+width/2+8,x+width-15})
			RectFill(&rp,edge,y+7,edge,bottom);
		for (int t=y+7;t<=bottom;t+=4) {
			RectFill(&rp,x+6,t,x+14,t);
			RectFill(&rp,x+width/2-8,t,x+width/2+8,t);
			RectFill(&rp,x+width-15,t,x+width-7,t);
		}
		RectFill(&rp,x+14,bottom,x+width-15,bottom);
		for (int i=14;i<width-14;i+=8)
			RectFill(&rp,x+i,bottom,x+i,bottom+3);
	}
	if (!v.playing || !ui.effects[0]) return;
	for (int side=0;side<2;++side) {
		int level=0;
		for (int c=0;c<16;++c)
			if (((c+1)&2)==side*2 && v.levels[c]>level) level=v.levels[c];
		int left=side ? x+width/2+9 : x+15,bottom=y+height-9;
		// Redraw changed columns from levels. Never scroll the live screen:
		// that also moves the axis, pointer damage and partially exposed pixels.
		UBYTE *bars=ui.bars[side];
		if (all || !ui.last.playing) memset(bars,0,37);
		int next=level*(height-16)/512;
		if (next>height-16) next=height-16;
		for (int j=0;j<37;++j) {
			int old=bars[j];
			bars[j]=next;
			if (old!=next) {
				int px=left+j*8;
				if (old>next) {
					SetAPen(&rp,MUIInterface::pen(Paper));
					RectFill(&rp,px,bottom-old+1,px+7,bottom-next);
				} else {
					SetAPen(&rp,MUIInterface::pen(Red));
					RectFill(&rp,px,bottom-next+1,px+7,bottom-old);
					SetAPen(&rp,MUIInterface::pen(Rose));
					RectFill(&rp,px+2,bottom-next+1,px+5,bottom-old);
					SetAPen(&rp,MUIInterface::pen(White));
					RectFill(&rp,px+3,bottom-next+1,px+4,bottom-old);
				}
			}
			next=old;
		}
	}
}

static void paintWelcome(RastPort &rp)
{
	const int x=WORD(value(pattern,MUIA_LeftEdge)), y=WORD(value(pattern,MUIA_TopEdge));
	const int width=value(pattern,MUIA_Width), height=value(pattern,MUIA_Height);
	SetAPen(&rp,MUIInterface::pen(Ink));
	RectFill(&rp,x,y,x+width-1,y+height-1);
	const int w=sizeof(logo[0])*4, h=sizeof(logo)/sizeof(logo[0]);
	if (width<w || height<h) return;
	const int left=x+(width-w)/2, top=y+(height-h)/2;
	const UBYTE pens[]={Ink,Shadow,Paper,White};
	for (int r=0;r<h;++r) {
		int start=0, pen=Ink;
		for (int i=0;i<=w;++i) {
			int next=i==w ? Ink : pens[(logo[r][i/4]>>(6-2*(i%4)))&3];
			if (next==pen) continue;
			if (pen!=Ink) {
				SetAPen(&rp,MUIInterface::pen(pen));
				RectFill(&rp,left+start,top+r,left+i-1,top+r);
			}
			start=i;
			pen=next;
		}
	}
}

static void paintClassic(const View &v,bool all)
{
	struct Window *w=nativeWindow();
	if (!w) return;
	syncControls(v,all);
	ULONG flags=all ? MADF_DRAWOBJECT : MADF_DRAWUPDATE;
	if (ui.page!=FilePage-PlayPage && (!ui.welcome || all))
		MUI_Redraw(pattern,flags);
	if (all || v.playing || ui.last.playing) MUI_Redraw(ui.scope,flags);
	ui.last=v;
}
} // namespace
