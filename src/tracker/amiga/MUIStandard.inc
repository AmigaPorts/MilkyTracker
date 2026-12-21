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

enum { TrackScroll=0x10000, ScopeButton,
       ScopeTop=118, ScopeHeight=48, GridTop=ScopeTop+ScopeHeight,
       GridStart=GridTop+18, ScrollHeight=16 };
static_assert(GridStart+GridRows*8+ScrollHeight==480,"Pattern must fit the screen");
static int trackEdge(int column) { return (GridLeft+GridStride*column)*8; }
class MUIBackend : public TrackerUI
{
	struct Slot { Item geometry; Object *object; };
	Slot slots[128];
	unsigned count;
	int currentPanel;
	struct Hook hook;
	static ULONG layout(struct Hook *hook,Object *,struct MUI_LayoutMsg *msg)
	{
		auto &b=*static_cast<MUIBackend *>(hook->h_Data);
		if (msg->lm_Type==MUILM_MINMAX) {
			msg->lm_MinMax={640,480,640,480,640,480};
			return 0;
		}
		if (msg->lm_Type!=MUILM_LAYOUT) return MUILM_UNKNOWN;
		for (unsigned i=0;i<b.count;++i) {
			const auto &s=b.slots[i];
			const Item &r=s.geometry;
			MUI_Layout(s.object,r.x,r.y,r.width,r.height,0);
		}
		return TRUE;
	}
public:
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
		if ((item.style&Hidden) || currentPanel==CONTAINER_OPENREMOVETABS || item.kind==Tabs ||
		    id==STATICTEXT_ABOUT_TIME || id==BUTTON_ABOUT_ESTIMATESONGLENGTH || item.kind==Peak)
			return;
		if (count>=sizeof(slots)/sizeof(slots[0])) { failed=true; return; }
		Object *obj=NULL;
		TextFont *face=(item.style&Tiny) || (item.text && strlen(item.text)*8+2>unsigned(item.width)) ? &tiny:font;
		switch (item.kind) {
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
				MUIA_CycleChain,TRUE,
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
		case Scopes:
			// A native framed area per visible channel. Only the signal inside
			// each frame is drawn directly.
			if (count+GridTracks>sizeof(slots)/sizeof(slots[0])) { failed=true; return; }
			for (int c=0;c<GridTracks;++c) {
				obj=(Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_UserData,ScopeButton+c,
					MUIA_Frame,MUIV_Frame_Text,InnerSpacing(0,0),
					MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,
					MUIA_Background,MUII_SHADOW,TAG_DONE);
				if (!obj) { failed=true; return; }
				slots[count++]={{Scopes,ScopeButton+c,trackEdge(c),item.y,GridStride*8,item.height,"",0},obj};
			}
			return;
		case Pattern: {
			if (failed || count+2>sizeof(slots)/sizeof(slots[0])) { failed=true; return; }
			Object *scroll=MUI_NewObject(MUIC_Prop,MUIA_Prop_Horiz,TRUE,
				MUIA_Prop_Entries,GridTracks,MUIA_Prop_Visible,GridTracks,TAG_DONE);
			if (!scroll) { failed=true; return; }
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
		slots[count++]={item,obj};
		if (item.kind==Pattern) {
			auto &area=slots[count-1].geometry;
			area.height-=ScrollHeight;
		}
	}

	void endPanel() override { currentPanel=0; }
	bool failed;
	Object *root(bool classicLayout)
	{
		failed=false;
		count=currentPanel=0;
		hook={};
#ifdef __amigaos4__
		hook.h_Entry=(HOOKFUNC)layout;
#else
		hook.h_Entry=(HOOKFUNC)HookEntry;
		hook.h_SubEntry=(HOOKFUNC)layout;
#endif
		hook.h_Data=this;
		buildTrackerLayout(*this,640,480,classicLayout,ScopeHeight);
		if (failed) {
			for (unsigned i=0;i<count;++i) MUI_DisposeObject(slots[i].object);
			return NULL;
		}
		TagItem tags[136]={{MUIA_Group_LayoutHook,(ULONG)&hook},{MUIA_InnerTop,0},
			{MUIA_InnerLeft,0},{MUIA_InnerBottom,0},{MUIA_InnerRight,0}};
		for (unsigned i=0;i<count;++i) tags[5+i]={MUIA_Group_Child,(ULONG)slots[i].object};
		return MUI_NewObjectA(MUIC_Group,tags);
	}
	void connect()
	{
		for (unsigned i=0;i<count;++i) {
			auto &s=slots[i];
			int id=s.geometry.id;
			if (s.geometry.kind==Label) continue;
			ULONG attr=MUIA_Pressed;
			if (s.geometry.kind==List) attr=id==LISTBOX_SONGTITLE ? MUIA_String_Acknowledge : MUIA_List_Active;
			if (id==TrackScroll) attr=MUIA_Prop_First;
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
	static UWORD pens[]={1,0,1,2,3,4,1,0,2,1,2,1,(UWORD)~0};
	UWORD palette[]={0x99a,0x000,0xeee,0x445,0xadf,0xfc8,0x9ec,0x000,
	                 0x99a,0xeee,0xeee,0x445,0x000,0x000,0x000,0xadf};
	if (!editorScreen(pens,palette,480)) return false;
	if (!show(normal.root(classicLayout),MILKYTRACKER_VERSION_STRING,classicScreen)) return false;
	normal.connect();
	return true;
}

static void number(int id,int n)
{
	char buf[16];
	snprintf(buf,sizeof(buf),"%d",n);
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
	auto section=trackerSectionFor(id);
	if (section!=TrackerSection::None) {
		input=int(section);
		return OpenSection;
	}
	if (id>=ScopeButton && id<ScopeButton+GridTracks) {
		input=id-ScopeButton;
		return MuteVisible;
	}
	switch (id) {
	case MAINMENU_PLAY_SONG: return Play;
	case MAINMENU_PLAY_PATTERN: return PlayBlock;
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
	case BUTTON_ORDERLIST_INSERT: return InsertOrder;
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
	case BUTTON_PATTERN_PLUS: return NextBlock;
	case BUTTON_PATTERN_MINUS: return PrevBlock;
	case BUTTON_PATTERN_SIZE_PLUS: return MoreRows;
	case BUTTON_PATTERN_SIZE_MINUS: return FewerRows;
	case BUTTON_PATTERN_EXPAND: return Expand;
	case BUTTON_PATTERN_SHRINK: return Shrink;
	case BUTTON_MENU_ITEM_ADDCHANNELS: return MoreChannels;
	case BUTTON_MENU_ITEM_SUBCHANNELS: return FewerChannels;
	case BUTTON_INSTRUMENTS_PLUS: return NextInstrument;
	case BUTTON_INSTRUMENTS_MINUS: return PrevInstrument;

	case LISTBOX_SONGTITLE: return SetTitle;
	case LISTBOX_INSTRUMENTS: input=1+value(normal.find(id),MUIA_List_Active); return SetInstrument;
	case LISTBOX_ORDERLIST: input=value(normal.find(id),MUIA_List_Active); return SetOrder;
	case LISTBOX_SAMPLES: input=value(normal.find(id),MUIA_List_Active); return SetSample;
	case PATTERN_EDITOR: {
		struct Window *w=nativeWindow();
		Object *grid=normal.find(PATTERN_EDITOR);
		int x=w->MouseX-WORD(value(grid,MUIA_LeftEdge));
		int y=w->MouseY-WORD(value(grid,MUIA_TopEdge))-(GridStart-GridTop);
		if (x<GridLeft*8 || y<0 || y>=GridRows*8) return None;
		input=(x-GridLeft*8)/(GridStride*8);
		if (input>=GridTracks) return None;
		input+=(y/8)*GridTracks;
		return GridSelect;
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
	    v.muted[c]!=lastNormal.muted[c]) {
		SetAPen(&rp,pen(7));
		RectFill(&rp,left,top,right,bottom);
		if (!visible) return;
		SetBPen(&rp,pen(7));
		SetAPen(&rp,pen(v.muted[c]?5:4));
		char label[12];
		snprintf(label,sizeof(label),v.muted[c]?"%02d MUTE":"%02d",v.firstTrack+c+1);
		Move(&rp,left+2,top+font->tf_Baseline+1);
		Text(&rp,label,strlen(label));
	}
	if (!visible) return;
	// Pens 7 and 15 differ in one bit. Only redraw that bitplane for the trace.
	if (!windowed) SetWriteMask(&rp,8);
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
	if (!windowed) SetWriteMask(&rp,0xff);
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
	if (all || v.bpm!=last.bpm) number(STATICTEXT_SPEED_BPM,v.bpm);
	if (all || v.ticks!=last.ticks) number(STATICTEXT_SPEED_SPEED,v.ticks);
	if (all || v.orderCount!=last.orderCount) number(STATICTEXT_ORDERLIST_SONGLENGTH,v.orderCount);
	if (all || v.block!=last.block) number(STATICTEXT_PATTERN_INDEX,v.block);
	if (all || v.rowCount!=last.rowCount) number(STATICTEXT_PATTERN_LENGTH,v.rowCount);
	if (all || v.repeat!=last.repeat) number(STATICTEXT_ORDERLIST_REPEAT,v.repeat);
	if (all || v.octave!=last.octave) number(STATICTEXT_SPEED_OCTAVE,v.octave);
	if (all || v.step!=last.step) number(STATICTEXT_SPEED_PATTERNADD,v.step);
	if (strcmp(v.title,last.title))
		SetAttrs(normal.find(LISTBOX_SONGTITLE),MUIA_String_Contents,(ULONG)v.title,TAG_DONE);
	if (v.orderCount!=last.orderCount || memcmp(v.orders,last.orders,sizeof(v.orders))) {
		char list[256][6];
		for (int i=0;i<v.orderCount;++i) snprintf(list[i],6,"%02X %02X",i,v.orders[i]);
		showList(LISTBOX_ORDERLIST,list[0],v.orderCount,6,v.order);
	} else if (v.order!=last.order)
		DoMethod(normal.find(LISTBOX_ORDERLIST),MUIM_NoNotifySet,MUIA_List_Active,v.order);
	if (all || last.entry!=v.entry)
		SetAttrs(normal.find(MAINMENU_EDIT),MUIA_Selected,v.entry,TAG_DONE);
	if (all || last.firstTrack!=v.firstTrack || last.tracks!=v.tracks ||
	    memcmp(last.muted,v.muted,sizeof(v.muted)) || last.entry!=v.entry) {
		SetAttrs(normal.find(TrackScroll),MUIA_NoNotify,TRUE,
			MUIA_Prop_Entries,v.tracks<GridTracks?GridTracks:v.tracks,
			MUIA_Prop_Visible,GridTracks,MUIA_Prop_First,v.firstTrack,TAG_DONE);
	}
	for (int c=0;c<GridTracks;++c)
		if (all || v.firstTrack!=last.firstTrack || v.tracks!=last.tracks ||
		    v.muted[c]!=last.muted[c] || v.levels[c]!=last.levels[c] ||
		    memcmp(v.trace[c],last.trace[c],sizeof(v.trace[c])))
			MUI_Redraw(normal.find(ScopeButton+c),all?MADF_DRAWOBJECT:MADF_DRAWUPDATE);
	if (all || v.entry!=last.entry || v.firstTrack!=last.firstTrack || v.tracks!=last.tracks ||
	    v.cursor!=last.cursor || v.row!=last.row || memcmp(v.lines,last.lines,sizeof(v.lines)))
		MUI_Redraw(normal.find(PATTERN_EDITOR),all?MADF_DRAWOBJECT:MADF_DRAWUPDATE);
	last=v;
}

static void paintPattern(RastPort &rp,const View &v,const View &last,bool all)
{
	Object *grid=normal.find(PATTERN_EDITOR);
	const int left=WORD(value(grid,MUIA_LeftEdge)), top=WORD(value(grid,MUIA_TopEdge));
	const int base=top+GridStart-GridTop;
	if (all || last.entry!=v.entry) {
		SetAPen(&rp,pen(1));
		RectFill(&rp,left,top,left+639,base-1);
		SetBPen(&rp,pen(1));
		SetAPen(&rp,pen(4));
		const char *hint=v.entry?"EDIT  /  SPACE TO STOP EDITING":"NOTE  /  USE SPACE TO RECORD";
		Move(&rp,left+32,base-4);
		Text(&rp,hint,strlen(hint));
	}
	const bool rebuild=all || v.tracks!=last.tracks || v.firstTrack!=last.firstTrack;
	const int center=GridRows/2;
	const int middle=GridStart+center*8;
	// The desktop owns its bitplanes. Render through the clipped window
	// RastPort using allocated pens and coordinates relative to the Area.
	if (windowed) {
		// Leave the first character cell of each track untouched on
		// updates. Its divider is static even on a two-plane Workbench.
		if (rebuild) {
			SetAPen(&rp,pen(1));
			RectFill(&rp,left,base,left+639,base+GridRows*8-1);
			SetAPen(&rp,pen(0));
			for (int c=0;c<GridTracks && v.firstTrack+c<=v.tracks;++c) {
				int x=left+trackEdge(c);
				RectFill(&rp,x,base,x,base+GridRows*8-1);
			}
		}
		const int bottom=nativeWindow()->Height;
		for (int r=0;r<GridRows;++r) {
			int y=base+r*8;
			if (y+8<=0 || y>=bottom) continue;
			bool selection=r==center && (v.cursor!=last.cursor || v.entry!=last.entry);
			if (!rebuild && !selection && !memcmp(v.lines[r],last.lines[r],80)) continue;
			SetAPen(&rp,pen(r==center?1:2));
			SetBPen(&rp,pen(r==center?2:1));
			Move(&rp,left,y+font->tf_Baseline);
			Text(&rp,v.lines[r],GridLeft);
			for (int c=0;c<GridTracks && v.firstTrack+c<v.tracks;++c) {
				int x=GridLeft+1+c*GridStride;
				if (!rebuild && !selection &&
				    !memcmp(v.lines[r]+x,last.lines[r]+x,GridStride-1)) continue;
				Move(&rp,left+x*8,y+font->tf_Baseline);
				Text(&rp,v.lines[r]+x,GridStride-1);
				if (r==center && v.cursor==v.firstTrack+c) {
					SetBPen(&rp,pen(v.entry?5:6));
					Move(&rp,left+x*8,y+font->tf_Baseline);
					Text(&rp,v.lines[r]+x,3);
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
		RectFill(&rp,0,GridStart,639,GridStart+GridRows*8-1);
	}
	if (rebuild || last.cursor!=v.cursor || last.entry!=v.entry) {
		SetWriteMask(&rp,7);
		SetAPen(&rp,pen(4));
		RectFill(&rp,0,middle,639,middle+7);
		if (v.cursor>=v.firstTrack && v.cursor<v.firstTrack+GridTracks) {
			int x=trackEdge(v.cursor-v.firstTrack)+8;
			SetAPen(&rp,pen(v.entry?5:6));
			RectFill(&rp,x,middle,x+23,middle+7);
		}
		SetAPen(&rp,pen(0));
		for (int c=0;c<GridTracks && v.firstTrack+c<=v.tracks;++c) {
			int x=trackEdge(c);
			RectFill(&rp,x,rebuild?GridStart:middle,x,rebuild?GridStart+GridRows*8-1:middle+7);
		}
	}
	SetWriteMask(&rp,8);
	SetAPen(&rp,pen(9));
	SetBPen(&rp,pen(1));
	// Scroll just the glyph plane. A jump, edit or repaint may have
	// invalidated the overlap, so verify it before reusing screen pixels.
	int delta=v.row-last.row;
	int first=0, end=GridRows;
	if (!rebuild && delta && delta>-GridRows && delta<GridRows) {
		int from=std::max(delta,0),to=std::max(-delta,0);
		int rows=GridRows-from-to;
		if (!memcmp(v.lines+to,last.lines+from,rows*sizeof(v.lines[0]))) {
			ClipBlit(&rp,0,GridStart+from*8,&rp,0,GridStart+to*8,640,rows*8,0xc0);
			if (delta>0) first=rows;
			else end=to;
		}
	}
	for (int r=first;r<end;++r) {
		if (!rebuild && !memcmp(v.lines[r],last.lines[r],80)) continue;
		Move(&rp,0,GridStart+8*r+font->tf_Baseline);
		Text(&rp,v.lines[r],80);
	}
}
}
