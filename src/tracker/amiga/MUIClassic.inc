// The controls are MUI objects. Only the note grid and scope use a RastPort.
namespace {
enum Pen { Ink=0, White=1, Shadow=2, Paper=3, Light=3, Red=4, Rose=6, Grey=2 };
static const UWORD defaults[]={0x000,0xccc,0x667,0x99a,0xf00,0xf88,0xfaa,0xfcc};
enum Layout { Horizontal, Vertical, Pages };
static TextFont small,heading,sideArrowFont,captionFont;
static UBYTE titleStrike[12][96];
static ULONG titleLoc[96];
static UWORD narrow[5][96];
static ULONG narrowLoc[96];
#include "ClassicFont.inc"
#include "ClassicLogo.inc"
struct Binding { Object *object; ULONG attr, trigger; Action action; };
struct ClassicUI {
	Object *body, *pages, *orders[5], *entry, *space, *chord, *octave, *bpm, *ticks, *instrument, *row, *clock, *playSong, *playBlock, *hex, *dec;
	Object *position, *positions, *block, *blocks, *speed, *length, *name, *number, *memory, *title, *scope;
	UBYTE bars[2][43];
	Object *quality, *tempoMode, *filter, *instrumentFilter, *stSlides, *effectKeys[4];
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
		action==DeleteOrder || action==InsertAdvance || action==ToggleSTSlides || action==ToggleTempoMode ||
		action==Open || action==Save || action==SaveInstrument || action==LoadInstrument ||
		action==LoadSample || action==SaveSample || action==Rescan || action==Settings || action==Advanced ||
		(action>=History && action<=Trace);
	TextFont *face=action==FileInfo || action==ToggleChord ? &captionFont : compact ? &small : font;
	Object *obj=MUI_NewObject(MUIC_Text,ButtonFrame,InnerSpacing(0,0),
		MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_Background,MUII_ButtonBack,
		MUIA_Font,(ULONG)face,MUIA_Text_PreParse,(ULONG)(action==Stop?"\33c\33b":"\33c"),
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

static Object *field(const char *text,int width=0,bool inset=true,bool left=false,TextFont *face=NULL)
{
	if (!face) face=!inset && *text && strlen(text)<=7 ? &small : font;
	return MUI_NewObject(MUIC_Text,MUIA_Frame,inset ? MUIV_Frame_Text : MUIV_Frame_None,
		InnerSpacing(0,0),MUIA_Font,(ULONG)face,MUIA_Text_PreParse,(ULONG)(left?"\33l":"\33c"),
		MUIA_Text_SetVMax,FALSE,MUIA_Text_Contents,(ULONG)text,MUIA_Text_SetMin,FALSE,
		width ? MUIA_FixWidth : TAG_IGNORE,width,TAG_DONE);
}

static Object *slider(Action action,int min,int max,int initial,const char *help)
{
	const bool rgb=action>=RedLevel && action<=BlueLevel;
	const bool rate=action==SetBPM || action==SetTicks;
	return bindControl(MUI_NewObject(MUIC_Slider,MUIA_Frame,rate || rgb ? MUIV_Frame_None : MUIV_Frame_Slider,
		MUIA_Background,rate ? MUII_SHADOWFILL : MUII_BACKGROUND,InnerSpacing(0,0),
		rgb ? MUIA_FixHeight : TAG_IGNORE,11,MUIA_Font,(ULONG)(rgb ? &small : font),MUIA_Slider_Horiz,TRUE,MUIA_Numeric_Min,min,
		rate?MUIA_Numeric_Format:TAG_IGNORE,(ULONG)"",
		MUIA_Numeric_Max,max,MUIA_Numeric_Value,initial,MUIA_ShortHelp,(ULONG)help,
		MUIA_CycleChain,TRUE,TAG_DONE),action,MUIA_Numeric_Value,MUIV_EveryTime);
}

static Object *muteKey(int channel)
{
	Object *obj=MUI_NewObject(MUIC_Rectangle,ButtonFrame,InnerSpacing(0,0),
		MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,
		MUIA_Background,MUII_FILL,MUIA_ShortHelp,(ULONG)"Mute or enable track",TAG_DONE);
	ui.switches[channel]=obj;
	return bindControl(obj,Action(Mute0+channel));
}

static Object *arrow(Action action,int image,int width=18)
{
	const char *symbol=image==MUII_TapeUp?"A":image==MUII_ArrowUp?"B":
		image==MUII_ArrowDown?"C":image==MUII_TapeDown?"D":image==MUII_ArrowLeft?"E":"F";
	return bindControl(MUI_NewObject(MUIC_Text,ButtonFrame,InnerSpacing(0,0),
		MUIA_Text_SetVMax,FALSE,MUIA_Text_SetMin,FALSE,MUIA_Text_PreParse,(ULONG)"\33c",
		MUIA_Text_Contents,(ULONG)symbol,MUIA_Font,(ULONG)(width<16 ? &sideArrowFont : &arrowFont),
		MUIA_FixWidth,width,MUIA_Background,MUII_ButtonBack,
		MUIA_InputMode,MUIV_InputMode_RelVerify,TAG_DONE),action);
}

// Use the original panel's coordinate system at layout time. Native MUI
// gadgets still own their frames, input, labels and redraws.
struct ClassicSlot {
	Object *object;
	WORD x,y,w,h;
};
template<unsigned Capacity>
struct ClassicPanel {
	Hook hook;
	ClassicSlot slots[Capacity];
	unsigned count;
	WORD width,height;

	static ULONG layout(Hook *hook,Object *,MUI_LayoutMsg *msg)
	{
		auto &panel=*static_cast<ClassicPanel *>(hook->h_Data);
		if (msg->lm_Type==MUILM_MINMAX) {
			const WORD w=panel.width,h=panel.height;
			msg->lm_MinMax={w,h,w,h,w,h};
			return 0;
		}
		if (msg->lm_Type!=MUILM_LAYOUT) return MUILM_UNKNOWN;
		for (unsigned i=0;i<panel.count;++i) {
			auto &s=panel.slots[i];
			MUI_Layout(s.object,s.x,s.y,s.w,s.h,0);
		}
		return TRUE;
	}

	// The origin is the inner edge of the native frame in screen coordinates.
	Object *make(int x,int y,int w,int h,std::initializer_list<ClassicSlot> children,int frame=MUIV_Frame_None)
	{
		width=w;
		height=h;
		count=0;
		hook={};
#ifdef __amigaos4__
		hook.h_Entry=(HOOKFUNC)layout;
#else
		hook.h_Entry=(HOOKFUNC)HookEntry;
		hook.h_SubEntry=(HOOKFUNC)layout;
#endif
		hook.h_Data=this;
		TagItem tags[Capacity+6]={{MUIA_Group_LayoutHook,(ULONG)&hook},
			{MUIA_InnerTop,0},{MUIA_InnerBottom,0},{MUIA_InnerLeft,0},{MUIA_InnerRight,0}};
		for (auto s:children) {
			if (!s.object || count==Capacity) {
				for (auto &child:children) if (child.object) MUI_DisposeObject(child.object);
				return NULL;
			}
			s.x-=x;
			s.y-=y;
			tags[5+count]={MUIA_Group_Child,(ULONG)s.object};
			slots[count++]=s;
		}
		// Inside a scrolling Virtgroup, MUI 3.8 can clip almost all children
		// of a framed layout hook. Let an ordinary parent own the frame.
		Object *panel=MUI_NewObjectA(MUIC_Group,tags);
		if (!panel || frame==MUIV_Frame_None) return panel;
		return MUI_NewObject(MUIC_Group,MUIA_Frame,frame,InnerSpacing(0,0),Child,(ULONG)panel,TAG_DONE);
	}
};

static Object *orderRow(int index)
{
	// The edit position stays in the middle even at either end of the list.
	Object *row=MUI_NewObject(MUIC_Text,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
		MUIA_Text_PreParse,(ULONG)"\33r\338",MUIA_Text_Contents,(ULONG)"",
		MUIA_Text_SetMin,FALSE,MUIA_Text_SetVMax,FALSE,
		MUIA_Background,index==2?MUII_SHADOW:MUII_BACKGROUND,
		MUIA_InputMode,MUIV_InputMode_RelVerify,TAG_DONE);
	return ui.orders[index]=bindControl(row,Action(OrderAbove2+index));
}

static Object *playPage()
{
	static ClassicPanel<48> panel;
	static ClassicPanel<5> sequence;
	static ClassicPanel<3> tempo;
	Object *readout=tempo.make(395,34,61,9,{
		{ui.speed=field("",0,false),398,35,24,8},
		{field("/",0,false,false,font),426,35,8,8},
		{ui.length=field("",0,false),437,35,16,8}
	},MUIV_Frame_Text);
	// Right-aligned order numbers start at x=30 with baselines 27..59.
	Object *orders=sequence.make(14,21,32,40,{
		{orderRow(0),14,21,32,8},{orderRow(1),14,29,32,8},{orderRow(2),14,37,32,8},
		{orderRow(3),14,45,32,8},{orderRow(4),14,53,32,8}
	},MUIV_Frame_Text);
	return panel.make(10,18,448,44,{
		{orders,12,20,36,42},
		{arrow(FirstOrder,MUII_TapeUp),48,19,20,11},
		{arrow(PrevOrder,MUII_ArrowUp),48,30,20,10},
		{arrow(NextOrder,MUII_ArrowDown),48,41,20,10},
		{arrow(LastOrder,MUII_TapeDown),48,52,20,11},
		{key(IncBlock,"+"),68,19,18,10},{key(DecBlock,"-"),86,19,18,10},
		{key(InsertOrder,"INS"),68,29,36,11},{key(DeleteOrder,"DEL"),68,40,36,11},
		{key(InsertAdvance,"INSv"),68,51,36,11},
		{ui.bpm=slider(SetBPM,1,240,125,"Tempo in BPM or MED speed units"),105,18,189,15},
		{arrow(Slower,MUII_ArrowLeft),294,18,18,15},{arrow(Faster,MUII_ArrowRight),312,18,18,15},
		{ui.ticks=slider(SetTicks,1,32,6,"Lines per beat in MED BPM mode, otherwise ticks per line"),330,18,92,15},
		{arrow(FewerTicks,MUII_ArrowLeft),422,18,18,15},{arrow(MoreTicks,MUII_ArrowRight),440,18,18,15},
		{field("VOL",0,false),105,33,27,11},{key(Hex,"HEX"),132,33,30,11},
		{key(Decimal,"DEC"),162,33,30,11},{ui.filter=key(SampleFilter,"FILTER"),192,33,51,11},
		{key(History,"E1"),243,33,26,11},{key(Meters,"E2"),269,33,26,11},
		{key(Trace,"E3"),295,33,26,11},{ui.stSlides=key(ToggleSTSlides,"STS"),321,33,30,11},
		{ui.tempoMode=key(ToggleTempoMode,"BPM"),357,33,36,11},{readout,393,33,65,11},
		{field("CH.MODE:",0,false,false,&captionFont),105,44,50,9},{ui.quality=key(SplitHQ,"HQ"),155,44,26,9},
		{key(Channels4,"4"),106,53,15,9},{key(Channels5,"5"),121,53,15,9},
		{key(Channels6,"6"),136,53,15,9},{key(Channels7,"7"),151,53,15,9},
		{key(Channels8,"8"),166,53,15,9},{key(Stop,"STOP"),183,44,48,18},
		{key(Play,"PLAY SONG"),231,44,113,9},{key(ContinueSong,"CONT. SONG"),344,44,114,9},
		{key(PlayBlock,"PLAY BLOCK"),231,53,95,9},{key(FromRow,"D"),326,53,18,9},
		{key(ContinueBlock,"CONT. BLOCK"),344,53,114,9}
	},MUIV_Frame_Text);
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
		group(Horizontal,{key(SynthEditor,"SYNTH"),key(Volume,"VOLUME"),ui.instrumentFilter=key(SampleFilter,"FILTER")})});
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

static Object *banner(const char *text,int width=0,bool inset=false,bool logo=false)
{
	return MUI_NewObject(MUIC_Text,InnerSpacing(0,0),MUIA_Background,MUII_FILL,
		MUIA_Frame,inset?MUIV_Frame_Text:MUIV_Frame_None,
		MUIA_Font,(ULONG)(logo ? &heading : font),MUIA_Text_PreParse,(ULONG)(inset?"\33l\338":"\33c\338"),
		MUIA_Text_SetVMax,FALSE,MUIA_Text_Contents,(ULONG)text,MUIA_Text_SetMin,FALSE,
		width ? MUIA_FixWidth : TAG_IGNORE,width,TAG_DONE);
}

static Object *classicRoot()
{
	static ClassicPanel<6> root;
	static ClassicPanel<16> toolbar;
	static ClassicPanel<28> status;
	static ClassicPanel<4> info;
	Object *head=group(Horizontal,{banner("TIMER",50),ui.clock=field("00:00",48),
		banner(MILKYTRACKER_VERSION_STRING,0,false,true),banner("",98)});
	ui.pages=toolPages();
	if (ui.pages) SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.page,TAG_DONE);
	Object *top=toolbar.make(2,14,636,49,{
		{ui.pages,8,17,452,46},
		{key(FilePage,"FILES"),462,15,58,10},{key(MiscPage,"MISC"),520,15,58,10},{key(Quit,"===="),578,15,58,10},
		{key(PlayPage,"PLAY"),462,25,58,10},{key(Volume,"VOL"),520,25,58,10},{key(Instruments,"NOTES"),578,25,58,10},
		{key(InstrumentPage,"INSTR"),462,35,58,10},{key(Settings,"CONFIG"),520,35,58,10},{key(SynthEditor,"SYNTH"),578,35,58,10},
		{key(BlockPage,"BLOCK"),462,45,58,10},{key(Transpose,"TRANS"),520,45,58,10},{key(Samples,"SMPED"),578,45,58,10},
		{key(EditPage,"EDIT"),462,55,58,10},{key(Advanced,"RANGE"),520,55,58,10},{key(Samples,"SLIST"),578,55,58,10}
	},MUIV_Frame_Button);
	// These counters have independent number origins, with more room
	// around the slash than a single monospaced string provides.
	static ClassicPanel<3> position,block;
	Object *orderCount=position.make(6,66,79,9,{
		{ui.position=field("",0,false),6,67,32,8},
		{field("/",0,false,false,font),40,67,8,8},
		{ui.positions=field("",0,false),50,67,32,8}
	},MUIV_Frame_Text);
	Object *blockCount=block.make(89,66,64,9,{
		{ui.block=field("",0,false),90,67,24,8},
		{field("/",0,false,false,font),116,67,8,8},
		{ui.blocks=field("",0,false),126,67,24,8}
	},MUIV_Frame_Text);
	Object *strip=status.make(0,64,640,13,{
		{orderCount,4,65,83,11},{blockCount,87,65,68,11},
		{ui.octave=key(CycleOctave,"12"),155,65,22,11},{ui.entry=key(ToggleEntry,"E"),177,65,14,11},
		{ui.space=key(AutoSpace,"SP"),191,65,22,11},{ui.chord=key(ToggleChord,"CHRD"),213,65,35,11},
		{muteKey(0),248,64,7,6},{muteKey(1),255,64,7,6},{muteKey(2),262,64,7,6},{muteKey(3),269,64,7,6},
		{muteKey(4),276,64,7,6},{muteKey(5),283,64,7,6},{muteKey(6),290,64,7,6},{muteKey(7),297,64,7,6},
		{muteKey(8),248,70,7,6},{muteKey(9),255,70,7,6},{muteKey(10),262,70,7,6},{muteKey(11),269,70,7,6},
		{muteKey(12),276,70,7,6},{muteKey(13),283,70,7,6},{muteKey(14),290,70,7,6},{muteKey(15),297,70,7,6},
		{ui.number=field(""),304,65,20,11},
		{ui.name=field("",0,true,true),324,65,237,11},
		{arrow(PrevInstrument,MUII_ArrowLeft,13),561,65,13,11},
		{arrow(NextInstrument,MUII_ArrowRight,13),574,65,13,11},{field("01/01"),587,65,49,11}
	});
	pattern=bindControl((Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_InputMode,MUIV_InputMode_RelVerify,
		MUIA_ShowSelState,FALSE,MUIA_Background,MUII_SHADOW,MUIA_FixHeight,ClassicGrid::Height,TAG_DONE),GridSelect);
	ui.body=group(Pages,{pattern,browser.body()},ClassicGrid::Width,ClassicGrid::Height);
	Object *bottom=info.make(0,197,640,11,{
		{ui.memory=field("",0,true,true),0,197,176,11},{banner("",0,true),176,197,228,11},
		{ui.title=banner("",0,true),404,197,202,11},{field("NRM"),606,197,34,11}
	});
	ui.scope=(Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_Background,MUII_BACKGROUND,TAG_DONE);
	return root.make(0,0,640,256,{
		{head,0,0,640,13},{top,0,13,640,51},{strip,0,64,640,13},
		{ui.body,0,ClassicGrid::Top,ClassicGrid::Width,ClassicGrid::Height},{bottom,0,197,640,11},{ui.scope,0,208,640,48}
	});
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
	sideArrowFont=arrowFont;
	sideArrowFont.tf_XSize=8;
	heading=*font;
	heading.tf_LoChar=32;
	heading.tf_HiChar=126;
	heading.tf_CharData=titleStrike;
	heading.tf_CharLoc=titleLoc;
	heading.tf_CharSpace=heading.tf_CharKern=NULL;
	heading.tf_Modulo=sizeof(titleStrike[0]);
	heading.tf_YSize=12;
	heading.tf_Baseline=10;
	prepareThinFont();
	for (int c=0;c<96;++c) {
		const ULONG loc=((ULONG *)font->tf_CharLoc)[c+32-font->tf_LoChar];
		locations[c]=(ULONG(c*16)<<16)|16;
		titleLoc[c]=(ULONG(c*8)<<16)|8;
		for (int row=0; row<8; ++row) {
			UWORD mask=0;
			UBYTE bits=0;
			for (int k=0;k<8;++k) {
				unsigned bit=(loc>>16)+k;
				mask<<=2;
				if (((UBYTE *)font->tf_CharData)[row*font->tf_Modulo+bit/8] & (128>>(bit&7))) {
					mask|=3;
					bits|=128>>k;
				}
			}
			strike[row][c]=mask;
			for (int y=row*3/2;y<(row+1)*3/2;++y) titleStrike[y][c]=bits;
		}
		// Centre the ROM glyph in the v4 16-pixel cell. The normal face
		// leaves two pixels on each side, with narrower 1 and dash.
		int ch=c+32;
		int bearing=(ch=='4' || ch=='#') ? 1 : ch=='1' ? 4 : ch=='-' ? 3 : 2;
		unsigned ink=0;
		for (int r=0;r<8;++r) ink|=strike[r][c];
		if (!ink) continue;
		int first=0,last=15;
		while (!(ink&(0x8000>>first))) ++first;
		while (!(ink&(0x8000>>last))) --last;
		int width=16-2*bearing;
		for (int r=0;r<8;++r) {
			UWORD original=strike[r][c], adjusted=0;
			for (int i=0;i<width;++i) {
				int src=first+((2*i+1)*(last-first+1))/(2*width);
				if (original&(0x8000>>src)) adjusted|=0x8000>>(i+bearing+(ch=='D'));
			}
			strike[r][c]=adjusted;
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
		if (action==EditPage && !ui.last.medKeys && !ui.last.entry) return ToggleEntry;
		return None;
	}
	if (action>=History && action<=FromRow) {
		bool &enabled=ui.effects[action-History];
		enabled=!enabled;
		return None;
	}
	if (action>=OrderAbove2 && action<=OrderBelow2) {
		input=ui.last.order+int(action-OrderCenter);
		return input>=0 && input<=ui.last.orderCount ? SetOrder : None;
	}
	switch (action) {
	case PlayBlock: return ui.effects[FromRow-History] ? ContinueBlock : PlayBlock;
	case SetBPM: input=value(ui.bpm,MUIA_Numeric_Value); break;
	case SetTicks: input=value(ui.ticks,MUIA_Numeric_Value); break;
	case SetInstrument: input=value(ui.instrument,MUIA_Numeric_Value); break;
	case SetRow: input=value(ui.row,MUIA_Numeric_Value); break;
	case GridSelect: {
		struct Window *w=nativeWindow();
		int x=w->MouseX-int(WORD(value(pattern,MUIA_LeftEdge)));
		int y=w->MouseY-int(WORD(value(pattern,MUIA_TopEdge)));
		input=ClassicGrid(ui.last.tracks).hit(x,y,ui.last.tracks-ui.last.firstTrack);
		if (input<0) return None;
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
	if (all || v.filter!=old.filter) {
		highlight(ui.filter,v.filter);
		highlight(ui.instrumentFilter,v.filter);
	}
	if (all || v.stSlides!=old.stSlides) highlight(ui.stSlides,v.stSlides);
	if (all || v.decimal!=old.decimal) {
		highlight(ui.hex,!v.decimal);
		highlight(ui.dec,v.decimal);
	}
	if (all || strcmp(v.title,old.title)) textField(ui.title,v.title);
	if (all || strcmp(v.instrument,old.instrument)) textField(ui.name,v.instrument);
	if (all || v.ins!=old.ins) {
		buf[0]=ClassicGrid::instrumentDigit(v.ins>>5);
		buf[1]=ClassicGrid::instrumentDigit(v.ins);
		buf[2]=0;
		textField(ui.number,buf);
	}
	auto number=[&](Object *obj,int current,int previous,const char *format) {
		if (!all && current==previous) return;
		snprintf(buf,sizeof(buf),format,current);
		textField(obj,buf);
	};
	number(ui.block,v.block,old.block,"%03d");
	number(ui.blocks,v.blockCount-1,old.blockCount-1,"%03d");
	number(ui.position,v.order+1,old.order+1,"%04d");
	number(ui.positions,v.orderCount,old.orderCount,"%04d");
	if (all || v.orderCount!=old.orderCount || v.order!=old.order || memcmp(v.orders,old.orders,sizeof(v.orders))) {
		for (int i=0;i<5;++i) {
			int pos=v.order+i-2;
			buf[0]=0;
			if (pos>=0 && pos<v.orderCount) snprintf(buf,sizeof(buf),"%02d",v.orders[pos]);
			textField(ui.orders[i],buf);
		}
	}
	if (all || v.octave!=old.octave) {
		snprintf(buf,sizeof(buf),"%d%d",v.octave,v.octave+1);
		textField(ui.octave,buf);
	}
	if (all || v.entry!=old.entry) highlight(ui.entry,v.entry);
	if (all || v.step!=old.step) highlight(ui.space,v.step!=0);
	if (all || v.chord!=old.chord) highlight(ui.chord,v.chord);
	if (all || v.spd!=old.spd) textField(ui.tempoMode,v.spd?"SPD":"BPM");
	if (all || (v.bpm>240)!=(old.bpm>240)) quiet(ui.bpm,MUIA_Numeric_Max,v.bpm>240?624:240);
	if (all || v.spd!=old.spd || v.bpm!=old.bpm || v.ticks!=old.ticks) {
		number(ui.speed,v.bpm,old.bpm,"%03d");
		number(ui.length,v.ticks,v.spd!=old.spd?-1:old.ticks,v.spd?"%02X":"%02d");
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
	if (all) {
		for (int i=0;i<6;++i) highlight(ui.pageKeys[i],i==ui.page);
		for (int i=0;i<4;++i) highlight(ui.effectKeys[i],ui.effects[i]);
	}
}

static void paintGrid(RastPort &rp,const View &v,bool all)
{
	const View &old=ui.last;
	const int x=WORD(value(pattern,MUIA_LeftEdge)),y=WORD(value(pattern,MUIA_TopEdge));
	const ClassicGrid grid(v.tracks);
	if (value(pattern,MUIA_Width)<grid.Width || value(pattern,MUIA_Height)<grid.Height) return;
	const int visible=std::min(grid.columns,v.tracks-v.firstTrack);
	const bool rebuild=all || v.firstTrack!=old.firstTrack || v.tracks!=old.tracks ||
		v.cursor!=old.cursor || memcmp(v.muted,old.muted,sizeof(v.muted));
	const bool lines=rebuild || v.row!=old.row || v.block!=old.block ||
	                 memcmp(v.rows,old.rows,sizeof(v.rows));
	const bool signals=(ui.effects[Trace-History] || ui.effects[Meters-History]) &&
	                   (v.playing || old.playing);
	if (!lines && !signals) return;

	// Plane zero carries all 15 text rows, including the rows underneath
	// the labels. On the private screen the upper planes need no scrolling.
	// Workbench pens do not have a predictable bit pattern.
	const int lower=grid.Center+1;
	const bool overlay=rebuild || windowed;
	int start=lines ? 0 : lower;
	SetDrMd(&rp,JAM2);
	if (!overlay && lines) {
		SetWriteMask(&rp,1);
		int delta=v.row-old.row;
		if (delta>0 && delta<lower && v.block==old.block &&
		    !memcmp(v.rows,old.rows+delta,(lower-delta)*sizeof(v.rows[0]))) {
			start=lower-delta;
			ClipBlit(&rp,x,y+delta*8,&rp,x,y,grid.Width,start*8,0xc0);
		}
	}
	TextFont *rowFont=grid.columns==4 ? &wide : grid.columns==8 ? font : &compactGridFont;
	SetFont(&rp,rowFont);
	for (int i=start;i<grid.Rows;++i) {
		if (i==lower && !windowed) SetWriteMask(&rp,0xff);
		char line[160];
		memset(line,' ',grid.Width/grid.cell);
		if (v.rows[i][0][0]) {
			snprintf(line,5,"%03d",v.row+i-grid.Center);
			line[3]=' ';
			for (int c=0;c<visible;++c)
				if (v.rows[i][c][0]) memcpy(line+4+9*c,v.rows[i][c],9);
		}
		SetAPen(&rp,pen(i==grid.Center ? Light : White));
		SetBPen(&rp,pen(i==grid.Center ? Shadow : Ink));
		Move(&rp,x,y+i*8+rowFont->tf_Baseline);
		Text(&rp,line,grid.Width/grid.cell);
	}

	SetDrMd(&rp,JAM1);
	if (!windowed) SetWriteMask(&rp,6);
	if (overlay && lines) {
		SetFont(&rp,font);
		SetAPen(&rp,pen(Rose));
		// The units digit is on the second baseline. Only double-digit
		// widths have a character on the first baseline.
		char width[4];
		int digits=snprintf(width,sizeof(width),"%d",v.tracks);
		for (int i=0;i<digits && i<2;++i) {
			Move(&rp,x+grid.origin-8,y+14-8*(digits-1-i));
			Text(&rp,width+i,1);
		}
		for (int c=0;c<visible;++c) {
			char label[4];
			snprintf(label,sizeof(label),"%X",v.firstTrack+c);
			SetAPen(&rp,pen(v.muted[(v.firstTrack&15)+c] ? Grey : Rose));
			Move(&rp,x+grid.label(c),y+6);
			Text(&rp,label,strlen(label));
		}
	}
	SetAPen(&rp,pen(Rose));
	const int top=overlay && lines ? y : y+lower*8;
	for (int c=1;c<visible;++c) {
		int left=x+grid.divider(c);
		RectFill(&rp,left,top,left+(grid.columns==4),y+grid.Height-1);
	}
	if (v.cursor>=v.firstTrack && v.cursor<v.firstTrack+visible) {
		int left=x+grid.left(v.cursor-v.firstTrack),right=left+3*grid.cell;
		if (!windowed) SetWriteMask(&rp,4);
		SetAPen(&rp,pen(Red));
		if (overlay && lines) {
			RectFill(&rp,left,y+grid.CursorTop,right,y+grid.CursorTop);
			RectFill(&rp,left,y+grid.CursorTop+1,left,y+grid.CursorBottom-1);
			RectFill(&rp,right,y+grid.CursorTop+1,right,y+grid.CursorBottom-1);
		}
		// The bottom edge overlaps the first row refreshed under the meters.
		RectFill(&rp,left,y+grid.CursorBottom,right,y+grid.CursorBottom);
	}
	if (!windowed) SetWriteMask(&rp,0xff);
	for (int c=0;c<visible;++c) {
		if (!v.levels[c]) continue;
		if (ui.effects[Trace-History] && c<4 && v.soundMode<=4) {
			SetAPen(&rp,pen(Rose));
			for (int i=0;i<48;++i)
				WritePixel(&rp,x+grid.left(c)+i*grid.stride/48,y+91-v.trace[c][i]*26/32);
		}
		if (!ui.effects[Meters-History]) continue;
		int h=v.levels[c]*56/320;
		if (h>56) h=56;
		if (h && meter)
			BltBitMapRastPort(meter,0,56-h,&rp,x+grid.meter(c),y+grid.Height-h,grid.cell,h,0xc0);
	}
}

static void paintScope(RastPort &rp,const View &v,bool all)
{
	if (!all && (!ui.effects[0] || (!v.playing && !ui.last.playing))) return;
	int x=WORD(value(ui.scope,MUIA_LeftEdge)),y=WORD(value(ui.scope,MUIA_TopEdge));
	int width=value(ui.scope,MUIA_Width),height=value(ui.scope,MUIA_Height);
	if (height<48 || width<640) return;
	SetBPen(&rp,MUIInterface::pen(Paper));
	if (all || !v.playing) {
		memset(ui.bars,0,sizeof(ui.bars));
		SetAPen(&rp,MUIInterface::pen(Paper));
		RectFill(&rp,x,y,x+width-1,y+height-1);
		SetAPen(&rp,MUIInterface::pen(Ink));
		// v4 uses unequal scales, with a 16-pixel gap between them.
		const int bottom=y+40;
		for (int edge : {14,264,278,624}) RectFill(&rp,x+edge,y+8,x+edge+1,bottom);
		for (int t=y+8;t<bottom;t+=4) {
			RectFill(&rp,x+8,t,x+13,t);
			RectFill(&rp,x+264,t,x+279,t);
			RectFill(&rp,x+626,t,x+631,t);
		}
		RectFill(&rp,x+14,bottom,x+265,bottom);
		RectFill(&rp,x+278,bottom,x+625,bottom);
		for (int i=16;i<620;i+=8) {
			if (i==264 || i==272) continue;
			RectFill(&rp,x+i,bottom+1,x+i,bottom+(i>=280 && (i-280)%96==0 ? 5 : 3));
			RectFill(&rp,x+i+7,bottom+1,x+i+7,bottom+3);
		}
	}
	if (!v.playing || !ui.effects[0]) return;
	for (int side=0;side<2;++side) {
		int level=0;
		for (int c=0;c<16;++c)
			if (((c+1)&2)==side*2 && v.levels[c]>level) level=v.levels[c];
		const int count=side ? 43 : 31, left=x+(side ? 280 : 16),bottom=y+39;
		// Redraw changed columns from levels. Never scroll the live screen:
		// that also moves the axis, pointer damage and partially exposed pixels.
		UBYTE *bars=ui.bars[side];
		if (all || !ui.last.playing) memset(bars,0,count);
		int next=level*(height-16)/512;
		if (next>height-16) next=height-16;
		for (int j=0;j<count;++j) {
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
