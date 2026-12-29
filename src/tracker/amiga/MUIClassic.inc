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
	if (relief>=SynthCell && relief<=SynthCellLast) {
		if (!activeView) return;
		activeView->live.cursor(relief-SynthCell,[&](int x,int y,int right,int bottom) {
			RastPort rp=*_rp(obj);
			SetDrMd(&rp,windowed ? JAM1 : COMPLEMENT);
			if (windowed) SetAPen(&rp,pen(Red));
			else SetWriteMask(&rp,twoPlanes ? 2 : 4);
			RectFill(&rp,_left(obj)+x,_top(obj)+y,_left(obj)+right,_top(obj)+bottom);
		});
		return;
	}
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
struct Binding { Object *object; ULONG attr, trigger; Action action; };
struct ClassicUI : MEDPlayOptions, MEDNavigation {
	// Indices in the two native MUI page groups.
	int pageIndex() const { return welcome ? RangePage-PlayPage+1 : active-PlayPage; }
	int bodyIndex() const
	{
		if (active==FilePage) return 1;
		switch (lower) {
		case SampleList: return 2;
		case NotationPage: return 3;
		case LiveSynthPage: return 4;
		case SamplePage: return 5;
		default: return 0;
		}
	}
	Object *sampleKey, *synthKey, *notationKey, *patternKey, *slistKey, *body, *pages, *clock;
	Object *memory, *title, *scope;
	Object *switches[16], *pageKeys[RangePage-PlayPage+1];
	Object *info, *warning, *headingText, *colorValues[3], *widths[4], *swatches[8], *rgb[3];
	MEDMiscView palette;
	char backgrounds[8][16];
	Binding bindings[680];
	unsigned count;
	View last;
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
	transportHelp(obj,action);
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
		MUIA_Background,MUII_FILL,MUIA_ShortHelp,(ULONG)"Mute or enable track. Shift-click to arm for recording",TAG_DONE);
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
			return field(item.text,0,false,action==InstrumentNameValue,face);
		case Divider:
			return MUI_NewObject(MUIC_Rectangle,NoFrame,InnerSpacing(0,0),MUIA_Background,MUII_FILL,TAG_DONE);
		case Slider: {
			const auto &range=*item.range;
			return slider(action,range.min,range.max,range.initial,item.text);
		}
		case Button:
			if (action>=Mute0 && action<=Mute15) return muteKey(action-Mute0);
			switch (item.style&ArrowMask) {
			case First: return arrow(action,MUII_TapeUp);
			case Up: return arrow(action,MUII_ArrowUp);
			case Down: return arrow(action,MUII_ArrowDown);
			case Last: return arrow(action,MUII_TapeDown);
			case Left: return arrow(action,MUII_ArrowLeft,item.width);
			case Right: return arrow(action,MUII_ArrowRight,item.width);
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
		if (r.style&Flat) add(r,group.panel.makeGroup(r.x,r.y,r.width,r.height,group.children,Relief::Flat));
		else add(r,group.panel.makeGroup(r.x+2,r.y+1,r.width-4,r.height-2,group.children,
		                                  r.style&InsetFrame ? Recessed : Raised));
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
static MUIControlPanel playControls,statusControls;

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
		else buildMEDBrowserLayout(ui,2,78,636,118);
		return panel.makeGroup(2,78,636,118,ui.children,Raised);
	}
	buildMEDPageLayout(ui,page);
	if (bounds) {
		const bool inset=bounds->style&TrackerUI::InsetFrame;
		const bool raised=bounds->style&TrackerUI::RaisedFrame;
		const int dx=inset || raised ? 2 : 0,dy=inset || raised ? 1 : 0;
		return panel.makeGroup(bounds->x+dx,bounds->y+dy,bounds->width-2*dx,bounds->height-2*dy,
		                       ui.children,inset ? InkFrame : raised ? Raised : Flat);
	}
	return panel.makeGroup(10,18,448,45,ui.children,Recessed);
}

#include "MUIFiles.inc"
#include "MUISampleList.inc"
static TextFont compactGridFont;
#include "MUINotation.inc"
#include "MUILiveSynth.inc"
#include "MUISample.inc"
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
	static MUIControlPanel welcomePanel;
	Object *welcome=welcomePanel.build(buildMEDWelcomeLayout);
	if (welcome) welcomePanel.setLabel(WelcomeTitle,MILKYTRACKER_VERSION_STRING);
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
	if (ui.pages) SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.pageIndex(),TAG_DONE);
	Object *strip=statusControls.build(buildMEDStatusLayout);
	std::vector<ClassicSlot> topItems={{ui.pages,8,17,452,47},{strip,2,64,636,12}};
	for (int i=0;i<15;++i) {
		const auto item=medPageKey(i);
		const auto action=Action(item.id);
		Object *obj=action==NotationPage ? notationPanel.keyButton() : key(action,item.text);
		if (action==PatternPage) ui.patternKey=obj;
		if (action==NotationPage) ui.notationKey=obj;
		if (action==LiveSynthPage) ui.synthKey=obj;
		if (action==SamplePage) ui.sampleKey=obj;
		if (action==SampleList) ui.slistKey=obj;
		topItems.push_back({obj,WORD(item.x),WORD(item.y),WORD(item.width),WORD(item.height)});
	}
	const auto bar=medToolbarPanel();
	Object *top=toolbar.makeGroup(bar.x+2,bar.y+1,bar.width-4,bar.height-2,topItems,Raised);
	// MUI clearing the area before the bitmap blit exposes a blank grid
	// on Workbench. Both the grid and the history supply their own backgrounds.
	pattern=bindControl((Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_FillArea,FALSE,MUIA_InputMode,MUIV_InputMode_RelVerify,
		MUIA_ShowSelState,FALSE,MUIA_Background,MUII_SHADOW,MUIA_FixHeight,ClassicGrid::Height,TAG_DONE),GridSelect);
	ui.body=group(Pages,{pattern,browser.body(),sampleList.body(),notationPanel.body(),livePanel.body(),samplePanel.body()},ClassicGrid::Width,ClassicGrid::Height);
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
static UWORD thinStrike[8][24];
static ULONG thinLoc[96];
static void prepareThinFont()
{
	compactGridFont=*font;
	compactGridFont.tf_XSize=4;
	compactGridFont.tf_LoChar=32;
	compactGridFont.tf_HiChar=126;
	compactGridFont.tf_CharData=thinStrike;
	compactGridFont.tf_CharLoc=thinLoc;
	compactGridFont.tf_CharSpace=compactGridFont.tf_CharKern=NULL;
	compactGridFont.tf_Modulo=sizeof(thinStrike[0]);
	for (int c=0;c<96;++c) thinLoc[c]=(ULONG(c*4)<<16)|4;
	for (int c=0;c<96;++c) {
		const auto mark=ClassicGrid::noteMark(c+32,4);
		for (int row=0;row<8;++row) {
			const unsigned bits=mark.w ? mark.bits(4,row) : ClassicGrid::thin(c+32,row)<<1;
			thinStrike[row][c/4]|=bits<<(12-(c%4)*4);
		}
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
		unsigned short rows[8];
		for (int r=0;r<8;++r) rows[r]=strike[r][c];
		ClassicGlyphs::centerWide(c+32,rows);
		const auto mark=ClassicGrid::noteMark(c+32,16);
		for (int r=0;r<8;++r) strike[r][c]=mark.w ? mark.bits(16,r) : rows[r];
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
	memcpy(ui.effects,effects,sizeof(ui.effects));
	if (welcome) ui.navigate(About);
	TextAttr attr={(STRPTR)"topaz.font",8,FS_NORMAL,FPF_ROMFONT};
	font=OpenFont(&attr);
	if (!font || font->tf_YSize!=8 || font->tf_LoChar>32 || font->tf_HiChar<127) return false;
	prepareFont();
	static UWORD pens[]={Ink,Paper,Ink,White,Shadow,Ink,White,Paper,White,Ink,White,Ink,(UWORD)~0};
	// Eight private pens sample the two-line PAL copper ramp. Keep the
	// editable eight song colours independent of the meter gradient.
	UWORD palette[16]={};
	for (int i=0;i<8;++i) palette[15-i]=ClassicMeters::Ramp::color(i);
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
		for (int y=0;y<64;++y) {
			ClassicMeters::Ramp ramp(y);
			SetAPen(&rp,pen(Paper));
			RectFill(&rp,0,y,3,y);
			SetAPen(&rp,pen(White));
			RectFill(&rp,20,y,ClassicMeters::MeterWidth-1,y);
			for (int x=4;x<20;++x) {
				int threshold=((x+(y&1)*2)%4)*2+1;
				int shade=15-ramp.step-(ramp.n*8>threshold*ramp.d);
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
		mapColors(ui.palette.colors,8);
		if (windowed) prepareBarPens();
	}
	for (int c=0;c<8;++c) {
		if (windowed && apply) {
			snprintf(ui.backgrounds[c],sizeof(ui.backgrounds[c]),"2:p%lu",pen(c));
			SetAttrs(ui.swatches[c],MUIA_Background,(ULONG)ui.backgrounds[c],TAG_DONE);
		}
	}
	miscPanel.updateColors();
	if (windowed && apply) livePanel.remap();
}

static bool classicEditing(ULONG focus)
{
	if (!focus) return false;
	if (ui.shows(FilePage)) return browser.editing(focus);
	return instrumentPanel.editing(focus) || blockPanel.editing(focus) || editPanel.editing(focus) ||
	       volumePanel.editing(focus) || transposePanel.editing(focus) || rangePanel.editing(focus) ||
	       (ui.shows(NotationPage) && notationPanel.editing(focus)) ||
	       (ui.shows(SamplePage) && samplePanel.editing(focus)) ||
	       (ui.shows(LiveSynthPage) && livePanel.editing(focus));
}

static Action classicAction(Action action,Action fileAction=None)
{
	if (ui.instrumentShortcut(action)) {
		if (!ui.requestInstrumentEntry(action)) return None;
		const Action pageAction=classicAction(InstrumentPage);
		return action==ClearInstrumentName ? action : pageAction;
	}
	if (action>=ArmAll && action<=ConfirmMisc) return miscPanel.handle(action);
	if (action==EchoDistance || action==EchoMinimum) return rangePanel.acknowledge(action);
	if (action==SetPlayTranspose) input=transposePanel.amount();
	if (action==SetTrackVolume || action==SetMasterVolume) return volumePanel.acknowledge(action);
	if (action==SetSpacing) return editPanel.acknowledge();
	if (action==SetBlockRows || action==SetFactor) return blockPanel.handle(action);
	if (action>=InstrumentName && action<=LevelUp) return instrumentPanel.handle(action);
	if (action>=RedLevel && action<=Color7) {
		const int level=action<=BlueLevel ? value(ui.rgb[action-RedLevel],MUIA_Numeric_Value) : 0;
		const bool changed=ui.palette.change(action,level);
		updateColors(changed);
		return changed ? PaletteChanged : None;
	}
	// FILES temporarily owns both areas. The remaining top tools and
	// lower panels are independent, with ==== selecting the pattern.
	if (action>=StaffClick && action<=ScoreLast)
		return ui.shows(NotationPage) ? notationPanel.handle(action) : None;
	if (action==SamplePage && shiftClick) return Samples;
	if (action>=PCMGraph && action<=PCMInputError) {
		if (!ui.shows(SamplePage)) return None;
		if (action==PCMLoad || action==PCMSave) return classicAction(FilePage,action==PCMLoad ? LoadSample : SaveSample);
		return samplePanel.handle(action);
	}
	if (action>=SynthRow && action<=WaveDrawRight)
		return ui.shows(LiveSynthPage) ? livePanel.handle(action) : None;
	if (action==LiveSynthPage && (shiftClick || !traceMasks)) return SynthEditor;
	if (action>=ScrollNames && action<=SavePathsSystem)
		return ui.shows(SampleList) ? sampleList.handle(action) : None;
	if (ui.shows(FilePage) && ((action>=Directory && action<=FormatMOD) || MEDFileView::operation(action)))
		return browser.handle(action);
	if (action==LoadInstrument && !ui.shows(FilePage)) return classicAction(FilePage,action);
	if (action==Disk) action=FilePage;
	if (action==Editor) action=EditPage;
	if (ui.welcome && action==GridSelect) action=PlayPage;
	if (ui.isPage(action) || ui.welcome) {
		const bool pageKey=ui.isPage(action);
		const auto old=ui.active;
		const auto oldBody=ui.lower;
		const ULONG focus=value(window,MUIA_Window_ActiveObject);
		const bool editing=classicEditing(focus);
		if (ui.navigate(pageKey ? action : PlayPage)) {
			// MUI 3.8 can retain an active string in a hidden page group.
			// Keep focus only if the field is still on screen.
			if (editing && !classicEditing(focus))
				SetAttrs(window,MUIA_Window_ActiveObject,MUIV_Window_ActiveObject_None,TAG_DONE);
			if (old!=ui.active || ui.welcome) miscPanel.disarm();
			if (ui.active==MiscPage && old!=MiscPage) ui.palette.begin(ui.palette.colors,ui.palette.attached);
			if (ui.active==FilePage) browser.begin(fileAction==None ? Open : fileAction);
			if (ui.shows(SampleList) && oldBody!=SampleList) sampleList.begin();
			SetAttrs(ui.pages,MUIA_Group_ActivePage,ui.pageIndex(),TAG_DONE);
		} else if (action==FilePage && fileAction!=None) browser.selectCommand(fileAction);
		if (pageKey) return ui.last.trans.picking && old!=ui.active ? CancelNotePick : None;
	}
	action=ui.resolve(action,input,ui.last);
	switch (action) {
	case SetBPM: case SetTicks: input=playControls.readValue(action); break;
	case GridSelect: {
		struct Window *w=nativeWindow();
		int x=w->MouseX-int(WORD(value(pattern,MUIA_LeftEdge)));
		int y=w->MouseY-int(WORD(value(pattern,MUIA_TopEdge)));
		const ClassicGrid grid(ui.last.tracks,ui.last.options.eightColumns);
		return grid.click(x,y,ui.last.tracks-ui.last.firstTrack,shiftClick,ui.last.options.mouseCursor,input);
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
	if (ui.palette.armed==None && (all || v.pcm.notice!=old.pcm.notice))
		textField(ui.warning,ui.shows(SamplePage) && v.pcm.notice ? v.pcm.notice : "");
	updateMEDStatusLayout(statusControls,v,all ? nullptr : &old);
	blockPanel.update(v,old,all);
	if (ui.shows(VolumePage)) volumePanel.update(v,old,all);
	if (ui.shows(TransposePage)) transposePanel.update(v,old,all);
	if (ui.shows(RangePage)) rangePanel.update(v,old,all);
	if (ui.shows(InstrumentPage)) instrumentPanel.update(v,old,all);
	if (ui.shows(EditPage)) editPanel.update(v,old,all);
	for (int i=0;i<16;++i) {
		if (all || v.muted[i]!=old.muted[i] || v.tracks!=old.tracks || v.firstTrack!=old.firstTrack)
			SetAttrs(ui.switches[i],MUIA_Background,
				(v.firstTrack&~15)+i>=v.tracks ? MUII_SHADOW : v.muted[i] ? MUII_BACKGROUND : MUII_FILL,TAG_DONE);
	}
	if (all) {
		highlight(ui.info,v.options.includeInfo);
		highlight(ui.slistKey,ui.shows(SampleList));
		highlight(ui.synthKey,ui.shows(LiveSynthPage));
		highlight(ui.sampleKey,ui.shows(SamplePage));
		highlight(ui.notationKey,ui.shows(NotationPage));
		highlight(ui.patternKey,ui.shows(PatternPage));
	}
	if (all || v.tracks!=old.tracks)
		for (int i=0;i<4;++i) highlight(ui.widths[i],v.tracks==4*(i+1));
	if (all) {
		for (int i=0;i<=RangePage-PlayPage;++i) highlight(ui.pageKeys[i],i==ui.pageIndex());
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
		const auto &range=v.range;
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
		if (v.armed[(v.firstTrack&15)+c]) {
			Move(&rp,grid.label(c)-8,6);
			Text(&rp,"R",1);
		}
		Move(&rp,grid.label(c),6);
		Text(&rp,label,strlen(label));
	}
	SetAPen(&rp,pen(Rose));
	for (int c=1;c<visible;++c) {
		int left=grid.divider(c);
		RectFill(&rp,left,0,left+(grid.columns==4),grid.Height-1);
	}
	if (v.cursor>=v.firstTrack && v.cursor<v.firstTrack+visible) {
		int col=MEDFields(v.instruments).offset(v.editing.column);
		int left=grid.left(v.cursor-v.firstTrack)+col*grid.cell;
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
		v.cursor!=old.cursor || v.instruments!=old.instruments || v.editing.column!=old.editing.column || memcmp(v.muted,old.muted,sizeof(v.muted)) ||
		memcmp(v.armed,old.armed,sizeof(v.armed));
	const bool lines=rebuild || v.row!=old.row || v.block!=old.block ||
	                 v.range.firstRow!=old.range.firstRow || v.range.lastRow!=old.range.lastRow ||
	                 v.range.firstTrack!=old.range.firstTrack || v.range.lastTrack!=old.range.lastTrack ||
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
	if (width<MEDWelcome::Width || height<MEDWelcome::Height) return;
	const int left=x+(width-MEDWelcome::Width)/2,top=y+(height-MEDWelcome::Height)/2;
	MEDWelcome::paint([&](int start,int row,int length,MEDPalette::Pen color) {
		SetAPen(&rp,MUIInterface::pen(Pen(color)));
		RectFill(&rp,left+start,top+row,left+start+length-1,top+row);
	});
}

static void paintClassic(const View &v,bool all)
{
	struct Window *w=nativeWindow();
	if (!w) return;
	// Switching MUI pages draws the new area immediately. Wait until the
	// controller has populated its bar or waveform before exposing it.
	if (all && value(ui.body,MUIA_Group_ActivePage)!=ULONG(ui.bodyIndex()))
		SetAttrs(ui.body,MUIA_Group_ActivePage,ui.bodyIndex(),TAG_DONE);
	syncControls(v,all);
	ULONG flags=all ? MADF_DRAWOBJECT : MADF_DRAWUPDATE;
	if (ui.shows(SamplePage)) samplePanel.update(v.pcm,ui.last.pcm,all);
	if (ui.shows(LiveSynthPage)) livePanel.update(v,ui.last,all);
	if (ui.shows(NotationPage)) notationPanel.update(v,ui.last,all);
	if (ui.shows(PatternPage) || (ui.welcome && all))
		MUI_Redraw(pattern,flags);
	if (all || (ui.effects[0] && (memcmp(v.meters.instruments,ui.last.meters.instruments,ClassicMeters::Instruments) ||
	                             memcmp(v.meters.pitches,ui.last.meters.pitches,ClassicMeters::Pitches))))
		MUI_Redraw(ui.scope,flags);
	ui.last=v;
}
} // namespace
