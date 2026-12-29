// MUI lays out real objects at the coordinates emitted by the tracker. No
// PPUI screen, display buffer or PPUI control tree exists in this backend.
namespace {
#include "NativeTiny.inc"
static TextFont tiny;
static ULONG tinyLoc[96];
static void prepareTiny()
{
	tiny=*font;
	tiny.tf_XSize=5;
	tiny.tf_YSize=6;
	tiny.tf_Baseline=5;
	tiny.tf_LoChar=32;
	tiny.tf_HiChar=126;
	tiny.tf_CharData=tinyStrike;
	tiny.tf_Modulo=sizeof(tinyStrike[0]);
	tiny.tf_CharLoc=tinyLoc;
	tiny.tf_CharSpace=tiny.tf_CharKern=NULL;
	for (int i=0;i<96;++i) tinyLoc[i]=(ULONG(i*8)<<16)|5;
}

enum { TrackScroll=0x12000, ScopeButton,
       ScopeTop=118, ScopeHeight=48, GridTop=ScopeTop+ScopeHeight,
       GridStart=GridTop+18, ScrollHeight=16 };
static_assert(GridStart+GridRows*8+ScrollHeight==480,"Pattern must fit the screen");
static int cellWidth() { return smallLayout?5:8; }
static int trackEdge(int column) { return (GridLeft+GridStride*column)*cellWidth(); }
static int gridStart() { return smallLayout?17:GridStart; }
enum { PianoKey=0x13000, ExtendedKey=PianoKey+24, JamKey=ExtendedKey+24,
       PianoRelease=JamKey+24, InputScroll, ExtendedScroll, JamScroll };

class MUIBackend : public TrackerUI
{
	struct Slot { Item geometry; Object *object; };
	enum { Capacity=320 };
	Slot slots[Capacity];
	int panels[Capacity];
	enum Region { Main, Song, Instruments, Signals, Jam, Keyboard, CompactKeys, ExpandedKeys, Root, RegionCount };
	Hook hooks[RegionCount];
	Region page;
	bool samples;
	Action scopeMode;
	Object *pages,*inputPages,*lower,*lists,*toolbar,*gauges[2],*editorGroup;
	TrackerPiano keyboard,typing,jam;
	TrackerInputKeys keys;
	bool expanded;
	int inputTop() const { return expanded ? TrackerPiano::ExtendedTop : TrackerPiano::InputTop; }
	Item jamArea;
	int panelTop() const
	{
		if (page!=Jam) return inputTop();
		return TrackerPiano::JamTop+(jam.large ? 0 : TrackerPiano::HeightChange);
	}
	TrackerPanelState panelsState;
	int titleTab;

	Item currentItem(unsigned i) const
	{
		Item item=panelsState.resolve(panels[i],slots[i].geometry);
		if (smallLayout) {
			if (item.id==PATTERN_EDITOR) item.height=panelTop()-ScrollHeight;
			if (item.id==TrackScroll) item.y=panelTop()-ScrollHeight;
			if (item.id>=JamKey && item.id<PianoRelease)
				return pianoButton(jamArea,jam,JamKey,item.id-JamKey);
		}
		if (panels[i]==CONTAINER_ABOUT) {
			int tab=0;
			switch (item.id) {
			case LISTBOX_SONGTITLE: tab=BUTTON_ABOUT_SHOWTITLE; break;
			case STATICTEXT_ABOUT_TIME: case BUTTON_ABOUT_ESTIMATESONGLENGTH: tab=BUTTON_ABOUT_SHOWTIME; break;
			case PEAKLEVEL_CONTROL: tab=BUTTON_ABOUT_SHOWPEAK; break;
			}
			if (tab && tab!=titleTab) item.style|=Hidden;
		}
		return item;
	}

	Region region(int panel) const
	{
		if (!smallLayout) return Root;
		switch (panel) {
		case CONTAINER_MENU: return Main;
		case CONTAINER_ABOUT: case CONTAINER_SPEED: case CONTAINER_PATTERN: case CONTAINER_ORDERLIST:
			return Song;
		case CONTAINER_LOWRES_TINYMENU: case CONTAINER_INSTRUMENTLIST: return Instruments;
		case CONTAINER_SCOPECONTROL: case SCOPES_CONTROL: return Signals;
		case CONTAINER_LOWRES_JAMMENU: return Jam;
		case CONTAINER_INPUTDEFAULT: return CompactKeys;
		case CONTAINER_INPUTEXTENDED: return ExpandedKeys;
		default: return Root;
		}
	}
	int top(Region part) const
	{
		if (part==Root) return 0;
		if (part==Jam) return panelTop();
		if (part==CompactKeys) return TrackerPiano::InputTop;
		if (part==ExpandedKeys) return TrackerPiano::ExtendedTop;
		return TrackerPiano::ToolbarTop;
	}
	static Item pianoButton(const Item &area,const TrackerPiano &piano,int base,int k)
	{
		static const char *names[]={"C0","C1","C2","C3","C4","C5","C6","C7"};
		static const char *keys[]={"C","#","D","#","E","F","#","G","#","A","#","B"};
		const int pitch=piano.pitch(k);
		const char *label=k%12 || !pitch ? keys[k%12] : names[(pitch-1)/12];
		int height=piano.large ? TrackerPiano::LargeHeight : TrackerPiano::CompactHeight;
		auto rect=piano.keyBounds(k,area.width,height-TrackerPiano::ScrollSpace);
		return {Button,base+k,area.x+rect.x,area.y+area.height-height+rect.y,
			rect.width,rect.height,label,Tiny|(pitch ? 0u : Hidden)};
	}
	void addPiano(const Item &area)
	{
		const bool isJam=currentPanel==CONTAINER_LOWRES_JAMMENU;
		const bool isTyping=currentPanel==CONTAINER_INPUTEXTENDED;
		const int base=isJam ? JamKey : isTyping ? ExtendedKey : PianoKey;
		if (isJam) jamArea=area;
		// Allocate once. Resizing changes the visible set in place.
		TrackerPiano &piano=isJam ? jam : isTyping ? typing : keyboard;
		TrackerPiano compact=piano;
		compact.resize(false);
		for (int k=0;k<24;++k)
			create(pianoButton(area,compact,base,k));
		if (failed || count>=sizeof(slots)/sizeof(slots[0])) { failed=true; return; }
		Object *prop=MUI_NewObject(MUIC_Prop,MUIA_Prop_Horiz,TRUE,
			MUIA_Prop_Entries,TrackerPiano::Octaves,MUIA_Prop_Visible,piano.visible(),
			MUIA_Prop_First,piano.first,TAG_DONE);
		if (!prop) { failed=true; return; }
		panels[count]=currentPanel;
		slots[count++]={{List,isJam ? JamScroll : isTyping ? ExtendedScroll : InputScroll,area.x,
			area.y+area.height-TrackerPiano::ScrollSpace,area.width,TrackerPiano::ScrollSpace,"",0},prop};
	}
	unsigned count;
	int currentPanel;
	static ULONG layout(struct Hook *hook,Object *,struct MUI_LayoutMsg *msg)
	{
		auto &b=*static_cast<MUIBackend *>(hook->h_Data);
		const Region part=Region(hook-b.hooks);
		if (msg->lm_Type==MUILM_MINMAX) {
			if (!smallLayout) msg->lm_MinMax={640,480,640,480,640,480};
			else if (part==Root) msg->lm_MinMax={320,240,320,240,320,240};
			else if (part==Jam || part==Keyboard) msg->lm_MinMax={320,67,320,117,320,103};
			else if (part==CompactKeys || part==ExpandedKeys) msg->lm_MinMax={320,39,320,52,320,39};
			else msg->lm_MinMax={320,64,320,64,320,64};
			return 0;
		}
		if (msg->lm_Type!=MUILM_LAYOUT) return MUILM_UNKNOWN;
		for (unsigned i=0;i<b.count;++i) {
			if (b.region(b.panels[i])!=part) continue;
			const auto &s=b.slots[i];
			Item r=b.currentItem(i);
			if (part==Instruments && r.id==LISTBOX_SAMPLES) continue;
			if ((r.style&Hidden) && r.id!=LISTBOX_SAMPLES) continue;
			Object *child=part==Instruments && r.id==LISTBOX_INSTRUMENTS ? b.lists : s.object;
			MUI_Layout(child,r.x,r.y-b.top(part),r.width,r.height,0);
		}
		if (part==Keyboard) {
			int height=TrackerPiano::ToolbarTop-b.inputTop();
			MUI_Layout(b.inputPages,0,0,320,height,0);
			MUI_Layout(b.pages,0,height,320,64,0);
		}
		if (part==Root && smallLayout) MUI_Layout(b.lower,0,b.panelTop(),320,TrackerPiano::ToolbarBottom-b.panelTop(),0);
		return TRUE;
	}
	Object *makeRegion(Region part,Object *extra=NULL)
	{
		Hook &hook=hooks[part];
		hook={};
#ifdef __amigaos4__
		hook.h_Entry=(HOOKFUNC)layout;
#else
		hook.h_Entry=(HOOKFUNC)HookEntry;
		hook.h_SubEntry=(HOOKFUNC)layout;
#endif
		hook.h_Data=this;
		TagItem tags[Capacity+8]={{MUIA_Group_LayoutHook,(ULONG)&hook},{MUIA_InnerTop,0},
			{MUIA_InnerLeft,0},{MUIA_InnerBottom,0},{MUIA_InnerRight,0}};
		unsigned n=5;
		for (unsigned i=0;i<count;++i) {
			if (region(panels[i])!=part) continue;
			int id=slots[i].geometry.id;
			if (part==Instruments && id==LISTBOX_SAMPLES) continue;
			Object *child=part==Instruments && id==LISTBOX_INSTRUMENTS ? lists : slots[i].object;
			tags[n++]={MUIA_Group_Child,(ULONG)child};
		}
		if (part==Keyboard) tags[n++]={MUIA_Group_Child,(ULONG)inputPages};
		if (extra) tags[n++]={MUIA_Group_Child,(ULONG)extra};
		Object *group=MUI_NewObjectA(MUIC_Group,tags);
		if (part==(smallLayout?Song:Root)) toolbar=group;
		return group;
	}
public:
	void togglePanel(int id)
	{
		if (!DoMethod(toolbar,MUIM_Group_InitChange)) return;
		int panel=CONTAINER_ABOUT;
		if (id==BUTTON_ORDERLIST_EXTENT) {
			panel=CONTAINER_ORDERLIST;
			panelsState.extendedOrders=!panelsState.extendedOrders;
			SetAttrs(find(id),MUIA_Text_Contents,(ULONG)(panelsState.extendedOrders?"-":"="),TAG_DONE);
		} else if (id==BUTTON_SPEEDCONTAINERFLIP) {
			panel=CONTAINER_SPEED;
			panelsState.flippedSpeed=!panelsState.flippedSpeed;
		} else {
			SetAttrs(find(titleTab),MUIA_Selected,FALSE,TAG_DONE);
			titleTab=id;
			SetAttrs(find(titleTab),MUIA_Selected,TRUE,TAG_DONE);
			const char *heading=id==BUTTON_ABOUT_SHOWPEAK?"Peak:":id==BUTTON_ABOUT_SHOWTIME?"Time:":"Title:";
			SetAttrs(find(STATICTEXT_ABOUT_HEADING),MUIA_Text_Contents,(ULONG)heading,TAG_DONE);
		}
		for (unsigned i=0;i<count;++i)
			if (panels[i]==panel)
				SetAttrs(slots[i].object,MUIA_ShowMe,!(currentItem(i).style&Hidden),TAG_DONE);
		DoMethod(toolbar,MUIM_Group_ExitChange);
		redraw=true;
	}
	void showTempo(const TempoReadout &readout)
	{
		char rates[32];
		readout.format(rates,sizeof(rates),true);
		const char *heading=readout.enabled ? rates :
			titleTab==BUTTON_ABOUT_SHOWPEAK ? "Peak:" : titleTab==BUTTON_ABOUT_SHOWTIME ? "Time:" : "Title:";
		SetAttrs(find(STATICTEXT_ABOUT_HEADING),MUIA_Text_Contents,(ULONG)heading,TAG_DONE);
	}
	bool peaksShown() const { return titleTab==BUTTON_ABOUT_SHOWPEAK && (!smallLayout || page==Song); }
	void peak(int channel,int level) { SetAttrs(gauges[channel],MUIA_Gauge_Current,level,TAG_DONE); }
	int rows() const { return (panelTop()-ScrollHeight-gridStart())/8; }
	int pianoPitch(int id) const { return id<ExtendedKey ? keyboard.pitch(id-PianoKey) :
		id<JamKey ? typing.pitch(id-ExtendedKey) : jam.pitch(id-JamKey); }
	void scrollPiano(int id) {
		TrackerPiano &piano=id==JamScroll ? jam : id==ExtendedScroll ? typing : keyboard;
		int base=id==JamScroll ? JamKey : id==ExtendedScroll ? ExtendedKey : PianoKey;
		piano.scroll(value(find(id),MUIA_Prop_First));
		for (int k=0;k<12*piano.visible();k+=12) {
			char name[]={'C',char('0'+piano.first+k/12),0};
			SetAttrs(find(base+k),MUIA_Text_Contents,(ULONG)name,TAG_DONE);
		}
	}
	void switchInput(bool show) {
		if (expanded==show || !DoMethod(editorGroup,MUIM_Group_InitChange)) return;
		expanded=show;
		SetAttrs(inputPages,MUIA_Group_ActivePage,expanded ? 1 : 0,TAG_DONE);
		DoMethod(editorGroup,MUIM_Group_ExitChange);
		redraw=true;
	}
	void refreshInput() {
		for (unsigned i=0;i<count;++i) {
			if (panels[i]!=CONTAINER_INPUTEXTENDED) continue;
			auto &s=slots[i];
			int id=s.geometry.id;
			if (id==INPUT_BUTTON_LSHIFT || id==INPUT_BUTTON_CAPSLOCK)
				SetAttrs(s.object,MUIA_Selected,id==INPUT_BUTTON_LSHIFT ? keys.shift : keys.caps,TAG_DONE);
			else if (const auto *key=TrackerInputKeys::find(id))
				SetAttrs(s.object,MUIA_Text_Contents,(ULONG)keys.label(*key),TAG_DONE);
		}
	}
	bool typingShown() const { return expanded && page!=Jam; }
	bool editingTitle() {
		return page==Song && titleTab==BUTTON_ABOUT_SHOWTITLE &&
		       value(window,MUIA_Window_ActiveObject)==(ULONG)find(LISTBOX_SONGTITLE);
	}
	Action typeKey(int id) {
		if (keys.toggle(id)) { refreshInput(); return None; }
		Action action=None;
		if (editingTitle()) {
			Object *title=find(LISTBOX_SONGTITLE);
			if (id==INPUT_BUTTON_ENTER || id==INPUT_BUTTON_TAB) {
				SetAttrs(window,MUIA_Window_ActiveObject,0,TAG_DONE);
				action=SetTitle;
			} else {
				char buffer[21];
				const char *contents=(const char *)value(title,MUIA_String_Contents);
				snprintf(buffer,sizeof(buffer),"%s",contents ? contents : "");
				int caret=value(title,MUIA_String_BufferPos);
				if (keys.edit(buffer,20,caret,id))
					SetAttrs(title,MUIA_String_Contents,(ULONG)buffer,MUIA_String_BufferPos,caret,TAG_DONE);
			}
		} else if (activeView) {
			action=typingAction(id,activeView->medKeys,keys.shift,keys.caps,activeView->octave,input);
		}
		if (TrackerInputKeys::printable(id) && keys.consumeShift()) refreshInput();
		return action;
	}
	void resizeJam() {
		if (page!=Jam || !DoMethod(editorGroup,MUIM_Group_InitChange)) return;
		jam.resize(!jam.large);
		for (int k=12;k<24;++k)
			SetAttrs(find(JamKey+k),MUIA_ShowMe,!jam.large,TAG_DONE);
		SetAttrs(find(BUTTON_JAMMENU_TOGGLEPIANOSIZE),MUIA_Text_Contents,(ULONG)(jam.large?"=":"+"),TAG_DONE);
		Object *prop=find(JamScroll);
		SetAttrs(prop,MUIA_NoNotify,TRUE,MUIA_Prop_Visible,jam.visible(),MUIA_Prop_First,jam.first,TAG_DONE);
		scrollPiano(JamScroll);
		DoMethod(editorGroup,MUIM_Group_ExitChange);
		redraw=true;
	}
	void switchPage(int n) {
		if (page==n) return;
		bool resize=page==Jam || n==Jam;
		if (resize && !DoMethod(editorGroup,MUIM_Group_InitChange)) return;
		SetAttrs(find(BUTTON_0+page),MUIA_Selected,FALSE,TAG_DONE);
		page=Region(n);
		SetAttrs(find(BUTTON_0+page),MUIA_Selected,TRUE,TAG_DONE);
		if (page!=Jam) SetAttrs(pages,MUIA_Group_ActivePage,page,TAG_DONE);
		SetAttrs(lower,MUIA_Group_ActivePage,page==Jam?1:0,TAG_DONE);
		if (resize) {
			DoMethod(editorGroup,MUIM_Group_ExitChange);
			redraw=true;
		}
	}
	void flipList() {
		samples=!samples;
		SetAttrs(find(BUTTON_INSTRUMENT),MUIA_Text_Contents,(ULONG)(samples?"Samples":"Ins."),
			MUIA_Disabled,samples,TAG_DONE);
		SetAttrs(lists,MUIA_Group_ActivePage,samples?1:0,TAG_DONE);
	}
	bool scopesShown() const { return !smallLayout || page==Signals; }
	void setScopeMode(Action value) {
		scopeMode=value;
		SetAttrs(find(BUTTON_SCOPECONTROL_SOLO),MUIA_Selected,value==SoloVisible,TAG_DONE);
		SetAttrs(find(BUTTON_SCOPECONTROL_MUTE),MUIA_Selected,value==MuteVisible,TAG_DONE);
		SetAttrs(find(BUTTON_SCOPECONTROL_REC),MUIA_Selected,value==ArmTrack,TAG_DONE);
	}
	Action scopeAction() const { return scopeMode; }
	void recordState(bool entry) {
		for (unsigned i=0;i<count;++i)
			if (slots[i].geometry.id==MAINMENU_EDIT)
				SetAttrs(slots[i].object,MUIA_Selected,entry,TAG_DONE);
	}
	Object *find(int id)
	{
		for (unsigned i=0;i<count;++i)
			if (slots[i].geometry.id==id) return slots[i].object;
		return NULL;
	}

	void create(const Item &item) override
	{
		int id=item.id;
		if (item.kind==Panel) { currentPanel=id; return; }
		if (((item.style&Hidden) && !(smallLayout && id==LISTBOX_SAMPLES) &&
		     currentPanel!=CONTAINER_SPEED && currentPanel!=CONTAINER_ORDERLIST) ||
		    currentPanel==CONTAINER_OPENREMOVETABS || item.kind==Tabs)
			return;
		if (count>=sizeof(slots)/sizeof(slots[0])) { failed=true; return; }
		Object *obj=NULL;
		TextFont *face=(item.style&Tiny) || (item.text && strlen(item.text)*8+2>unsigned(item.width)) ? &tiny:font;
		switch (item.kind) {
		case Peak:
			for (auto &g:gauges)
				g=MUI_NewObject(MUIC_Gauge,InnerSpacing(0,0),MUIA_Gauge_Horiz,TRUE,MUIA_Gauge_Max,512,TAG_DONE);
			obj=MUI_NewObject(MUIC_Group,InnerSpacing(0,0),MUIA_Group_Spacing,1,
				Child,(ULONG)gauges[0],Child,(ULONG)gauges[1],TAG_DONE);
			break;
		case Button:
			if (item.height==28 && (id==MAINMENU_PLAY_SONG || id==MAINMENU_STOP || id==MAINMENU_EDIT)) {
				ULONG symbol=id==MAINMENU_STOP ? MUII_TapeStop : id==MAINMENU_EDIT ? MUII_TapeRecord : MUII_TapePlay;
				obj=MUI_NewObject(MUIC_Image,ImageButtonFrame,InnerSpacing(id==MAINMENU_EDIT?2:8,id==MAINMENU_EDIT?9:8),
					MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_Background,MUII_ButtonBack,
					MUIA_Image_FreeHoriz,TRUE,MUIA_Image_FreeVert,TRUE,MUIA_Image_Spec,symbol,
					MUIA_CycleChain,TRUE,TAG_DONE);
				break;
			}
			obj=MUI_NewObject(MUIC_Text,MUIA_Frame,item.height<10?MUIV_Frame_None:MUIV_Frame_Button,
				InnerSpacing(0,item.height>face->tf_YSize+2 ? (item.height-face->tf_YSize-2)/2 : 0),
				MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_Background,MUII_ButtonBack,
				MUIA_CycleChain,currentPanel!=CONTAINER_INPUTEXTENDED && currentPanel!=CONTAINER_INPUTDEFAULT,
				MUIA_Font,(ULONG)face,MUIA_Text_PreParse,(ULONG)"\33c",
				MUIA_Text_SetVMax,FALSE,MUIA_Text_Contents,(ULONG)(item.style&Vertical ? "F":item.text),MUIA_Text_SetMin,FALSE,TAG_DONE);
			break;
		case Label:
			obj=MUI_NewObject(MUIC_Text,InnerSpacing(0,0),MUIA_Font,(ULONG)face,
				MUIA_Text_SetVMax,FALSE,MUIA_Text_Contents,(ULONG)(item.style&Vertical ? "F":item.text),MUIA_Text_SetMin,FALSE,TAG_DONE);
			break;
		case List:
			if (id==LISTBOX_SONGTITLE)
				obj=MUI_NewObject(MUIC_String,StringFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
					MUIA_String_MaxLen,21,TAG_DONE);
			else
				obj=MUI_NewObject(MUIC_List,InputListFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
					MUIA_List_ConstructHook,MUIV_List_ConstructHook_String,
					MUIA_List_DestructHook,MUIV_List_DestructHook_String,TAG_DONE);
			break;
		case Piano:
			addPiano(item);
			return;
		case Scopes:
			// A native framed area per visible channel. Only the signal inside
			// each frame is drawn directly.
			if (count+gridTracks()>sizeof(slots)/sizeof(slots[0])) { failed=true; return; }
			for (int c=0;c<gridTracks();++c) {
				obj=(Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_UserData,ScopeButton+c,
					MUIA_ShortHelp,(ULONG)"Shift-click to arm for recording",
					MUIA_Frame,MUIV_Frame_Text,InnerSpacing(0,0),
					MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,
					MUIA_Background,MUII_SHADOW,TAG_DONE);
				if (!obj) { failed=true; return; }
				panels[count]=SCOPES_CONTROL;
				int width=smallLayout ? item.width/gridTracks() : GridStride*8;
				slots[count++]={{Scopes,ScopeButton+c,smallLayout?c*width:trackEdge(c),item.y,width,item.height,"",0},obj};
			}
			return;
		case Pattern: {
			if (failed || count+2>sizeof(slots)/sizeof(slots[0])) { failed=true; return; }
			Object *scroll=MUI_NewObject(MUIC_Prop,MUIA_Prop_Horiz,TRUE,
				MUIA_Prop_Entries,gridTracks(),MUIA_Prop_Visible,gridTracks(),TAG_DONE);
			if (!scroll) { failed=true; return; }
			panels[count]=0;
			slots[count++]={{List,TrackScroll,item.x,item.y+item.height-ScrollHeight,item.width,ScrollHeight,"",0},scroll};
			obj=(Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_UserData,PATTERN_EDITOR,MUIA_InputMode,MUIV_InputMode_RelVerify,
				MUIA_ShowSelState,FALSE,MUIA_Background,MUII_SHADOW,TAG_DONE);
			break;
		}
		default: break;
		}
		if (obj && item.kind==List && id!=LISTBOX_SONGTITLE)
			obj=MUI_NewObject(MUIC_Listview,MUIA_Listview_List,(ULONG)obj,
				id==LISTBOX_ORDERLIST ? MUIA_Listview_ScrollerPos:TAG_IGNORE,MUIV_Listview_ScrollerPos_None,TAG_DONE);
		if (!obj) { failed=true; return; }
		if (item.kind==Button) transportHelp(obj,playButtonAction(id,false));
		panels[count]=currentPanel;
		slots[count++]={item,obj};
		if ((currentItem(count-1).style&Hidden) && id!=LISTBOX_SAMPLES)
			SetAttrs(obj,MUIA_ShowMe,FALSE,TAG_DONE);
		if (item.kind==Pattern) {
			auto &area=slots[count-1].geometry;
			area.height-=ScrollHeight;
		}
	}

	void endPanel() override { currentPanel=0; }
	bool failed;
	Object *root(bool classicLayout)
	{
		failed=samples=false;
		scopeMode=MuteVisible;
		titleTab=BUTTON_ABOUT_SHOWTITLE;
		panelsState={};
		page=Main;
		expanded=false;
		keys=TrackerInputKeys();
		keyboard=typing=jam=TrackerPiano();
		jam.resize(true);
		count=currentPanel=0;
		buildTrackerLayout(*this,smallLayout?320:640,smallLayout?240:480,classicLayout,ScopeHeight);
		if (failed) {
			for (unsigned i=0;i<count;++i) MUI_DisposeObject(slots[i].object);
			return NULL;
		}
		if (!smallLayout) return makeRegion(Root);
		// Native page groups preserve the pattern and keyboard while
		// switching toolbars. Only Jam needs the keyboard space as well.
		lists=MUI_NewObject(MUIC_Group,InnerSpacing(0,0),MUIA_Group_PageMode,TRUE,
			Child,(ULONG)find(LISTBOX_INSTRUMENTS),Child,(ULONG)find(LISTBOX_SAMPLES),TAG_DONE);
		pages=MUI_NewObject(MUIC_Group,InnerSpacing(0,0),MUIA_Group_PageMode,TRUE,
			Child,(ULONG)makeRegion(Main),Child,(ULONG)makeRegion(Song),
			Child,(ULONG)makeRegion(Instruments),Child,(ULONG)makeRegion(Signals),TAG_DONE);
		inputPages=MUI_NewObject(MUIC_Group,InnerSpacing(0,0),MUIA_Group_PageMode,TRUE,
			Child,(ULONG)makeRegion(CompactKeys),Child,(ULONG)makeRegion(ExpandedKeys),TAG_DONE);
		if (!inputPages) return NULL;
		lower=MUI_NewObject(MUIC_Group,InnerSpacing(0,0),MUIA_Group_PageMode,TRUE,
			Child,(ULONG)makeRegion(Keyboard,pages),Child,(ULONG)makeRegion(Jam),TAG_DONE);
		if (!lists || !pages || !lower) return NULL;
		editorGroup=makeRegion(Root,lower);
		return editorGroup;
	}
	void connect()
	{
		for (unsigned i=0;i<count;++i) {
			auto &s=slots[i];
			int id=s.geometry.id;
			if (s.geometry.kind==Label || s.geometry.kind==Peak) continue;
			if ((id>=PianoKey && id<PianoRelease) ||
			    (panels[i]==CONTAINER_INPUTEXTENDED && TrackerInputKeys::noteOffset(id)>=0)) {
				DoMethod(s.object,MUIM_Notify,MUIA_Pressed,TRUE,application,2,MUIM_Application_ReturnID,id);
				DoMethod(s.object,MUIM_Notify,MUIA_Pressed,FALSE,application,2,MUIM_Application_ReturnID,PianoRelease);
				continue;
			}
			ULONG attr=MUIA_Pressed;
			if (s.geometry.kind==List) attr=id==LISTBOX_SONGTITLE ? MUIA_String_Acknowledge : MUIA_List_Active;
			if (id==TrackScroll || id==JamScroll || id==InputScroll || id==ExtendedScroll) attr=MUIA_Prop_First;
			DoMethod(s.object,MUIM_Notify,attr,attr==MUIA_Pressed?FALSE:MUIV_EveryTime,
				application,2,MUIM_Application_ReturnID,id);
		}
	}
} normal;

static bool openStandard(bool classicLayout)
{
	TextAttr attr={(STRPTR)"topaz.font",8,FS_NORMAL,FPF_ROMFONT};
	font=OpenFont(&attr);
	if (!font) return false;
	prepareTiny();
	UWORD pens[]={1,0,1,2,3,UWORD(twoPlanes?2:4),1,0,2,1,2,1,(UWORD)~0};
	UWORD palette[16];
	MEDPalette::standardPens(palette,NULL);
	if (!editorScreen(pens,palette,smallLayout?240:480)) return false;
	if (!show(normal.root(classicLayout),MILKYTRACKER_VERSION_STRING,classicScreen)) return false;
	normal.connect();
	SetAttrs(normal.find(BUTTON_ABOUT_SHOWTITLE),MUIA_Selected,TRUE,TAG_DONE);
	if (smallLayout) { SetAttrs(normal.find(BUTTON_0),MUIA_Selected,TRUE,TAG_DONE); normal.setScopeMode(MuteVisible); }
	return true;
}

static void number(int id,int n)
{
	char buf[16];
	switch (id) {
	case STATICTEXT_SPEED_BPM: snprintf(buf,sizeof(buf),"%03d",n); break;
	case STATICTEXT_SPEED_SPEED: case STATICTEXT_SPEED_OCTAVE: case STATICTEXT_SPEED_PATTERNADD:
		snprintf(buf,sizeof(buf),"%02d",n);
		break;
	case STATICTEXT_PATTERN_LENGTH: snprintf(buf,sizeof(buf),"%03X",n); break;
	default: snprintf(buf,sizeof(buf),"%02X",n); break;
	}
	Object *obj=normal.find(id);
	if (obj) SetAttrs(obj,MUIA_Text_Contents,(ULONG)buf,TAG_DONE);
}

static void showList(int id,const char *entries,int count,int stride,int active)
{
	Object *list=normal.find(id);
	SetAttrs(list,MUIA_List_Quiet,TRUE,TAG_DONE);
	DoMethod(list,MUIM_List_Clear);
	for (int i=0;i<count;++i)
		DoMethod(list,MUIM_List_InsertSingle,(ULONG)(entries+i*stride),MUIV_List_Insert_Bottom);
	DoMethod(list,MUIM_NoNotifySet,MUIA_List_Active,active);
	SetAttrs(list,MUIA_List_Quiet,FALSE,TAG_DONE);
}

static Action standardAction(ULONG id)
{
	const Action pattern=patternAction(id);
	if (pattern!=None) return pattern;
	auto section=trackerSectionFor(id);
	if (section!=TrackerSection::None) {
		input=int(section);
		return OpenSection;
	}
	if (id>=ScopeButton && id<ScopeButton+gridTracks()) {
		input=id-ScopeButton;
		return recordingAction(normal.scopeAction(),shiftClick,input);
	}
	if (smallLayout && id>=BUTTON_0 && id<=BUTTON_4) { normal.switchPage(id-BUTTON_0); return None; }
	if (id==PianoRelease) return ReleaseNote;
	if (id>=PianoKey && id<PianoRelease) { input=normal.pianoPitch(id); return input ? PreviewNote : None; }
	if (id==INPUT_BUTTON_EXPAND || id==INPUT_BUTTON_SHRINK) {
		normal.switchInput(id==INPUT_BUTTON_EXPAND);
		return None;
	}
	if (normal.typingShown() && (TrackerInputKeys::printable(id) || id==INPUT_BUTTON_BACK ||
	    id==INPUT_BUTTON_DEL || id==INPUT_BUTTON_LSHIFT || id==INPUT_BUTTON_CAPSLOCK))
		return normal.typeKey(id);
	if (id>=INPUT_BUTTON_0 && id<=INPUT_BUTTON_F) { input=id-INPUT_BUTTON_0; return EnterHex; }
	switch (id) {
	case InputScroll: case ExtendedScroll: case JamScroll: normal.scrollPiano(id); return None;
	case BUTTON_JAMMENU_TOGGLEPIANOSIZE: normal.resizeJam(); return None;
	case BUTTON_APP_EXIT: return Quit;
	case BUTTON_ABOUT_SHOWTITLE: case BUTTON_ABOUT_SHOWTIME: case BUTTON_ABOUT_SHOWPEAK:
	case BUTTON_SPEEDCONTAINERFLIP: case BUTTON_ORDERLIST_EXTENT:
		normal.togglePanel(id);
		return None;
	case BUTTON_ABOUT_ESTIMATESONGLENGTH: return EstimateTime;
	case BUTTON_ABOUT_FOLLOWSONG: return ToggleFollow;
	case BUTTON_ABOUT_WRAPCURSOR: return ToggleWrap;
	case BUTTON_INSTRUMENT: return ToggleInstrument;
	case BUTTON_INSTRUMENTS_FLIP: normal.flipList(); return None;
	case BUTTON_JAMMENU_NEXTORDERLIST: return NextOrder;
	case BUTTON_JAMMENU_PREVORDERLIST: return PrevOrder;
	case BUTTON_JAMMENU_NEXTINSTRUMENT: return NextInstrument;
	case BUTTON_JAMMENU_PREVINSTRUMENT: return PrevInstrument;
	case BUTTON_SCOPECONTROL_MUTE: normal.setScopeMode(MuteVisible); return None;
	case BUTTON_SCOPECONTROL_SOLO: normal.setScopeMode(SoloVisible); return None;
	case BUTTON_SCOPECONTROL_REC: normal.setScopeMode(ArmTrack); return None;
	case INPUT_BUTTON_INS: return InsertCell;
	case INPUT_BUTTON_DEL: return DeleteCell;
	case INPUT_BUTTON_BACK: return EraseNote;
	case INPUT_BUTTON_INSLINE: return InsertLine;
	case INPUT_BUTTON_BACKLINE: return DeleteLine;
	case INPUT_BUTTON_KEYOFF: return NoteOff;
	case MAINMENU_QUICKOPTIONS: return Quick;
	case MAINMENU_PLAY_SONG: case MAINMENU_PLAY_PATTERN: return playButtonAction(id,shiftClick);
	case MAINMENU_PLAY_POSITION: return ContinueSong;
	case MAINMENU_STOP: return Stop;
	case MAINMENU_LOAD: case MAINMENU_DISKMENU: return Open;
	case MAINMENU_SAVE: case MAINMENU_SAVEAS: return Save;
	case MAINMENU_ABOUT: return About;
	case MAINMENU_EDIT: return ToggleEntry;
	case TrackScroll: input=value(normal.find(id),MUIA_Prop_First); return SetFirstTrack;
	case MAINMENU_ZAP: return ClearSong;
	case BUTTON_INSTRUMENTEDITOR_CLEAR: return ClearInstrument;
	case BUTTON_SAMPLE_LOAD: return LoadSample;
	case BUTTON_SAMPLE_SAVE: return SaveSample;
	case BUTTON_SAMPLE_EDIT_CLEAR: return ClearSample;
	case BUTTON_INSTRUMENTEDITOR_LOAD: return LoadInstrument;
	case BUTTON_INSTRUMENTEDITOR_SAVE: return SaveInstrument;
	case BUTTON_ORDERLIST_INSERT: return DuplicateOrder;
	case BUTTON_ORDERLIST_DELETE: return DeleteOrder;
	case BUTTON_ORDERLIST_SEQENTRY: return SeqOrder;
	case BUTTON_ORDERLIST_CLNENTRY: return CloneOrder;
	case BUTTON_ORDERLIST_NEXT: return IncBlock;
	case BUTTON_ORDERLIST_PREVIOUS: return DecBlock;
	case BUTTON_ORDERLIST_SONGLENGTH_PLUS: return Longer;
	case BUTTON_ORDERLIST_SONGLENGTH_MINUS: return Shorter;
	case BUTTON_ORDERLIST_REPEAT_PLUS: return IncRepeat;
	case BUTTON_ORDERLIST_REPEAT_MINUS: return DecRepeat;
	case BUTTON_BPM_PLUS: return Faster;
	case BUTTON_BPM_MINUS: return Slower;
	case BUTTON_SPEED_PLUS: return MoreTicks;
	case BUTTON_SPEED_MINUS: return FewerTicks;
	case BUTTON_OCTAVE_PLUS: return NextOctave;
	case BUTTON_OCTAVE_MINUS: return PrevOctave;
	case BUTTON_ADD_PLUS: return MoreStep;
	case BUTTON_ADD_MINUS: return LessStep;
	case BUTTON_MENU_ITEM_ADDCHANNELS: return MoreChannels;
	case BUTTON_MENU_ITEM_SUBCHANNELS: return FewerChannels;
	case BUTTON_INSTRUMENTS_PLUS: return AddInstrument;
	case BUTTON_INSTRUMENTS_MINUS: return RemoveInstrument;

	case LISTBOX_SONGTITLE: return SetTitle;
	case LISTBOX_INSTRUMENTS: input=1+value(normal.find(id),MUIA_List_Active); return SetInstrument;
	case LISTBOX_ORDERLIST: input=value(normal.find(id),MUIA_List_Active); return SetOrder;
	case LISTBOX_SAMPLES: input=value(normal.find(id),MUIA_List_Active); return SetSample;
	case PATTERN_EDITOR: {
		struct Window *w=nativeWindow();
		Object *grid=normal.find(PATTERN_EDITOR);
		int x=w->MouseX-WORD(value(grid,MUIA_LeftEdge));
		int y=w->MouseY-WORD(value(grid,MUIA_TopEdge))-(smallLayout?17:18);
		if (x<GridLeft*cellWidth() || y<0 || y>=gridRows()*8) return None;
		input=(x-GridLeft*cellWidth())/(GridStride*cellWidth());
		if (input>=gridTracks()) return None;
		const auto action=patternClick(shiftClick,!activeView || activeView->options.mouseCursor);
		if (action==MuteVisible) return action;
		selectedColumn=MEDStandardFields::at((x-trackEdge(input))/cellWidth()-1);
		input+=(y/8)*gridTracks();
		return action;
	}
	default: return None;
	}
}

static void standardLists(ModuleEditor &module)
{
	char list[ModuleEditor::MAX_INSTRUMENTS][24]={};
	int ins=module.getCurrentInstrumentIndex();
	for (int i=0;i<module.getNumInstruments();++i) {
		snprintf(list[i],24,"%02X ",i+1);
		module.getInstrumentName(i,list[i]+3,16);
	}
	showList(LISTBOX_INSTRUMENTS,list[0],module.getNumInstruments(),24,ins);
	if (ins<0 || ins>=module.getNumInstruments()) return;
	memset(list,0,sizeof(list));
	for (int i=0;i<module.getNumSamples(ins);++i) {
		snprintf(list[i],24,"%02X ",i);
		module.getSampleName(ins,i,list[i]+3,16);
	}
	showList(LISTBOX_SAMPLES,list[0],module.getNumSamples(ins),24,module.getCurrentSampleIndex());
}

static View lastNormal;

static void paintSignal(RastPort &rp,Object *object,const View &v,int c,bool all)
{
	const int top=_mtop(object),bottom=_mbottom(object);
	const int left=_mleft(object),right=_mright(object);
	if (right-left<32 || bottom-top<18) return;
	const bool visible=v.firstTrack+c<v.tracks;
	const int mid=(top+10+bottom)/2;
	if (all || lastNormal.firstTrack!=v.firstTrack || lastNormal.tracks!=v.tracks ||
	    v.armed[c]!=lastNormal.armed[c] || v.muted[c]!=lastNormal.muted[c]) {
		SetAPen(&rp,pen(7));
		RectFill(&rp,left,top,right,bottom);
		if (!visible) return;
		SetBPen(&rp,pen(7));
		SetAPen(&rp,pen(v.muted[c]?5:4));
		char label[12];
		snprintf(label,sizeof(label),"%02d%s%s",v.firstTrack+c+1,v.armed[c]?"R":"",v.muted[c]?" MUTE":"");
		// Reserve room for the longest label (e.g. "02R MUTE") so
		// toggling mute never writes through the adjoining scope frame.
		TextFont *face=right-left+1<8*font->tf_XSize+2 ? &tiny : font;
		SetFont(&rp,face);
		Move(&rp,left+2,top+face->tf_Baseline+1);
		Text(&rp,label,strlen(label));
	}
	if (!visible) return;
	// Pens 7 and 15 differ in one bit. Only redraw that bitplane for the trace.
	if (!windowed && !twoPlanes) SetWriteMask(&rp,8);
	SetAPen(&rp,pen(7));
	RectFill(&rp,left,top+10,right-5,bottom);
	SetAPen(&rp,pen(15));
	SetBPen(&rp,pen(7));
	if (!v.levels[c] || v.muted[c]) {
		RectFill(&rp,left+1,mid,right-1,mid);
	} else {
		WORD points[48*2];
		for (int i=0;i<48;++i) {
			points[i*2]=left+1+i*(right-left-8)/47;
			points[i*2+1]=mid-v.trace[c][i]*(bottom-mid-1)/32;
		}
		Move(&rp,points[0],points[1]);
		PolyDraw(&rp,47,points+2);
	}
	if (!windowed && !twoPlanes) SetWriteMask(&rp,0xff);
	int level=std::min(512,v.levels[c]);
	int y=bottom-level*(bottom-top)/512;
	SetAPen(&rp,pen(7));
	if (y>top) RectFill(&rp,right-4,top,right-1,y-1);
	SetAPen(&rp,pen(6));
	RectFill(&rp,right-4,y,right-1,bottom);
}

static void paintNormal(const View &v,bool all)
{
	View &last=lastNormal;
	struct Window *w=nativeWindow();
	if (!w) return;
	if (all || v.link!=last.link) normal.showTempo(v.link);
	if (all || v.bpm!=last.bpm) number(STATICTEXT_SPEED_BPM,v.bpm);
	if (all || v.ticks!=last.ticks) number(STATICTEXT_SPEED_SPEED,v.ticks);
	if (all || v.orderCount!=last.orderCount) number(STATICTEXT_ORDERLIST_SONGLENGTH,v.orderCount);
	if (all || v.block!=last.block) number(STATICTEXT_PATTERN_INDEX,v.block);
	if (all || v.rowCount!=last.rowCount) number(STATICTEXT_PATTERN_LENGTH,v.rowCount);
	if (all || v.repeat!=last.repeat) number(STATICTEXT_ORDERLIST_REPEAT,v.repeat);
	if (all || v.octave!=last.octave) number(STATICTEXT_SPEED_OCTAVE,v.octave);
	if (all || v.step!=last.step) number(STATICTEXT_SPEED_PATTERNADD,v.step);
	if (all || v.mainVolume!=last.mainVolume) number(STATICTEXT_SPEED_MAINVOL,v.mainVolume);
	if (all || v.seconds!=last.seconds || v.estimate!=last.estimate) {
		char time[32];
		snprintf(time,sizeof(time),"%02d:%02d",v.seconds/60,v.seconds%60);
		if (v.estimate>=0)
			snprintf(time+strlen(time),sizeof(time)-strlen(time)," / %02d:%02d",v.estimate/60,v.estimate%60);
		SetAttrs(normal.find(STATICTEXT_ABOUT_TIME),MUIA_Text_Contents,(ULONG)time,TAG_DONE);
	}
	if (normal.peaksShown())
		for (int c=0;c<2;++c) if (all || v.peaks[c]!=last.peaks[c]) normal.peak(c,v.peaks[c]);
	if (strcmp(v.title,last.title))
		SetAttrs(normal.find(LISTBOX_SONGTITLE),MUIA_String_Contents,(ULONG)v.title,TAG_DONE);
	if (v.orderCount!=last.orderCount || memcmp(v.orders,last.orders,sizeof(v.orders))) {
		char list[256][6];
		for (int i=0;i<v.orderCount;++i) snprintf(list[i],6,"%02X %02X",i,v.orders[i]);
		showList(LISTBOX_ORDERLIST,list[0],v.orderCount,6,v.order);
	} else if (v.order!=last.order)
		DoMethod(normal.find(LISTBOX_ORDERLIST),MUIM_NoNotifySet,MUIA_List_Active,v.order);
	if (all || last.entry!=v.entry) normal.recordState(v.entry);
	if (all || last.chord!=v.chord)
		SetAttrs(normal.find(BUTTON_PATTERN_CHORD),MUIA_Selected,v.chord,TAG_DONE);
	if (all || last.instrumentEnabled!=v.instrumentEnabled)
		SetAttrs(normal.find(BUTTON_INSTRUMENT),MUIA_Selected,v.instrumentEnabled,TAG_DONE);
	if (all || last.follow!=v.follow)
		SetAttrs(normal.find(BUTTON_ABOUT_FOLLOWSONG),MUIA_Selected,v.follow,TAG_DONE);
	if (all || last.wrap!=v.wrap) {
		Object *wrap=normal.find(BUTTON_ABOUT_WRAPCURSOR);
		if (wrap) SetAttrs(wrap,MUIA_Selected,v.wrap,TAG_DONE);
	}
	if (smallLayout) {
		if (all || v.order!=last.order) number(STATICTEXT_JAMMENU_CURORDER,v.order);
		if (all || v.block!=last.block) number(STATICTEXT_JAMMENU_CURPATTERN,v.block);
		if (all || v.ins!=last.ins) number(STATICTEXT_JAMMENU_CURINSTRUMENT,v.ins);
	}
	if (all || last.firstTrack!=v.firstTrack || last.tracks!=v.tracks ||
	    memcmp(last.muted,v.muted,sizeof(v.muted)) || last.entry!=v.entry) {
		SetAttrs(normal.find(TrackScroll),MUIA_NoNotify,TRUE,
			MUIA_Prop_Entries,v.tracks<gridTracks()?gridTracks():v.tracks,
			MUIA_Prop_Visible,gridTracks(),MUIA_Prop_First,v.firstTrack,TAG_DONE);
	}
	for (int c=0;normal.scopesShown() && c<gridTracks();++c)
		if (all || v.firstTrack!=last.firstTrack || v.tracks!=last.tracks ||
		    v.armed[c]!=last.armed[c] || v.muted[c]!=last.muted[c] || v.levels[c]!=last.levels[c] ||
		    memcmp(v.trace[c],last.trace[c],sizeof(v.trace[c])))
			MUI_Redraw(normal.find(ScopeButton+c),all?MADF_DRAWOBJECT:MADF_DRAWUPDATE);
	if (all || v.entry!=last.entry || v.firstTrack!=last.firstTrack || v.tracks!=last.tracks ||
	    v.cursor!=last.cursor || v.editing.column!=last.editing.column || v.row!=last.row || memcmp(v.highlighted,last.highlighted,sizeof(v.highlighted)) ||
	    memcmp(v.selected,last.selected,sizeof(v.selected)) || memcmp(v.lines,last.lines,sizeof(v.lines)))
		MUI_Redraw(normal.find(PATTERN_EDITOR),all?MADF_DRAWOBJECT:MADF_DRAWUPDATE);
	last=v;
}

static void paintPattern(RastPort &rp,const View &v,const View &last,bool all)
{
	Object *grid=normal.find(PATTERN_EDITOR);
	const int left=WORD(value(grid,MUIA_LeftEdge)), top=WORD(value(grid,MUIA_TopEdge));
	const int base=top+(smallLayout?17:18);
	const int width=smallLayout?320:640;
	const int chars=width/cellWidth();
	const int baseline=smallLayout?6:font->tf_Baseline;
	if (all || last.entry!=v.entry || last.medKeys!=v.medKeys) {
		SetAPen(&rp,pen(1));
		RectFill(&rp,left,top,left+width-1,base-1);
		SetBPen(&rp,pen(1));
		SetAPen(&rp,pen(4));
		const char *hint=v.medKeys ? (v.entry?"EDIT  /  ESC TO STOP EDITING":"NOTE  /  USE ESC TO RECORD") : v.entry?"EDIT  /  SPACE TO STOP EDITING":"NOTE  /  USE SPACE TO RECORD";
		Move(&rp,left+32,base-4);
		Text(&rp,hint,strlen(hint));
	}
	const bool rebuild=all || v.tracks!=last.tracks || v.firstTrack!=last.firstTrack;
	const int center=gridRows()/2;
	const int middle=gridStart()+center*8;
	// Workbench owns its planes and DEP2 has no separate glyph plane.
	// Use the clipped window RastPort for both.
	if (windowed || twoPlanes) {
		// Leave the first character cell of each track untouched on
		// updates. Its divider is static even on a two-plane Workbench.
		if (rebuild) {
			SetAPen(&rp,pen(1));
			RectFill(&rp,left,base,left+width-1,base+gridRows()*8-1);
			SetAPen(&rp,pen(0));
			for (int c=0;c<gridTracks() && v.firstTrack+c<=v.tracks;++c) {
				int x=left+trackEdge(c);
				RectFill(&rp,x,base,x,base+gridRows()*8-1);
			}
		}
		const int bottom=nativeWindow()->Height;
		for (int r=0;r<gridRows();++r) {
			int y=base+r*8;
			if (y+8<=0 || y>=bottom) continue;
			bool selection=r==center && (v.cursor!=last.cursor || v.entry!=last.entry || v.editing.column!=last.editing.column);
			if (!rebuild && !selection && v.selected[r]==last.selected[r] && v.highlighted[r]==last.highlighted[r] &&
			    !memcmp(v.lines[r],last.lines[r],80)) continue;
			SetAPen(&rp,pen(r==center?1:2));
			SetBPen(&rp,pen(r==center?2:1));
			Move(&rp,left,y+baseline);
			if (v.highlighted[r]) SetDrMd(&rp,JAM2|INVERSVID);
			Text(&rp,v.lines[r],GridLeft);
			if (v.highlighted[r]) SetDrMd(&rp,JAM2);
			for (int c=0;c<gridTracks() && v.firstTrack+c<v.tracks;++c) {
				int x=GridLeft+1+c*GridStride;
				const bool selected=v.selected[r]&(1u<<c);
				if (!rebuild && !selection && !((v.selected[r]^last.selected[r])&(1u<<c)) &&
				    !memcmp(v.lines[r]+x,last.lines[r]+x,GridStride-1)) continue;
				Move(&rp,left+x*cellWidth(),y+baseline);
				if (selected) SetDrMd(&rp,JAM2|INVERSVID);
				Text(&rp,v.lines[r]+x,GridStride-1);
				if (selected) SetDrMd(&rp,JAM2);
				if (r==center && v.cursor==v.firstTrack+c) {
					SetBPen(&rp,pen(v.entry?5:6));
					const int field=x+MEDStandardFields::offset(v.editing.column);
					Move(&rp,left+field*cellWidth(),y+baseline);
					Text(&rp,v.lines[r]+field,v.editing.column ? 1 : 3);
					SetBPen(&rp,pen(2));
				}
			}
		}
		return;
	}
	// Keep the background, selection and separators in the lower three
	// planes. One native Text call then updates a full row in plane 3.
	if (rebuild) {
		SetAPen(&rp,pen(1));
		RectFill(&rp,0,gridStart(),width-1,gridStart()+gridRows()*8-1);
	}
	if (rebuild || last.cursor!=v.cursor || last.entry!=v.entry || last.editing.column!=v.editing.column) {
		SetWriteMask(&rp,7);
		SetAPen(&rp,pen(4));
		RectFill(&rp,0,middle,width-1,middle+7);
		if (v.cursor>=v.firstTrack && v.cursor<v.firstTrack+gridTracks()) {
			int x=trackEdge(v.cursor-v.firstTrack)+(1+MEDStandardFields::offset(v.editing.column))*cellWidth();
			SetAPen(&rp,pen(v.entry?5:6));
			RectFill(&rp,x,middle,x+(v.editing.column?1:3)*cellWidth()-1,middle+7);
		}
		SetAPen(&rp,pen(0));
		for (int c=0;c<gridTracks() && v.firstTrack+c<=v.tracks;++c) {
			int x=trackEdge(c);
			RectFill(&rp,x,rebuild?gridStart():middle,x,rebuild?gridStart()+gridRows()*8-1:middle+7);
		}
	}
	SetWriteMask(&rp,8);
	SetAPen(&rp,pen(9));
	SetBPen(&rp,pen(1));
	// Scroll just the glyph plane. A jump, edit or repaint may have
	// invalidated the overlap, so verify it before reusing screen pixels.
	int delta=v.row-last.row;
	int first=0, end=gridRows();
	if (!rebuild && delta && delta>-gridRows() && delta<gridRows()) {
		int from=std::max(delta,0),to=std::max(-delta,0);
		int rows=gridRows()-from-to;
		if (!memcmp(v.selected+to,last.selected+from,rows) &&
		    !memcmp(v.highlighted+to,last.highlighted+from,rows*sizeof(bool)) &&
		    !memcmp(v.lines+to,last.lines+from,rows*sizeof(v.lines[0]))) {
			ClipBlit(&rp,0,gridStart()+from*8,&rp,0,gridStart()+to*8,width,rows*8,0xc0);
			if (delta>0) first=rows;
			else end=to;
		}
	}
	for (int r=first;r<end;++r) {
		if (!rebuild && v.selected[r]==last.selected[r] && v.highlighted[r]==last.highlighted[r] && !memcmp(v.lines[r],last.lines[r],80)) continue;
		Move(&rp,0,gridStart()+8*r+baseline);
		if (v.highlighted[r]) {
			// Invert just the number in the scrolling glyph plane. Keep
			// the cursor stripe and dividers in the lower planes intact.
			SetDrMd(&rp,JAM2|INVERSVID);
			Text(&rp,v.lines[r],GridLeft);
			SetDrMd(&rp,JAM2);
		}
		int start=v.highlighted[r]?GridLeft:0;
		// Invert only selected glyph cells. Divider positions remain spaces
		// in this plane so the fixed track borders show through.
		for (int c=0;v.selected[r] && c<gridTracks();++c) if (v.selected[r]&(1u<<c)) {
			const int x=GridLeft+1+c*GridStride;
			Text(&rp,v.lines[r]+start,x-start);
			SetDrMd(&rp,JAM2|INVERSVID);
			Text(&rp,v.lines[r]+x,GridStride-1);
			SetDrMd(&rp,JAM2);
			start=x+GridStride-1;
		}
		if (start<chars) Text(&rp,v.lines[r]+start,chars-start);
	}
}
}

int gridRows() { return smallLayout ? normal.rows() : GridRows; }
