// Native MUI controls with Intuition borders. The grid and scope are signal areas.
namespace {
enum Pen { Ink=0, White=1, Shadow=2, Paper=3, Light=3, Red=4, Rose=6, Grey=2 };
using MEDPalette::defaults;
// V4 uses light on the top and right. Its two-pixel vertical edges
// meet one-pixel horizontal edges a pixel short of opposite corners.
// Keep the MUI superclass responsible for the complete gadget, including
// selection, text and focus. Only the surrounding Intuition bevel differs.
enum Relief { Flat, Raised, Recessed, RaisedNumber, InkFrame };

static void drawClassicBorder(Object *obj)
{
	const ULONG relief=value(obj,MUIA_UserData);
	const bool inset=relief==Recessed;
	const WORD r=WORD(value(obj,MUIA_Width))-1,b=WORD(value(obj,MUIA_Height))-1;
	if (r<3 || b<2) return;
	// The INSTR number box has a square two-pixel upper-left corner.
	const WORD corner=relief==RaisedNumber ? 2 : 1;
	WORD upper[]={corner,0, r,0, r,b, WORD(r-1),WORD(b-1), WORD(r-1),1};
	WORD lower[]={WORD(r-1),b, 0,b, 0,0, 1,WORD(2-corner), 1,WORD(b-1)};
	Border shadow={0,0,UBYTE(pen(relief==InkFrame ? Ink : inset ? White : Shadow)),0,JAM1,5,lower,NULL};
	Border shine={0,0,UBYTE(pen(relief==InkFrame ? Ink : inset ? Shadow : White)),0,JAM1,5,upper,&shadow};
	DrawBorder(_rp(obj),&shine,WORD(value(obj,MUIA_LeftEdge)),WORD(value(obj,MUIA_TopEdge)));
}

static Object *framed(Object *child,Relief relief)
{
	if (!child || relief==Flat) return child;
	return (Object *)NewObject(frameGroupClass->mcc_Class,NULL,NoFrame,InnerSpacing(2,1),
	                          MUIA_UserData,relief,Child,(ULONG)child,TAG_DONE);
}

enum Layout { Horizontal, Vertical, Pages };
static TextFont wide,small,heading,sideArrowFont,captionFont;
static UBYTE titleStrike[12][96];
static ULONG titleLoc[96];
static UWORD narrow[5][96];
static ULONG narrowLoc[96];
#include "ClassicFont.inc"
#include "ClassicLogo.inc"
struct Binding { Object *object; ULONG attr, trigger; Action action; };
struct ClassicUI : MEDPlayOptions {
	enum Body { Grid, Files, Library, Notation, LiveSynth } visible, previousBody;
	int previousPage;
	Object *synthKey, *notationKey, *patternKey, *slistKey, *body, *pages, *entry, *space, *chord, *octave, *clock;
	Object *position, *positions, *block, *blocks, *name, *number, *memory, *title, *scope;
	Object *switches[16], *pageKeys[RangePage-PlayPage+1];
	Object *info, *warning, *headingText, *colorValues[3], *widths[4], *swatches[8], *rgb[3];
	UWORD colors[8], original[8];
	char backgrounds[8][16];
	int selected;
	bool includeInfo;
	Binding bindings[640];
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
static Object *key(Action action,const char *label,int width=0,int height=0,TextFont *custom=NULL,bool repeat=false,bool bold=false)
{
	const bool compact=action==Open || action==Save || action==SaveInstrument || action==LoadInstrument ||
		action==Settings || action==Advanced || (action>=FormatMED && action<=FormatMOD);
	const bool shortKey=action==FileInfo || action==ToggleChord || action==Rescan ||
		action==LoadSample || action==SaveSample || action==SampleWAV || action==SampleIFF;
	TextFont *face=custom ? custom : shortKey ? &captionFont : compact ? &small : font;
	Object *obj=(Object *)NewObject(frameTextClass->mcc_Class,NULL,NoFrame,InnerSpacing(2,1),
		MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_Background,MUII_ButtonBack,
		MUIA_Font,(ULONG)face,MUIA_Text_PreParse,(ULONG)(bold?"\33c\33b":"\33c"),
		MUIA_Text_SetVMax,FALSE,MUIA_Text_SetMax,FALSE,height ? MUIA_FixHeight : TAG_IGNORE,height,
		MUIA_Text_Contents,(ULONG)label,MUIA_Text_SetMin,FALSE,
		MUIA_CycleChain,TRUE,width ? MUIA_FixWidth : TAG_IGNORE,width,TAG_DONE);
	if (action>=PlayPage && action<=RangePage) ui.pageKeys[action-PlayPage]=obj;
	if (action>=Width4 && action<=Width16) ui.widths[action-Width4]=obj;
	return repeat ? bindControl(obj,action,MUIA_Timer,MUIV_EveryTime) : bindControl(obj,action);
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
	const bool rate=rgb || action==SetBPM || action==SetTicks || action==SampleLevel || action==SetPlayTranspose;
	TagItem tags[]={
		{MUIA_Frame,ULONG(rate ? MUIV_Frame_None : MUIV_Frame_Slider)},
		{MUIA_Background,ULONG(rate ? MUII_SHADOWFILL : MUII_BACKGROUND)},
		{MUIA_InnerLeft,rate ? 2UL : 0UL},{MUIA_InnerRight,rate ? 2UL : 0UL},
		{MUIA_InnerTop,rate ? 1UL : 0UL},{MUIA_InnerBottom,rate ? 1UL : 0UL},
		{MUIA_Font,(ULONG)(rgb ? &small : font)},
		{MUIA_Slider_Horiz,TRUE},{MUIA_Numeric_Min,(ULONG)min},{MUIA_Numeric_Max,(ULONG)max},
		{rate ? MUIA_Numeric_Format : TAG_IGNORE,(ULONG)""},{MUIA_Numeric_Value,(ULONG)initial},
		{MUIA_ShortHelp,(ULONG)help},{MUIA_CycleChain,TRUE},{TAG_DONE,0}
	};
	Object *obj=rate ? (Object *)NewObjectA(frameSliderClass->mcc_Class,NULL,tags)
	                 : MUI_NewObjectA(MUIC_Slider,tags);
	return bindControl(obj,action,MUIA_Numeric_Value,MUIV_EveryTime);
}

static Object *muteKey(int channel)
{
	Object *obj=(Object *)NewObject(frameSwitchClass->mcc_Class,NULL,NoFrame,InnerSpacing(2,1),
		MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,
		MUIA_Background,MUII_FILL,MUIA_ShortHelp,(ULONG)"Mute or enable track",TAG_DONE);
	ui.switches[channel]=obj;
	return bindControl(obj,Action(Mute0+channel));
}

static Object *arrowButton(int image,int width,bool list=false)
{
	const char *symbol=list ? (image==MUII_ArrowUp?"G":"H") :
		image==MUII_TapeUp?"A":image==MUII_ArrowUp?"B":
		image==MUII_ArrowDown?"C":image==MUII_TapeDown?"D":image==MUII_ArrowLeft?"E":"F";
	return (Object *)NewObject(frameTextClass->mcc_Class,NULL,NoFrame,InnerSpacing(2,1),
		MUIA_Text_SetVMax,FALSE,MUIA_Text_SetMin,FALSE,MUIA_Text_PreParse,(ULONG)"\33c",
		MUIA_Text_Contents,(ULONG)symbol,MUIA_Font,(ULONG)(width<16 ? &sideArrowFont : &arrowFont),
		MUIA_FixWidth,width,MUIA_Background,MUII_ButtonBack,
		MUIA_InputMode,MUIV_InputMode_RelVerify,TAG_DONE);
}

static Object *arrow(Action action,int image,int width=18)
{
	return bindControl(arrowButton(image,width),action);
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
	Object *make(int x,int y,int w,int h,std::initializer_list<ClassicSlot> children,Relief frame=Flat)
	{
		return makeGroup(x,y,w,h,children,frame);
	}

	template<class Children>
	Object *makeGroup(int x,int y,int w,int h,const Children &children,Relief frame)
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
		return framed(MUI_NewObjectA(MUIC_Group,tags),frame);
	}
};

static void highlight(Object *obj,bool active);
static void quiet(Object *obj,ULONG attr,ULONG n);
static void textField(Object *obj,const char *s);

// Native panel adapter. Each group owns a stable layout hook for the
// window lifetime. The construction stack is needed only during build.
class MUIControlPanel : public TrackerUI, public TrackerUIUpdates
{
	struct Group {
		ClassicPanel<48> panel;
		Item bounds;
		std::vector<ClassicSlot> children;
	};
	std::vector<std::unique_ptr<Group>> groups;
	std::vector<Group *> parents;
	Object *controls[ActionCount];
	Object *root;

	static Object *control(const Item &item)
	{
		Action action=Action(item.id);
		TextFont *face=item.style&Caption ? &captionFont : item.style&Compact ? &small : font;
		switch (item.kind) {
		case Label:
			return field(item.text,0,false,false,face);
		case Divider:
			return MUI_NewObject(MUIC_Rectangle,NoFrame,InnerSpacing(0,0),MUIA_Background,MUII_FILL,TAG_DONE);
		case Slider: {
			const auto &range=*item.range;
			return slider(action,range.min,range.max,range.initial,item.text);
		}
		case Button:
			switch (item.style&ArrowMask) {
			case First: return arrow(action,MUII_TapeUp);
			case Up: return arrow(action,MUII_ArrowUp);
			case Down: return arrow(action,MUII_ArrowDown);
			case Last: return arrow(action,MUII_TapeDown);
			case Left: return arrow(action,MUII_ArrowLeft);
			case Right: return arrow(action,MUII_ArrowRight);
			}
			if (item.style&Flat) {
				Object *row=MUI_NewObject(MUIC_Text,InnerSpacing(0,0),MUIA_Font,(ULONG)face,
					MUIA_Text_PreParse,(ULONG)(item.style&AlignRight?"\33r\338":"\33c"),
					MUIA_Text_Contents,(ULONG)item.text,MUIA_Text_SetMin,FALSE,MUIA_Text_SetVMax,FALSE,
					MUIA_Background,item.style&Selected?MUII_SHADOW:MUII_BACKGROUND,
					MUIA_InputMode,MUIV_InputMode_RelVerify,TAG_DONE);
				return bindControl(row,action);
			}
			return key(action,item.text,0,0,face,false,item.style&Bold);
		default: return nullptr;
		}
	}

	void add(const Item &item,Object *obj)
	{
		if (item.id) controls[item.id]=obj;
		if (parents.empty()) root=obj;
		else parents.back()->children.push_back({obj,WORD(item.x),WORD(item.y),WORD(item.width),WORD(item.height)});
	}

public:
	Object *build(void (*layout)(TrackerUI &))
	{
		groups.clear();
		std::fill_n(controls,ActionCount,nullptr);
		root=nullptr;
		layout(*this);
		return root;
	}
	void create(const Item &item) override
	{
		if (item.kind!=Panel) {
			add(item,control(item));
			return;
		}
		groups.emplace_back(new Group);
		Group *group=groups.back().get();
		group->bounds=item;
		parents.push_back(group);
	}
	void endPanel() override
	{
		Group &group=*parents.back();
		parents.pop_back();
		const auto &r=group.bounds;
		const Relief frame=r.style&InsetFrame ? Recessed : Raised;
		add(r,group.panel.makeGroup(r.x+2,r.y+1,r.width-4,r.height-2,group.children,frame));
		std::vector<ClassicSlot>().swap(group.children);
	}
	void setLabel(int id,const char *text) override { textField(controls[id],text); }
	void select(int id,bool on) override { highlight(controls[id],on); }
	void setValue(int id,int n,int maximum) override
	{
		if (value(controls[id],MUIA_Numeric_Max)!=ULONG(maximum))
			quiet(controls[id],MUIA_Numeric_Max,maximum);
		quiet(controls[id],MUIA_Numeric_Value,n);
	}
	int readValue(int id) const { return value(controls[id],MUIA_Numeric_Value); }
};
static MUIControlPanel playControls;

// The shared page owns placement and commands. The native factory provides
// gadgets and keeps the references needed for live updates and notifications.
template<unsigned N,class Factory>
static Object *nativeMEDPage(ClassicPanel<N> &panel,Action page,Factory factory,const TrackerUI::Item *bounds=nullptr)
{
	struct Backend : TrackerUI {
		Factory &make;
		std::vector<ClassicSlot> children;
		explicit Backend(Factory &f):make(f) { children.reserve(N); }
		void create(const Item &item) override
		{
			children.push_back({make(item),WORD(item.x),WORD(item.y),WORD(item.width),WORD(item.height)});
		}
		void endPanel() override {}
	} ui(factory);
	if (page==BrowserPanel || page==SampleList) {
		if (page==SampleList) buildMEDLibraryLayout(ui,true,true);
		else buildMEDBrowserLayout(ui,2,78,636,118,true);
		return panel.makeGroup(2,78,636,118,ui.children,Raised);
	}
	buildMEDPageLayout(ui,page);
	if (bounds) {
		const bool inset=bounds->style&TrackerUI::InsetFrame;
		const int dx=inset ? 2 : 0,dy=inset ? 1 : 0;
		return panel.makeGroup(bounds->x+dx,bounds->y+dy,bounds->width-2*dx,bounds->height-2*dy,
		                       ui.children,inset ? InkFrame : Flat);
	}
	return panel.makeGroup(10,18,448,45,ui.children,Recessed);
}

#include "MUIFiles.inc"
#include "MUISampleList.inc"
#include "MUINotation.inc"
#include "MUILiveSynth.inc"
#include "MUIInstrument.inc"
#include "MUIBlock.inc"
#include "MUIEdit.inc"

#include "MUIMisc.inc"
#include "MUIVolume.inc"
#include "MUITranspose.inc"
#include "MUIRange.inc"

static Object *toolPages()
{
	Object *files=browser.toolbar();
	Object *blocks=blockPanel.make();
	Object *edit=editPanel.make();
	Object *instruments=instrumentPanel.make();
	Object *misc=miscPanel.make();
	Object *welcome=group(Vertical,{
		field(MILKYTRACKER_VERSION_STRING,0,false),
		field("The MilkyTracker team",0,false),
		key(PlayPage,"CLICK TO CONTINUE")});
	return group(Pages,{playControls.build(buildMEDPlayLayout),files,blocks,edit,instruments,misc,volumePanel.make(),transposePanel.make(),rangePanel.make(),welcome});
}

static Object *banner(const char *text,int width=0,bool inset=false,bool logo=false)
{
	Object *obj=MUI_NewObject(MUIC_Text,InnerSpacing(0,0),MUIA_Background,MUII_FILL,
		logo?MUIA_InputMode:TAG_IGNORE,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,
		MUIA_Frame,inset?MUIV_Frame_Text:MUIV_Frame_None,
		MUIA_Font,(ULONG)(logo ? &heading : font),MUIA_Text_PreParse,(ULONG)(inset?"\33l\338":"\33c\338"),
		MUIA_Text_SetVMax,FALSE,MUIA_Text_Contents,(ULONG)text,MUIA_Text_SetMin,FALSE,
		width ? MUIA_FixWidth : TAG_IGNORE,width,TAG_DONE);
	return logo?bindControl(obj,About):obj;
}

static Object *classicRoot()
{
	static ClassicPanel<5> root;
	static ClassicPanel<17> toolbar;
	static ClassicPanel<28> status;
	static ClassicPanel<4> info;
	// The timer has a double bevel around the 40 by 8 counter.
	static ClassicPanel<5> header;
	ui.clock=field("00:00",0,false,false,font);
	Object *head=header.make(0,0,640,13,{
		{banner("TIMER"),0,0,50,13},
		{framed(framed(ui.clock,Raised),Raised),50,0,48,12},
		{banner(""),50,12,48,1},
		{ui.headingText=banner(MILKYTRACKER_VERSION_STRING,0,false,true),98,0,444,13},
		{key(Settings,"CONFIG"),542,0,98,13}
	});
	ui.pages=toolPages();
	if (ui.pages) SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.page,TAG_DONE);
	// These counters have independent number origins, with more room
	// around the slash than a single monospaced string provides.
	static ClassicPanel<3> position,block;
	Object *orderCount=position.make(5,66,80,9,{
		{ui.position=field("",0,false),6,67,32,8},
		{field("/",0,false,false,font),40,67,8,8},
		{ui.positions=field("",0,false),50,67,32,8}
	},Raised);
	Object *blockCount=block.make(89,66,64,9,{
		{ui.block=field("",0,false),90,67,24,8},
		{field("/",0,false,false,font),116,67,8,8},
		{ui.blocks=field("",0,false),126,67,24,8}
	},Raised);
	std::vector<ClassicSlot> stripItems={
		{orderCount,3,65,84,11},{blockCount,87,65,68,11},
		{ui.octave=key(CycleOctave,"12"),155,65,22,11},{ui.entry=key(ToggleEntry,"E"),177,65,14,11},
		{ui.space=key(AutoSpace,"SP"),191,65,22,11},{ui.chord=key(ToggleChord,"CHRD"),213,65,35,11},
	};
	for (int i=0;i<16;++i) {
		auto item=medMuteKey(i);
		stripItems.push_back({muteKey(i),WORD(item.x),WORD(item.y),WORD(item.width),WORD(item.height)});
	}
	stripItems.insert(stripItems.end(),{
		{framed(ui.number=field("",0,false),Raised),304,65,20,11},
		{framed(ui.name=field("",0,false,true),Raised),324,65,237,11},
		{arrow(PrevInstrument,MUII_ArrowLeft,13),561,65,13,11},
		{arrow(NextInstrument,MUII_ArrowRight,13),574,65,13,11},{framed(field("01/01",0,false,false,font),Raised),587,65,49,11}
	});
	Object *strip=status.makeGroup(2,64,636,12,stripItems,Flat);
	std::vector<ClassicSlot> topItems={{ui.pages,8,17,452,47},{strip,2,64,636,12}};
	for (int i=0;i<15;++i) {
		const auto item=medPageKey(i);
		const auto action=Action(item.id);
		Object *obj=action==NotationPage ? notationPanel.keyButton() : key(action,item.text);
		if (action==PatternPage) ui.patternKey=obj;
		if (action==NotationPage) ui.notationKey=obj;
		if (action==LiveSynthPage) ui.synthKey=obj;
		if (action==SampleList) ui.slistKey=obj;
		topItems.push_back({obj,WORD(item.x),WORD(item.y),WORD(item.width),WORD(item.height)});
	}
	Object *top=toolbar.makeGroup(2,14,636,62,topItems,Raised);
	// MUI clearing the area before the bitmap blit exposes a blank grid
	// on Workbench. Both the grid and the history supply their own backgrounds.
	pattern=bindControl((Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_FillArea,FALSE,MUIA_InputMode,MUIV_InputMode_RelVerify,
		MUIA_ShowSelState,FALSE,MUIA_Background,MUII_SHADOW,MUIA_FixHeight,ClassicGrid::Height,TAG_DONE),GridSelect);
	ui.body=group(Pages,{pattern,browser.body(),sampleList.body(),notationPanel.body(),livePanel.body()},ClassicGrid::Width,ClassicGrid::Height);
	Object *bottom=info.make(0,197,640,11,{
		{ui.memory=field("",0,true,true),0,197,176,11},{ui.warning=banner("",0,true),176,197,228,11},
		{ui.title=banner("",0,true),404,197,202,11},{field("NRM"),606,197,34,11}
	});
	ui.scope=(Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_FillArea,FALSE,MUIA_Background,MUII_BACKGROUND,TAG_DONE);
	return root.make(0,0,640,256,{
		{head,0,0,640,13},{top,0,13,640,64},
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

static void prepareBarPens()
{
	if (!meter) return;
	RastPort rp;
	InitRastPort(&rp);
	rp.BitMap=meter;
	// In the original three planes, each eight-pixel E1 column
	// shades from pen 4 to pen 7 and back in single-pixel steps.
	for (int x=0;x<8;++x) {
		SetAPen(&rp,pen(Red+std::min(x,7-x)));
		RectFill(&rp,24+x,0,24+x,31);
	}
	SetAPen(&rp,pen(Paper));
	RectFill(&rp,24,32,31,63);
}

static bool openClassic(bool welcome,const bool *effects)
{
	frameGroupClass=createAreaClass(MUIC_Group);
	frameTextClass=createAreaClass(MUIC_Text);
	frameSwitchClass=createAreaClass(MUIC_Rectangle);
	frameSliderClass=createAreaClass(MUIC_Slider);
	if (!frameGroupClass || !frameTextClass || !frameSwitchClass || !frameSliderClass) return false;
	ui=ClassicUI();
	ui.visible=ClassicUI::Grid;
	ui.includeInfo=true;
	memcpy(ui.effects,effects,sizeof(ui.effects));
	ui.welcome=welcome;
	ui.page=welcome ? RangePage-PlayPage+1 : 0;
	TextAttr attr={(STRPTR)"topaz.font",8,FS_NORMAL,FPF_ROMFONT};
	font=OpenFont(&attr);
	if (!font || font->tf_YSize!=8 || font->tf_LoChar>32 || font->tf_HiChar<127) return false;
	prepareFont();
	static UWORD pens[]={Ink,Paper,Ink,White,Shadow,Ink,White,Paper,White,Ink,White,Ink,(UWORD)~0};
	// Eight private pens sample the two-line PAL copper ramp. Keep the
	// editable eight song colours independent of the meter gradient.
	UWORD palette[]={0,0,0,0,0,0,0,0,0x080,0x0c0,0x0f0,0x9f2,0xff3,0xfb2,0xf72,0xf21};
	memcpy(palette,defaults,sizeof(defaults));
	if (!editorScreen(pens,palette,256)) return false;
	// E2 and E1 share a small native source bitmap. Each bar update is
	// one blit, including its highlights, with no intermediate solid fill.
	BitMap *screenBitmap=classicScreen->RastPort.BitMap;
	ULONG depth=GetBitMapAttr(screenBitmap,BMA_DEPTH);
	// A clean pattern plus 64 lines for composing the effects underneath.
	// Keep playback allocations out of the paint path.
	patternBitmap=AllocBitMap(ClassicGrid::Width,ClassicGrid::Height+ClassicTrace::Height,
	                          depth,BMF_CLEAR,screenBitmap);
	if (!patternBitmap) return false;
	traceMasks=AllocRaster(ClassicTrace::Width,ClassicTrace::Height*ClassicMeters::Channels);
	meter=AllocBitMap(32,64,depth,BMF_CLEAR,screenBitmap);
	if (meter) {
		RastPort rp;
		InitRastPort(&rp);
		rp.BitMap=meter;
		// Sprite pixels are twice as wide as the hires grid. Each
		// four-pixel rim surrounds a sixteen-pixel colour ramp.
		static const int stops[]={0,5,9,13,17,22,25,29};
		for (int y=0;y<64;++y) {
			int band=std::min(29,std::max(0,(y-3)/2));
			int step=0;
			while (band>stops[step+1]) ++step;
			SetAPen(&rp,pen(Paper));
			RectFill(&rp,0,y,3,y);
			SetAPen(&rp,pen(White));
			RectFill(&rp,20,y,ClassicMeters::MeterWidth-1,y);
			for (int x=4;x<20;++x) {
				int threshold=((x+(y&1)*2)%4)*2+1;
				int shade=15-step-((band-stops[step])*8>threshold*(stops[step+1]-stops[step]));
				SetAPen(&rp,pen(shade));
				WritePixel(&rp,x,y);
			}
		}
		prepareBarPens();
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
	if (apply) {
		mapColors(ui.colors,8);
		if (windowed) prepareBarPens();
	}
	for (int c=0;c<8;++c) {
		if (windowed && apply) {
			snprintf(ui.backgrounds[c],sizeof(ui.backgrounds[c]),"2:p%lu",pen(c));
			SetAttrs(ui.swatches[c],MUIA_Background,(ULONG)ui.backgrounds[c],TAG_DONE);
		}
		if (c==ui.selected) for (int j=0;j<3;++j) {
			int n=(ui.colors[c]>>(8-4*j))&15;
			char digit[]={"0123456789ABCDEF"[n],0};
			textField(ui.colorValues[j],digit);
			DoMethod(ui.rgb[j],MUIM_NoNotifySet,MUIA_Numeric_Value,n);
		}
	}
	if (windowed && apply) livePanel.remap();
}

static Action classicAction(Action action,Action fileAction=Open)
{
	if (action>=ArmAll && action<=ConfirmMisc) return miscPanel.handle(action);
	if (action==EchoDistance || action==EchoMinimum) return rangePanel.acknowledge(action);
	if (action==SetPlayTranspose) input=transposePanel.amount();
	if (action==SetTrackVolume || action==SetMasterVolume) return volumePanel.acknowledge(action);
	if (action==SetSpacing) return editPanel.acknowledge();
	if (action==SetBlockRows || action==SetFactor) return blockPanel.handle(action);
	if (action>=InstrumentName && action<=LevelUp) return instrumentPanel.handle(action);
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
			const int i=action-RedLevel;
			MEDPalette::setComponent(ui.colors[ui.selected],i,value(ui.rgb[i],MUIA_Numeric_Value));
		}
		updateColors(true);
		return PaletteChanged;
	}
	// FILES temporarily owns both areas. The remaining top tools and
	// lower panels are independent, with ==== selecting the pattern.
	if (action>=StaffClick && action<=ScoreLast)
		return ui.visible==ClassicUI::Notation ? notationPanel.handle(action) : None;
	if (action>=SynthRow && action<=WaveDrawRight)
		return ui.visible==ClassicUI::LiveSynth ? livePanel.handle(action) : None;
	if (action==LiveSynthPage && (shiftClick || !traceMasks)) return SynthEditor;
	if (action==SampleList || action==PatternPage || action==NotationPage || action==LiveSynthPage) {
		const bool files=ui.page==FilePage-PlayPage;
		if (ui.welcome || files) {
			ui.welcome=false;
			ui.page=files ? ui.previousPage : 0;
			SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.page,TAG_DONE);
		}
		const auto next=action==SampleList ? ClassicUI::Library :
			action==NotationPage ? ClassicUI::Notation :
			action==LiveSynthPage ? ClassicUI::LiveSynth : ClassicUI::Grid;
		if (ui.visible==next) return None;
		ui.visible=next;
		if (ui.visible==ClassicUI::Library) sampleList.begin();
		return None;
	}
	if (action>=ScrollNames && action<=SavePathsSystem)
		return ui.visible==ClassicUI::Library ? sampleList.handle(action) : None;
	if (action>=Directory && action<=FormatMOD) return browser.handle(action);
	if (action==LoadInstrument && ui.page!=FilePage-PlayPage) return classicAction(FilePage,action);
	if (action==Disk) action=FilePage;
	if (action==Editor) action=EditPage;
	if (action==About || (action>=PlayPage && action<=RangePage)) {
		miscPanel.disarm();
		if (action==FilePage) {
			if (ui.page!=FilePage-PlayPage) {
				ui.previousPage=ui.welcome ? 0 : ui.page;
				ui.previousBody=ui.visible;
			}
			ui.visible=ClassicUI::Files;
			browser.begin(fileAction);
		} else if (action==About || ui.page==FilePage-PlayPage) {
			ui.visible=action==About ? ClassicUI::Grid : ui.previousBody;
			if (ui.visible==ClassicUI::Library) sampleList.begin();
		}
	}
	if (action==About) {
		ui.welcome=true;
		ui.page=RangePage-PlayPage+1;
		SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.page,TAG_DONE);
		return ui.last.trans.picking ? CancelNotePick : None;
	}
	if (ui.welcome) {
		ui.welcome=false;
		if (action==GridSelect) action=PlayPage;
		ui.page=0;
		SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.page,TAG_DONE);
	}
	if (action>=PlayPage && action<=RangePage) {
		ui.page=action-PlayPage;
		SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.page,TAG_DONE);
		return ui.last.trans.picking ? CancelNotePick : None;
	}
	action=ui.resolve(action,input,ui.last);
	switch (action) {
	case SetBPM: case SetTicks: input=playControls.readValue(action); break;
	case GridSelect: {
		struct Window *w=nativeWindow();
		int x=w->MouseX-int(WORD(value(pattern,MUIA_LeftEdge)));
		int y=w->MouseY-int(WORD(value(pattern,MUIA_TopEdge)));
		const ClassicGrid grid(ui.last.tracks,ui.last.options.eightColumns);
		input=grid.hit(x,y,ui.last.tracks-ui.last.firstTrack);
		if (input<0) return None;
		if (shiftClick) return SelectRange;
		if (!ui.last.options.mouseCursor) {
			input%=grid.columns;
			return MuteVisible;
		}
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
	miscPanel.update(v.options,old.options,all);
	char buf[64];
	if (all || v.seconds!=old.seconds) {
		snprintf(buf,sizeof(buf),"%02d:%02d",v.seconds/60,v.seconds%60);
		textField(ui.clock,buf);
		snprintf(buf,sizeof(buf),"Mem %lu/%lu",(unsigned long)AvailMem(MEMF_CHIP),(unsigned long)AvailMem(MEMF_FAST));
		textField(ui.memory,buf);
	}
	if (all || v.link!=old.link) {
		char rates[36],headingText[80];
		v.link.format(rates,sizeof(rates));
		snprintf(headingText,sizeof(headingText),"%s%s%s",MILKYTRACKER_VERSION_STRING,*rates?"  ":"",rates);
		textField(ui.headingText,headingText);
	}
	updateMEDPlayLayout(playControls,ui,v,all ? nullptr : &old);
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
	if (all || v.octave!=old.octave) {
		snprintf(buf,sizeof(buf),"%d%c",v.octave,ClassicGrid::instrumentDigit(v.octave+1));
		textField(ui.octave,buf);
	}
	if (all || v.entry!=old.entry) highlight(ui.entry,v.entry);
	if (all || v.step!=old.step) highlight(ui.space,v.step!=0);
	if (all || v.chord!=old.chord) highlight(ui.chord,v.chord);
	blockPanel.update(v,old,all);
	if (ui.page==VolumePage-PlayPage) volumePanel.update(v,old,all);
	if (ui.page==TransposePage-PlayPage) transposePanel.update(v,old,all);
	if (ui.page==RangePage-PlayPage) rangePanel.update(v,old,all);
	if (ui.page==InstrumentPage-PlayPage) instrumentPanel.update(v,old,all);
	if (ui.page==EditPage-PlayPage) editPanel.update(v,old,all);
	for (int i=0;i<16;++i) {
		if (all || v.muted[i]!=old.muted[i] || v.tracks!=old.tracks || v.firstTrack!=old.firstTrack)
			SetAttrs(ui.switches[i],MUIA_Background,
				(v.firstTrack&~15)+i>=v.tracks ? MUII_SHADOW : v.muted[i] ? MUII_BACKGROUND : MUII_FILL,TAG_DONE);
	}
	if (all) {
		highlight(ui.info,ui.includeInfo);
		highlight(ui.slistKey,ui.visible==ClassicUI::Library);
		highlight(ui.synthKey,ui.visible==ClassicUI::LiveSynth);
		highlight(ui.notationKey,ui.visible==ClassicUI::Notation);
		highlight(ui.patternKey,ui.visible==ClassicUI::Grid);
	}
	if (all || v.tracks!=old.tracks)
		for (int i=0;i<4;++i) highlight(ui.widths[i],v.tracks==4*(i+1));
	if (all) {
		for (int i=0;i<=RangePage-PlayPage;++i) highlight(ui.pageKeys[i],i==ui.page);
	}
}

static void updatePattern(RastPort &rp,const View &v,const ClassicGrid &grid,int visible,bool rebuild)
{
	// On the private screen only the ink plane moves. Labels, dividers
	// and the row highlight stay fixed. Workbench pen numbers can vary.
	const bool overlay=rebuild || windowed || twoPlanes;
	int start=0;
	SetDrMd(&rp,JAM2);
	if (!overlay) {
		SetWriteMask(&rp,1);
		int delta=v.row-ui.last.row;
		if (delta>0 && delta<grid.Rows && v.block==ui.last.block &&
		    !memcmp(v.highlighted,ui.last.highlighted+delta,(grid.Rows-delta)*sizeof(bool)) &&
		    !memcmp(v.rows,ui.last.rows+delta,(grid.Rows-delta)*sizeof(v.rows[0]))) {
			start=grid.Rows-delta;
			BltBitMap(patternBitmap,0,delta*8,patternBitmap,0,0,grid.Width,start*8,0xc0,1,NULL);
		}
	}
	TextFont *rowFont=grid.columns==4 ? &wide : grid.columns==8 ? font : &compactGridFont;
	SetFont(&rp,rowFont);
	for (int i=start;i<grid.Rows;++i) {
		char line[160];
		memset(line,' ',grid.Width/grid.cell);
		if (v.rows[i][0][0]) {
			snprintf(line,5,"%03d",v.row+i-grid.Center);
			line[3]=' ';
			for (int c=0;c<visible;++c)
				if (v.rows[i][c][0]) memcpy(line+4+9*c,v.rows[i][c],9);
		}
		Pen fg=i==grid.Center ? Light : White, bg=i==grid.Center ? Shadow : Ink;
		if (v.highlighted[i]) std::swap(fg,bg);
		SetAPen(&rp,pen(fg));
		SetBPen(&rp,pen(bg));
		Move(&rp,0,i*8+rowFont->tf_Baseline);
		Text(&rp,line,grid.Width/grid.cell);
		const auto &range=v.editing;
		const int row=v.row+i-grid.Center;
		if (range.firstRow>=0 && row>=range.firstRow && row<=range.lastRow) {
			int start=std::max(0,range.firstTrack-v.firstTrack);
			int end=std::min(visible,range.lastTrack-v.firstTrack+1);
			if (start<end) {
				SetAPen(&rp,pen(bg));
				SetBPen(&rp,pen(fg));
				Move(&rp,grid.left(start),i*8+rowFont->tf_Baseline);
				Text(&rp,line+4+9*start,9*(end-start));
			}
		}
	}

	SetDrMd(&rp,JAM1);
	if (!windowed && !twoPlanes) SetWriteMask(&rp,6);
	if (!overlay) return;
	SetFont(&rp,font);
	SetAPen(&rp,pen(Rose));
	// The units digit is on the second baseline. Only double-digit
	// widths have a character on the first baseline.
	char width[4];
	int digits=snprintf(width,sizeof(width),"%d",v.tracks);
	for (int i=0;i<digits && i<2;++i) {
		Move(&rp,grid.origin-8,14-8*(digits-1-i));
		Text(&rp,width+i,1);
	}
	for (int c=0;c<visible;++c) {
		char label[4];
		snprintf(label,sizeof(label),"%X",v.firstTrack+c);
		SetAPen(&rp,pen(v.muted[(v.firstTrack&15)+c] ? Grey : Rose));
		Move(&rp,grid.label(c),6);
		Text(&rp,label,strlen(label));
	}
	SetAPen(&rp,pen(Rose));
	for (int c=1;c<visible;++c) {
		int left=grid.divider(c);
		RectFill(&rp,left,0,left+(grid.columns==4),grid.Height-1);
	}
	if (v.cursor>=v.firstTrack && v.cursor<v.firstTrack+visible) {
		int col=v.editing.column;
		int left=grid.left(v.cursor-v.firstTrack)+(col?col+2:0)*grid.cell;
		int right=left+(col?1:3)*grid.cell;
		if (!windowed && !twoPlanes) SetWriteMask(&rp,4);
		SetAPen(&rp,pen(Red));
		RectFill(&rp,left,grid.CursorTop,right,grid.CursorTop);
		RectFill(&rp,left,grid.CursorTop+1,left,grid.CursorBottom-1);
		RectFill(&rp,right,grid.CursorTop+1,right,grid.CursorBottom-1);
		RectFill(&rp,left,grid.CursorBottom,right,grid.CursorBottom);
	}
}

static void paintGrid(RastPort &screen,const View &v,bool all)
{
	const View &old=ui.last;
	const int x=WORD(value(pattern,MUIA_LeftEdge)),y=WORD(value(pattern,MUIA_TopEdge));
	const ClassicGrid grid(v.tracks,v.options.eightColumns);
	if (value(pattern,MUIA_Width)<grid.Width || value(pattern,MUIA_Height)<grid.Height) return;
	const int visible=std::min(grid.columns,v.tracks-v.firstTrack);
	const bool rebuild=all || v.options.eightColumns!=old.options.eightColumns || v.firstTrack!=old.firstTrack || v.tracks!=old.tracks ||
		v.cursor!=old.cursor || v.editing.column!=old.editing.column || memcmp(v.muted,old.muted,sizeof(v.muted));
	const bool lines=rebuild || v.row!=old.row || v.block!=old.block ||
	                 v.editing.firstRow!=old.editing.firstRow || v.editing.lastRow!=old.editing.lastRow ||
	                 v.editing.firstTrack!=old.editing.firstTrack || v.editing.lastTrack!=old.editing.lastTrack ||
	                 memcmp(v.highlighted,old.highlighted,sizeof(v.highlighted)) ||
	                 memcmp(v.rows,old.rows,sizeof(v.rows));
	RastPort rp;
	InitRastPort(&rp);
	rp.BitMap=patternBitmap;
	if (lines) updatePattern(rp,v,grid,visible,rebuild);

	// Compose traces behind the four sprite positions. Between row
	// advances only copy the rectangles whose signals have changed.
	const int voices=std::min<int>(visible,ClassicMeters::Channels);
	const bool traces=traceMasks && ui.effects[Trace-History] &&
	                  ((v.playing && v.soundMode<=4) || (old.playing && old.soundMode<=4));
	const bool bars=meter && ui.effects[Meters-History];
	const int base=grid.Height-ClassicTrace::Height;
	// In wide blocks a fixed waveform may span another voice's meter.
	const bool fullWidth=lines || (traces && grid.columns!=4);
	if (fullWidth) {
		if (!traces && !bars) {
			BltBitMapRastPort(patternBitmap,0,0,&screen,x,y,grid.Width,grid.Height,0xc0);
			return;
		}
		BltBitMap(patternBitmap,0,base,patternBitmap,0,grid.Height,grid.Width,ClassicTrace::Height,0xc0,0xff,NULL);
	}
	if (traces) {
		WaitBlit();
		// The v4 trace flips the middle two planes. On a shared
		// Workbench screen use an allocated pen instead.
		SetDrMd(&rp,windowed || twoPlanes ? JAM1 : COMPLEMENT);
		SetWriteMask(&rp,windowed || twoPlanes ? 0xff : 6);
		SetAPen(&rp,pen(Rose));
	}
	for (int c=0;c<voices;++c) {
		const int barX=grid.meter(c), traceX=68+144*c;
		// Keep the separator visible even in MilkyTracker's narrowest columns.
		const int width=std::min<int>(ClassicMeters::MeterWidth,grid.divider(c+1)-barX);
		const int h=bars ? v.meters.channels[c] : 0;
		const int left=traces ? std::min(traceX,barX) : barX;
		const int right=traces ? std::max(traceX+ClassicTrace::Width,barX+width)
		                       : barX+width;
		const int height=traces ? ClassicTrace::Height : bars ? std::max(h,int(old.meters.channels[c])) : 0;
		if (!height) continue;
		const int bottom=grid.Height+ClassicTrace::Height;
		if (!fullWidth) {
			if (!traces && h==old.meters.channels[c]) continue;
			BltBitMap(patternBitmap,left,grid.Height-height,patternBitmap,left,bottom-height,
			          right-left,height,0xc0,0xff,NULL);
		}
		if (traces && v.playing && v.soundMode<=4) {
			PLANEPTR mask=traceMasks+c*ClassicTrace::Bytes;
			ClassicTrace::prepare(mask,v.trace[c]);
			BltTemplate(mask,0,ClassicTrace::Stride,&rp,traceX,grid.Height,
			            ClassicTrace::Width,ClassicTrace::Height);
		}
		if (h) BltBitMap(meter,(ClassicMeters::MeterWidth-width)/2,64-h,patternBitmap,
		                 barX,bottom-h,width,h,0xc0,0xff,NULL);
		if (!fullWidth) BltBitMapRastPort(patternBitmap,left,bottom-height,&screen,x+left,y+grid.Height-height,
		                              right-left,height,0xc0);
	}
	if (fullWidth) {
		if (lines) BltBitMapRastPort(patternBitmap,0,0,&screen,x,y,grid.Width,base,0xc0);
		BltBitMapRastPort(patternBitmap,0,grid.Height,&screen,x,y+base,grid.Width,ClassicTrace::Height,0xc0);
	}
}

static void paintScope(RastPort &rp,const View &v,bool all)
{
	int x=WORD(value(ui.scope,MUIA_LeftEdge)),y=WORD(value(ui.scope,MUIA_TopEdge));
	int width=value(ui.scope,MUIA_Width),height=value(ui.scope,MUIA_Height);
	if (height<48 || width<640) return;
	SetBPen(&rp,MUIInterface::pen(Paper));
	if (all) {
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
	if (!meter || !ui.effects[0]) return;
	auto bank=[&](int left,int count,const UBYTE *levels,const UBYTE *previous) {
		for (int i=0;i<count;++i) {
			int before=all ? 0 : previous[i], after=levels[i];
			if (before==after) continue;
			int top=std::max(before,after);
			int length=top-std::min(before,after);
			BltBitMapRastPort(meter,24,after>before ? 0 : 32,&rp,
			                  x+left+i*8,y+40-top,8,length,0xc0);
		}
	};
	bank(16,ClassicMeters::Instruments,v.meters.instruments,ui.last.meters.instruments);
	bank(280,ClassicMeters::Pitches,v.meters.pitches,ui.last.meters.pitches);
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
	// Switching MUI pages draws the new area immediately. Wait until the
	// controller has populated its bar or waveform before exposing it.
	if (all && value(ui.body,MUIA_Group_ActivePage)!=ULONG(ui.visible))
		SetAttrs(ui.body,MUIA_Group_ActivePage,ui.visible,TAG_DONE);
	syncControls(v,all);
	ULONG flags=all ? MADF_DRAWOBJECT : MADF_DRAWUPDATE;
	if (ui.visible==ClassicUI::LiveSynth) livePanel.update(v,ui.last,all);
	if (ui.visible==ClassicUI::Notation) notationPanel.update(v,ui.last,all);
	if (ui.visible==ClassicUI::Grid && (!ui.welcome || all))
		MUI_Redraw(pattern,flags);
	if (all || (ui.effects[0] && (memcmp(v.meters.instruments,ui.last.meters.instruments,ClassicMeters::Instruments) ||
	                             memcmp(v.meters.pitches,ui.last.meters.pitches,ClassicMeters::Pitches))))
		MUI_Redraw(ui.scope,flags);
	ui.last=v;
}
} // namespace
