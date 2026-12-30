// Native section views use the same document, sample editor and manual as
// the desktop sections. The MUI application keeps servicing audio and input.
namespace {
class StandardLibrary final : public NativeLibrary
{
	Object *status;
	void showStatus() override
	{
		char line[100];
		summary(line,smallLayout ? 34 : 65);
		SetAttrs(status,MUIA_Text_Contents,(ULONG)line,TAG_DONE);
		for (int i=0;i<3;++i) SetAttrs(modes[i],MUIA_Selected,armed==ForgetName+i,TAG_DONE);
	}
	MEDPaths::Directory *addFolder() override
	{
		const auto *folder=requestPath(requestWindow(),"Add sample directory",false,true);
		if (!*folder) return nullptr;
		BPTR lock=Lock((STRPTR)folder,ACCESS_READ);
		char resolved[512];
		std::vector<std::string> files;
		bool ok=lock && NameFromLock(lock,resolved,sizeof(resolved)) &&
			readDrawer(lock,[&](const char *name,long long,bool drawer) {
				const char *ext=strrchr(name,'.');
				if (!drawer && (!ext || strcasecmp(ext,".info"))) files.emplace_back(name);
			});
		if (lock) UnLock(lock);
		auto *dir=ok ? paths.addDirectory(resolved) : nullptr;
		if (!dir) { message("Could not read the directory."); return nullptr; }
		std::sort(files.begin(),files.end(),[](const std::string &a,const std::string &b) {
			return strcasecmp(a.c_str(),b.c_str())<0;
		});
		MEDPaths::Directory::Scan scan(*dir);
		for (const auto &name:files) scan.add(name);
		return dir;
	}
public:
	Object *modes[3];
	Object *statusField()
	{
		return status=MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_Text_SetMin,FALSE,TAG_DONE);
	}
	Object *listView(const TrackerUI::Item &item,ULONG command)
	{
		auto *list=MUI_NewObject(MUIC_List,InputListFrame,MUIA_Font,(ULONG)font,
			MUIA_List_ConstructHook,MUIV_List_ConstructHook_String,
			MUIA_List_DestructHook,MUIV_List_DestructHook_String,TAG_DONE);
		if (!list) return nullptr;
		(item.id==SelectName ? names : dirs)=list;
		DoMethod(list,MUIM_Notify,MUIA_List_Active,MUIV_EveryTime,application,2,MUIM_Application_ReturnID,command);
		return MUI_NewObject(MUIC_Listview,MUIA_Listview_List,(ULONG)list,
			MUIA_FixWidth,smallLayout ? 135 : 245,MUIA_FixHeight,smallLayout ? 90 : 175,TAG_DONE);
	}
};

class StandardMisc final : private TrackerUIUpdates
{
	ModuleEditor &doc;
	ClassicOptions &options;
	MEDMiscDialog view{MEDMiscDialog::NativeScreen};
	Object *swatches[8],*levels[3],*digits[3],*status,*info,*switches[DepthTwo-AddPaths+1];
	Object *choices[ConfirmMisc-ArmAll+1];
	char backgrounds[8][16];
	const char *background(int i)
	{
		snprintf(backgrounds[i],sizeof(backgrounds[i]),"2:p%lu",pen(MEDPalette::standardPen(i)));
		return backgrounds[i];
	}
	void setSwatch(int id,unsigned short) override
	{
		// Private screens keep the same pen indices. Public screens may
		// allocate different pens as the document colours change.
		const int i=id-Color0;
		if (windowed) SetAttrs(swatches[i],MUIA_Background,(ULONG)background(i),TAG_DONE);
	}
	void select(int id,bool on) override
	{
		Object *obj=id==FileInfo ? info : id>=ArmAll && id<=ArmQuit ? choices[id-ArmAll] : switches[id-AddPaths];
		SetAttrs(obj,MUIA_NoNotify,TRUE,MUIA_Selected,on,TAG_DONE);
	}
	void setEnabled(int id,bool on) override
	{
		if (id==ConfirmMisc) SetAttrs(choices[id-ArmAll],MUIA_Disabled,!on,TAG_DONE);
	}
	void setLabel(int id,const char *label) override
	{
		SetAttrs(id==PaletteStatus ? status : digits[id-Component0],MUIA_Text_Contents,(ULONG)label,TAG_DONE);
	}
	void setValue(int id,int level,int) override
	{
		SetAttrs(levels[id-RedLevel],MUIA_NoNotify,TRUE,MUIA_Numeric_Value,level,TAG_DONE);
	}
public:
	StandardMisc(ModuleEditor &module,ClassicOptions &settings):doc(module),options(settings)
	{
		const auto &med=doc.getModule()->header.med;
		view.begin(med.hasPalette ? med.colors : MEDPalette::standardDefaults,med.hasPalette);
	}
	Object *gadget(const TrackerUI::Item &item,ULONG key)
	{
		const int id=item.id;
		Object *obj;
		if (item.kind==TrackerUI::Label) {
			if (id==PaletteStatus)
				return status=MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_FixWidth,224,TAG_DONE);
			obj=MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_Text_Contents,(ULONG)item.text,
			                  MUIA_FixWidth,id==None ? 44 : 12,TAG_DONE);
			if (id!=None) digits[id-Component0]=obj;
			return obj;
		}
		if (item.kind==TrackerUI::Slider) {
			obj=levels[id-RedLevel]=MUI_NewObject(MUIC_Slider,MUIA_Slider_Horiz,TRUE,MUIA_Font,(ULONG)font,
				MUIA_Numeric_Min,item.range->min,MUIA_Numeric_Max,item.range->max,MUIA_Numeric_Format,(ULONG)" ",TAG_DONE);
			if (obj) DoMethod(obj,MUIM_Notify,MUIA_Numeric_Value,MUIV_EveryTime,application,2,MUIM_Application_ReturnID,key);
			return obj;
		}
		if (id>=Color0 && id<=Color7) {
			const int i=id-Color0;
			obj=swatches[i]=MUI_NewObject(MUIC_Rectangle,ButtonFrame,MUIA_FixHeight,14,
				MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_CycleChain,TRUE,MUIA_ShowSelState,FALSE,
				MUIA_Background,(ULONG)background(i),TAG_DONE);
		} else {
			obj=button(item.text);
			if (id==FileInfo) info=obj;
			if (id>=AddPaths && id<=DepthTwo) switches[id-AddPaths]=obj;
			if (id>=ArmAll && id<=ConfirmMisc) choices[id-ArmAll]=obj;
		}
		if (obj) DoMethod(obj,MUIM_Notify,MUIA_Pressed,FALSE,application,2,MUIM_Application_ReturnID,key);
		return obj;
	}
	void build(TrackerUI &ui) { view.build(ui); update(); }
	void update() { view.update(*this,options); }
	Action handle(Action action)
	{
		const int level=action>=RedLevel && action<=BlueLevel ? value(levels[action-RedLevel],MUIA_Numeric_Value) : 0;
		const auto command=view.handle(action,level,options);
		if (command==PaletteChanged) {
			if (view.store(doc)) loadColors(view.attached ? view.colors : nullptr);
		} else if (command!=None) return command;
		update();
		return None;
	}
};

class StandardEdit final : private TrackerUIUpdates
{
	enum { EditViewCount=16+(PickBuffer-EditOctave1+1)+4 };
	Object *controls[EditViewCount]={};
	static int index(int id)
	{
		if (id>=Mute0 && id<=Mute15) return id-Mute0;
		if (id>=EditOctave1 && id<=PickBuffer) return 16+id-EditOctave1;
		switch (id) {
		case TrackBank: return EditViewCount-4;
		case ToggleEntry: return EditViewCount-3;
		case AutoSpace: return EditViewCount-2;
		case ProgramContents: return EditViewCount-1;
		default: return -1;
		}
	}
	void select(int id,bool on) override { SetAttrs(controls[index(id)],MUIA_NoNotify,TRUE,MUIA_Selected,on,TAG_DONE); }
	void setEnabled(int id,bool on) override { SetAttrs(controls[index(id)],MUIA_Disabled,!on,TAG_DONE); }
	void setLabel(int id,const char *text) override
	{
		SetAttrs(controls[index(id)],MUIA_Text_Contents,(ULONG)text,TAG_DONE);
	}
	void setValue(int id,int n,int) override
	{
		SetAttrs(controls[index(id)],MUIA_NoNotify,TRUE,MUIA_String_Integer,n,TAG_DONE);
	}
public:
	EditView view;
	explicit StandardEdit(const EditView &initial):view(initial) {}
	Object *gadget(const TrackerUI::Item &item,ULONG key)
	{
		using U=TrackerUI;
		Object *obj;
		if (item.kind==U::Label)
			obj=MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_Text_Contents,(ULONG)item.text,TAG_DONE);
		else if (item.kind==U::Entry)
			obj=MUI_NewObject(MUIC_String,StringFrame,MUIA_Font,(ULONG)font,MUIA_String_MaxLen,3,
				MUIA_String_Accept,(ULONG)"0123456789",MUIA_CycleChain,TRUE,TAG_DONE);
		else obj=button(item.text);
		const int i=index(item.id);
		if (i>=0) controls[i]=obj;
		if (obj && item.kind!=U::Label)
			DoMethod(obj,MUIM_Notify,item.kind==U::Entry ? MUIA_String_Acknowledge : MUIA_Pressed,
			         item.kind==U::Entry ? MUIV_EveryTime : FALSE,application,2,MUIM_Application_ReturnID,key);
		return obj;
	}
	void update() { view.update(*this,nullptr,true); }
	int spacing() const { return value(controls[index(SetSpacing)],MUIA_String_Integer); }
};

class StandardTables final : private TrackerUIUpdates
{
	struct Binding { int id; Object *object; };
	Binding bindings[MEDTableDialog::RowCount*MEDTableDialog::MaxItems*2];
	BitMap *bitmap=nullptr;
	PLANEPTR mask=nullptr;
	bool drawing=false;
	int point=-1;
	ULONG graphAction=0;
	int position(int x,int y) const
	{
		x-=WORD(value(graph,MUIA_LeftEdge));
		y-=WORD(value(graph,MUIA_TopEdge));
		return SynthView::wavePoint(x,y);
	}
	int count=0;
	Object *control(int id) const
	{
		for (int i=0;i<count;++i) if (bindings[i].id==id) return bindings[i].object;
		return nullptr;
	}
	void setLabel(int id,const char *label) override
	{
		SetAttrs(control(id),MUIA_NoNotify,TRUE,MEDTableDialog::entry(id) ?
		         MUIA_String_Contents : MUIA_Text_Contents,(ULONG)label,TAG_DONE);
	}
	void select(int id,bool on) override
	{
		SetAttrs(control(id),MUIA_NoNotify,TRUE,MUIA_Selected,on,TAG_DONE);
	}
	void setEnabled(int id,bool on) override { SetAttrs(control(id),MUIA_Disabled,!on,TAG_DONE); }
	void setValue(int id,int page,int) override
	{
		if (id!=SynthWavePage) return;
		if (value(pages,MUIA_Group_ActivePage)!=ULONG(page))
			SetAttrs(pages,MUIA_Group_ActivePage,page,TAG_DONE);
		else if (page==MEDTablePanel::Wave) MUI_Redraw(graph,MADF_DRAWOBJECT);
	}
public:
	MEDTablePanel model;
	Object *pages=nullptr,*graph=nullptr;
	~StandardTables()
	{
		if (bitmap || mask) WaitBlit();
		if (bitmap) FreeBitMap(bitmap);
		if (mask) FreeRaster(mask,256,64);
	}
	void paint(RastPort &rp)
	{
		NativeSynthGraph::paint(graph,rp,bitmap,mask,model.view,model.view.right,1,3,0,
		                        pen(1)^pen(2),pen(1)^pen(3));
	}
	bool press(const IntuiMessage &event)
	{
		if (model.page!=MEDTablePanel::Wave) return false;
		if (event.Code==SELECTUP) { drawing=false; return false; }
		if (event.Code!=SELECTDOWN) return false;
		point=position(event.MouseX,event.MouseY);
		if (point<0) return false;
		drawing=true;
		DoMethod(application,MUIM_Application_ReturnID,graphAction);
		return true;
	}
	void motion(Object *dialog)
	{
		if (!drawing) return;
		auto *w=(struct Window *)value(dialog,MUIA_Window_Window);
		if (!w || !(w->Flags&WFLG_WINDOWACTIVE) || model.page!=MEDTablePanel::Wave) {
			drawing=false;
			return;
		}
		const int next=position(w->MouseX,w->MouseY);
		if (next<0 || next==point) return;
		point=next;
		if (model.drawPoint(*this,point)) MUI_Redraw(graph,MADF_DRAWOBJECT);
	}
	explicit StandardTables(ModuleEditor &doc):model(doc) {}
	Object *gadget(const TrackerUI::Item &item,ULONG key)
	{
		if (item.kind==TrackerUI::Waveform) {
			graphAction=key;
			return graph=(Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_FixWidth,item.width,
			                                 MUIA_FixHeight,item.height,MUIA_FillArea,FALSE,TAG_DONE);
		}
		if (item.kind==TrackerUI::Entry) {
			const bool sign=item.id==WaveStretch || item.id==WaveVolume;
			auto *obj=MUI_NewObject(MUIC_String,StringFrame,MUIA_Font,(ULONG)font,MUIA_FixWidth,item.width,
				MUIA_String_MaxLen,5,MUIA_String_Contents,(ULONG)item.text,
				MUIA_String_Accept,(ULONG)(sign ? "-0123456789" : "0123456789"),MUIA_CycleChain,TRUE,TAG_DONE);
			bindings[count++]={item.id,obj};
			if (obj) DoMethod(obj,MUIM_Notify,MUIA_String_Acknowledge,MUIV_EveryTime,application,2,MUIM_Application_ReturnID,key);
			return obj;
		}
		const bool button=item.kind==TrackerUI::Button;
		Object *obj=MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_Text_Contents,(ULONG)item.text,
			MUIA_Text_PreParse,(ULONG)"\033c",MUIA_Text_SetMin,FALSE,MUIA_FixWidth,item.width,
			button?MUIA_Frame:TAG_IGNORE,MUIV_Frame_Button,InnerSpacing(0,0),
			button?MUIA_Background:TAG_IGNORE,MUII_ButtonBack,
			button?MUIA_InputMode:TAG_IGNORE,MUIV_InputMode_RelVerify,TAG_DONE);
		if (item.id!=None) bindings[count++]={item.id,obj};
		if (obj && button) DoMethod(obj,MUIM_Notify,MUIA_Pressed,FALSE,application,2,MUIM_Application_ReturnID,key);
		return obj;
	}
	void update() { model.update(*this); }
	void handle(Action a,Object *dialog)
	{
		if (a==SynthWavePage && model.page!=MEDTablePanel::Wave) {
			auto *screenMap=classicScreen->RastPort.BitMap;
			if (!bitmap) bitmap=AllocBitMap(256,64,GetBitMapAttr(screenMap,BMA_DEPTH),BMF_CLEAR,screenMap);
			if (!mask) mask=AllocRaster(256,64);
			if (!bitmap || !mask) { setLabel(SynthTableStatus,"No wave memory"); return; }
		}
		if (a==SynthWaveGraph) {
			if (model.drawPoint(*this,point)) MUI_Redraw(graph,MADF_DRAWOBJECT);
			return;
		}
		const Action field=MEDTableDialog::field(a);
		if (field!=None || a==SynthWavePage)
			SetAttrs(dialog,MUIA_Window_ActiveObject,MUIV_Window_ActiveObject_None,TAG_DONE);
		const char *text=field==None ? nullptr : (const char *)value(control(field),MUIA_String_Contents);
		if (const char *question=model.handle(*this,a,text))
			if (confirm(question)) model.handle(*this,a,text,true);
	}
};

class StandardSampleTools final : private TrackerUIUpdates
{
	Object *controls[PCMFromLoop-PCMGraph+1]={};
	Object *status=nullptr,*resizeButton=nullptr,*waveButton=nullptr;
	BitMap *bitmap=nullptr;
	ULONG graphAction=0;
	NativeRecorder recorder;
	Object *&control(int id)
	{
		if (id==PCMStatus) return status;
		if (id==PCMResize) return resizeButton;
		if (id==PCMWavePage) return waveButton;
		return controls[id-PCMGraph];
	}
	void setLabel(int id,const char *label) override
	{
		const ULONG attr=MEDSampleDialog::entry(id) ? MUIA_String_Contents : MUIA_Text_Contents;
		SetAttrs(control(id),MUIA_NoNotify,TRUE,attr,(ULONG)label,TAG_DONE);
	}
	void select(int id,bool on) override
	{
		SetAttrs(control(id),MUIA_NoNotify,TRUE,MUIA_Selected,on,TAG_DONE);
		if (id==PCMWavePage) {
			if (value(pages,MUIA_Group_ActivePage)!=ULONG(on)) SetAttrs(pages,MUIA_Group_ActivePage,on,TAG_DONE);
			else if (on) MUI_Redraw(graph,MADF_DRAWOBJECT);
		}
	}
	void setEnabled(int id,bool on) override { SetAttrs(control(id),MUIA_Disabled,!on,TAG_DONE); }
	void setValue(int,int,int) override {}
public:
	MEDSampleToolEditor model;
	Object *graph=nullptr,*pages=nullptr;
	~StandardSampleTools() { if (bitmap) { WaitBlit(); FreeBitMap(bitmap); } }
	bool press(const IntuiMessage &event)
	{
		return model.showingWave() && NativeSampleGraph::press(graph,model.stroke,event,model.graph(),graphAction);
	}
	Action poll(Object *dialog)
	{
		if (!model.live() && !model.stroke.active) return None;
		auto *w=(struct Window *)value(dialog,MUIA_Window_Window);
		if (!model.live()) {
			NativeSampleGraph::motion(graph,model.stroke,w);
			return None;
		}
		if (!w || !(w->Flags&WFLG_WINDOWACTIVE)) return PCMCancel;
		// MUI 3.8 can reset RMBTRAP when the pointer changes gadgets.
		recorder.trap(w,true);
		bool updated;
		const Action action=model.poll(updated);
		if (updated && action==None) MUI_Redraw(graph,MADF_DRAWUPDATE);
		return action;
	}
	void paint(RastPort &rp,bool all)
	{
		NativeSampleGraph::paint(graph,bitmap,rp,model.graph(),model.stroke,all,0,1,3,2);
	}
	StandardSampleTools(ModuleEditor &doc,PlayerController &player,int octave):model(doc,player,octave) {}
	void pick(Object *parent,Action key,int offset=0)
	{
		model.pick(*this,key,offset);
		if (!model.picking()) SetAttrs(parent,MUIA_Window_DisableKeys,0,TAG_DONE);
	}
	Object *gadget(const TrackerUI::Item &item,ULONG key)
	{
		using U=TrackerUI;
		Object *obj;
		if (item.kind==U::Waveform) {
			graphAction=key;
			return graph=control(item.id)=(Object *)NewObject(areaClass->mcc_Class,NULL,
				MUIA_FixWidth,item.width,MUIA_FixHeight,item.height,MUIA_FillArea,FALSE,TAG_DONE);
		}
		if (item.kind==U::Label)
			obj=MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_Text_Contents,(ULONG)item.text,
			                  MUIA_FixWidth,item.id==PCMStatus ? 268 : item.width,TAG_DONE);
		else if (item.kind==U::Entry)
			obj=MUI_NewObject(MUIC_String,StringFrame,MUIA_Font,(ULONG)font,MUIA_FixWidth,item.width,
			                  MUIA_String_MaxLen,MEDSampleDialog::digits(item.id)+1,
			                  MUIA_String_Accept,(ULONG)"0123456789",MUIA_CycleChain,TRUE,TAG_DONE);
		else obj=button(item.text);
		if (item.id!=None) control(item.id)=obj;
		if (obj && item.kind!=U::Label) {
			const bool field=item.kind==U::Entry;
			DoMethod(obj,MUIM_Notify,field ? MUIA_String_Acknowledge : MUIA_Pressed,
			         field ? MUIV_EveryTime : FALSE,application,2,MUIM_Application_ReturnID,key);
		}
		return obj;
	}
	void update() { model.update(*this); }
	void handle(Action key,Object *parent)
	{
		if ((key==PCMWavePage || key==PCMMonitor || key==PCMRecord) && !bitmap) {
			auto *screenMap=classicScreen->RastPort.BitMap;
			bitmap=AllocBitMap(MEDSampleDialog::GraphWidth,MEDSampleView::Height,
			                   GetBitMapAttr(screenMap,BMA_DEPTH),BMF_CLEAR,screenMap);
			if (!bitmap) { setLabel(PCMStatus,"No memory for waveform"); return; }
		}
		MEDSampleToolEditor::Fields fields;
		for (int i=PCMLength;i<=PCMPhase;++i) fields[i]=(const char *)value(control(i),MUIA_String_Contents);
		const bool wasLive=model.live(),wasPicking=model.picking();
		model.handle(*this,key,fields);
		if (wasLive!=model.live() || wasPicking!=model.picking()) {
			const bool capture=model.live() || model.picking();
			if (capture) SetAttrs(parent,MUIA_Window_ActiveObject,MUIV_Window_ActiveObject_None,TAG_DONE);
			SetAttrs(parent,MUIA_Window_DisableKeys,capture ? MUIKEYF_WINDOW_CLOSE : 0,TAG_DONE);
		}
		if (wasLive!=model.live())
			recorder.trap((struct Window *)value(parent,MUIA_Window_Window),model.live());
		char question[48];
		if (model.resizeQuestion(question)) {
			char title[]="Sample size",choices[]="_Retain|_Clear|Cancel";
			const LONG answer=MUI_RequestA(application,parent,0,title,choices,question,NULL);
			model.resolveResize(*this,answer==1 ? MEDRecorder::Retain : answer==2 ? MEDRecorder::Clear : MEDRecorder::Escape);
		}
	}
};

class StandardFiles final : private TrackerUIUpdates
{
	MEDFileDialog &files;
	ClassicOptions &options;
	Object *info,*formats[FormatMOD-SampleWAV+1];
	void setLabel(int,const char *) override {}
	void setValue(int,int,int) override {}
	void select(int id,bool on) override
	{
		SetAttrs(id==FileInfo ? info : formats[id-SampleWAV],MUIA_NoNotify,TRUE,MUIA_Selected,on,TAG_DONE);
	}
public:
	StandardFiles(MEDFileDialog &files,ClassicOptions &options):files(files),options(options) {}
	void bind(int id,Object *obj)
	{
		if (id==FileInfo) info=obj;
		else if (id>=SampleWAV && id<=FormatMOD) formats[id-SampleWAV]=obj;
	}
	void update() { files.refresh(*this,options); }
	Action handle(Action key)
	{
		const auto command=files.handle(key,options);
		if (command==None) update();
		return command;
	}
};

class StandardPlay final : private TrackerUIUpdates
{
	MEDPlayEditor model;
	struct Gadget { int id; Object *obj; };
	Gadget controls[MEDPlayDialog::RowCount*MEDPlayDialog::MaxItems];
	int count=0;
	Object *control(int id) const
	{
		for (int i=0;i<count;++i) if (controls[i].id==id) return controls[i].obj;
		return nullptr;
	}
	void setLabel(int id,const char *label) override
	{
		SetAttrs(control(id),MUIA_Text_Contents,(ULONG)label,TAG_DONE);
	}
	void select(int id,bool on) override
	{
		SetAttrs(control(id),MUIA_NoNotify,TRUE,MUIA_Selected,on,TAG_DONE);
	}
	void setEnabled(int id,bool on) override { SetAttrs(control(id),MUIA_Disabled,!on,TAG_DONE); }
	void setValue(int id,int n,int maximum) override
	{
		SetAttrs(control(id),MUIA_NoNotify,TRUE,MUIA_Numeric_Max,maximum,MUIA_Numeric_Value,n,TAG_DONE);
	}
public:
	StandardPlay(ModuleEditor &doc,PlayerController &player):model(doc,player) {}
	Object *gadget(const TrackerUI::Item &item,ULONG key)
	{
		using U=TrackerUI;
		Object *obj;
		if (item.kind==U::Label)
			obj=MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_Text_Contents,(ULONG)item.text,
			                  MUIA_FixWidth,item.width,TAG_DONE);
		else if (item.kind==U::Slider)
			obj=MUI_NewObject(MUIC_Slider,MUIA_Slider_Horiz,TRUE,MUIA_Font,(ULONG)font,
			                  MUIA_Numeric_Min,item.range->min,MUIA_Numeric_Max,item.range->max,
			                  MUIA_Numeric_Format,(ULONG)" ",MUIA_HorizWeight,400,TAG_DONE);
		else obj=button(item.text);
		if (item.id!=None) controls[count++]={item.id,obj};
		if (obj && item.kind!=U::Label) {
			const ULONG attr=item.kind==U::Slider ? MUIA_Numeric_Value :
				MEDPlayDialog::arrow(item.id) ? MUIA_Timer : MUIA_Pressed;
			DoMethod(obj,MUIM_Notify,attr,attr==MUIA_Pressed ? FALSE : MUIV_EveryTime,
			         application,2,MUIM_Application_ReturnID,key);
		}
		return obj;
	}
	void update() { model.update(*this); }
	Action handle(Action key)
	{
		const int n=key==SetBPM || key==SetTicks ? value(control(key),MUIA_Numeric_Value) : 0;
		const bool shift=shiftClick;
		shiftClick=false;
		return model.handle(*this,key,n,shift);
	}
};

class StandardVolume final : private TrackerUIUpdates
{
	MEDVolumeEditor model;
	Object *commands[MasterUp10-VolumeTrack0+1]={};
	Object *bank=nullptr,*selected=nullptr;
	Object *&control(int id)
	{
		if (id==TrackBank) return bank;
		if (id==SelectedTrack) return selected;
		return commands[id-VolumeTrack0];
	}
	void setLabel(int id,const char *label) override
	{
		SetAttrs(control(id),MUIA_Text_Contents,(ULONG)label,TAG_DONE);
	}
	void select(int id,bool on) override { SetAttrs(control(id),MUIA_Selected,on,TAG_DONE); }
	void setEnabled(int id,bool on) override { SetAttrs(control(id),MUIA_Disabled,!on,TAG_DONE); }
	void setValue(int id,int level,int) override
	{
		SetAttrs(control(id),MUIA_NoNotify,TRUE,MUIA_String_Integer,level,TAG_DONE);
	}
public:
	StandardVolume(MEDPageState &state,ModuleEditor &doc,PlayerController &player):model(state,doc,player) {}
	Object *gadget(const TrackerUI::Item &item,ULONG key)
	{
		using U=TrackerUI;
		Object *obj;
		if (item.kind==U::Label)
			obj=MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_Text_Contents,(ULONG)item.text,TAG_DONE);
		else if (item.kind==U::Entry)
			obj=MUI_NewObject(MUIC_String,StringFrame,MUIA_Font,(ULONG)font,MUIA_String_MaxLen,3,
				MUIA_String_Accept,(ULONG)"0123456789",MUIA_CycleChain,TRUE,TAG_DONE);
		else obj=button(item.text);
		if (item.id!=None) control(item.id)=obj;
		if (obj && item.kind!=U::Label) {
			const ULONG attr=item.kind==U::Entry ? MUIA_String_Acknowledge :
				MEDVolumeView::arrow(item.id)>=0 ? MUIA_Timer : MUIA_Pressed;
			DoMethod(obj,MUIM_Notify,attr,attr==MUIA_Pressed ? FALSE : MUIV_EveryTime,
			         application,2,MUIM_Application_ReturnID,key);
		}
		return obj;
	}
	void update() { model.update(*this); }
	void handle(Action action)
	{
		const char *text=nullptr;
		if (action==SetTrackVolume || action==SetMasterVolume)
			text=(const char *)value(control(action),MUIA_String_Contents);
		model.handle(*this,action,text);
	}
};

class StandardTranspose final : private TrackerUIUpdates
{
	MEDPageState &state;
	ModuleEditor &doc;
	MEDTransposeView previous={};
	Action released=None;
	Object *commands[CancelNotePick-AffectSong+1]={};
	Object *amount=nullptr;
	Object *&control(int id) { return id==TransposeValue ? amount : commands[id-AffectSong]; }
	void setLabel(int id,const char *label) override
	{
		SetAttrs(control(id),MUIA_NoNotify,TRUE,id==SetAnnotation ? MUIA_String_Contents : MUIA_Text_Contents,
		         (ULONG)label,TAG_DONE);
	}
	void select(int id,bool on) override { SetAttrs(control(id),MUIA_NoNotify,TRUE,MUIA_Selected,on,TAG_DONE); }
	void setValue(int id,int level,int) override
	{
		SetAttrs(control(id),MUIA_NoNotify,TRUE,MUIA_Numeric_Value,level,TAG_DONE);
	}
public:
	StandardTranspose(MEDPageState &s,ModuleEditor &d):state(s),doc(d) {}
	Object *gadget(const TrackerUI::Item &item,ULONG key)
	{
		using U=TrackerUI;
		Object *obj;
		ULONG attr=MUIA_Pressed;
		if (item.kind==U::Label)
			obj=MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_Text_Contents,(ULONG)item.text,TAG_DONE);
		else if (item.kind==U::Entry) {
			obj=MUI_NewObject(MUIC_String,StringFrame,MUIA_Font,(ULONG)font,
				MUIA_String_MaxLen,MEDTransposeView::AnnotationLength+1,MUIA_CycleChain,TRUE,TAG_DONE);
			attr=MUIA_String_Acknowledge;
		} else if (item.kind==U::Slider) {
			obj=MUI_NewObject(MUIC_Slider,MUIA_Slider_Horiz,TRUE,MUIA_Font,(ULONG)font,
				MUIA_Numeric_Min,item.range->min,MUIA_Numeric_Max,item.range->max,MUIA_Numeric_Format,(ULONG)" ",TAG_DONE);
			attr=MUIA_Numeric_Value;
		} else {
			obj=button(item.text);
			if (item.id==PlayTransposeDown || item.id==PlayTransposeUp) attr=MUIA_Timer;
		}
		if (item.id!=None) control(item.id)=obj;
		if (obj && item.kind!=U::Label)
			DoMethod(obj,MUIM_Notify,attr,attr==MUIA_Pressed ? FALSE : MUIV_EveryTime,
			         application,2,MUIM_Application_ReturnID,key);
		return obj;
	}
	void update(bool initial=false)
	{
		const auto view=state.transposeView(*doc.getModule(),false);
		view.update(*this,initial ? nullptr : &previous,released);
		released=None;
		previous=view;
	}
	bool picking() const { return state.trans.picking!=0; }
	void close() { state.trans.picking=0; }
	const char *annotation() { return (const char *)value(control(SetAnnotation),MUIA_String_Contents); }
	void prepare(Action action)
	{
		released=action;
		if (action==SetPlayTranspose) input=(LONG)value(control(action),MUIA_Numeric_Value);
	}
};

class NativeSections : private TrackerUI, private TrackerUIEntries
{
	enum { Done=0x40000, Cancel, Synth, Load, Save, Routing, PanelKey=0x50000 };
	static constexpr int maxRows=MEDSampleDialog::RowCount, maxItems=MEDScoreDialog::MaxItems;
	static_assert(MEDTableDialog::RowCount<=maxRows && MEDTableDialog::MaxItems<=maxItems &&
	              MEDScoreDialog::RowCount<=maxRows && MEDSampleDialog::MaxItems<=maxItems &&
	              MEDFileDialog::RowCount<=maxRows && MEDFileDialog::MaxItems<=maxItems &&
	              MEDPlayDialog::RowCount<=maxRows && MEDPlayDialog::MaxItems<=maxItems &&
	              MEDMiscDialog::RowCount<=maxRows && MEDMiscDialog::MaxItems<=maxItems &&
	              MEDEditDialog::RowCount<=maxRows && MEDEditDialog::MaxItems<=maxItems &&
	              MEDTransposeDialog::RowCount<=maxRows && MEDTransposeDialog::MaxItems<=maxItems &&
	              MEDVolumeDialog::RowCount<=maxRows && MEDVolumeDialog::MaxItems<=maxItems &&
	              MEDLibraryDialog::RowCount<=maxRows && MEDLibraryDialog::MaxItems<=maxItems &&
	              MEDBlockMenu::RowCount<=maxRows && MEDBlockMenu::MaxItems<=maxItems,"Native row storage is too small");
	TagItem panelRows[maxRows+2],panelItems[maxItems+3];
	int rowCount,itemCount;
	Object *lines,*scale,*rangeSwitches[18];
	void rowControl(const Item &item)
	{
		Object *obj;
		if (item.kind==Panel) {
			itemCount=0;
			panelItems[itemCount++]={MUIA_Group_Horiz,TRUE};
			panelItems[itemCount++]={MUIA_Group_Spacing,section==TrackerSection::Score ? 1UL : 2UL};
			return;
		}
		if (section==TrackerSection::Score) obj=score->gadget(item,PanelKey+item.id);
		else if (section==TrackerSection::MEDTables) obj=tables->gadget(item,PanelKey+item.id);
		else if (section==TrackerSection::MEDSample) obj=sampleTools->gadget(item,PanelKey+item.id);
		else if (section==TrackerSection::MEDFiles) {
			obj=action(item.text,PanelKey+item.id);
			files->bind(item.id,obj);
		}
		else if (section==TrackerSection::MEDPlay) obj=play->gadget(item,PanelKey+item.id);
		else if (section==TrackerSection::MEDMisc) obj=misc->gadget(item,PanelKey+item.id);
		else if (section==TrackerSection::MEDEdit) obj=keyEditor->gadget(item,PanelKey+item.id);
		else if (section==TrackerSection::MEDTranspose) obj=transpose->gadget(item,PanelKey+item.id);
		else if (section==TrackerSection::Volume) obj=volume->gadget(item,PanelKey+item.id);
		else if (section==TrackerSection::Library) {
			if (item.kind==List) obj=library.listView(item,PanelKey+item.id);
			else if (item.kind==Label) obj=library.statusField();
			else {
				obj=action(item.text,PanelKey+item.id);
				if (item.id>=ForgetName && item.id<=ArmDelete) library.modes[item.id-ForgetName]=obj;
			}
		} else if (item.kind==Entry) {
			const bool length=MEDBlockMenu::firstField(item.id);
			obj=MUI_NewObject(MUIC_String,StringFrame,MUIA_Font,(ULONG)font,
				MUIA_String_MaxLen,block.fieldDigits(item.id)+1,MUIA_String_Accept,(ULONG)"0123456789",
				MUIA_String_Contents,(ULONG)item.text,MUIA_CycleChain,TRUE,TAG_DONE);
			(length?lines:scale)=obj;
			if (obj) DoMethod(obj,MUIM_Notify,MUIA_String_Acknowledge,MUIV_EveryTime,
			                   application,2,MUIM_Application_ReturnID,PanelKey+MEDBlockMenu::entryAction(item.id));
		} else if (item.kind==Label) obj=caption(item.text);
		else {
			obj=action(item.text,PanelKey+item.id);
			if (obj && (item.style&Selected)) SetAttrs(obj,MUIA_Selected,TRUE,TAG_DONE);
			const int index=block.switchIndex(item.id);
			if (index>=0) rangeSwitches[index]=obj;
		}
		panelItems[itemCount++]={Child,(ULONG)obj};
	}
	MUI_EventHandlerNode dialogKeys={};
	Object *dialog=NULL,*name,*list,*loop,*fields[MidiPage::MaxFields];
	std::unique_ptr<MidiPage> midiPage;
	std::unique_ptr<MEDInstrumentFields> instrumentPage;
	// Intuition handles active strings before IDCMP_RAWKEY reaches
	// the window. Only pass the command to the application from the
	// edit hook. All document and MUI changes run in poll().
	Hook entryHook={};
	volatile UWORD pendingKey=None;
	static ULONG entryKey(Hook *hook,SGWork *work,ULONG *message)
	{
		if (*message!=SGH_KEY) return 0;
		const auto *event=work->IEvent;
		if (work->EditOp!=EO_ENTER && event && event->ie_Class==IECLASS_RAWKEY) {
			const Action key=MEDKeys::lookup(event->ie_Code,event->ie_Qualifier,true);
			if (MEDNavigation::instrumentShortcut(key)) {
				work->Actions=0;
				if (!(event->ie_Qualifier&IEQUALIFIER_REPEAT))
					static_cast<NativeSections *>(hook->h_Data)->pendingKey=key;
			}
		}
		return 1;
	}
	TagItem entries[MEDInstrumentView::FieldCount+1];
	int entryCount=0;
	void focusEntry(int id) override
	{
		auto *field=fields[MEDInstrumentView::fieldIndex(id)];
		SetAttrs(dialog,MUIA_Window_ActiveObject,(ULONG)field,TAG_DONE);
		SetAttrs(field,MUIA_String_BufferPos,0,TAG_DONE);
	}
	Object *midiStatus=nullptr,*midiGroup=nullptr;
	bool shown[MidiPage::MaxFields]={};
	void showMidiRows()
	{
		for (int i=0;i<midiPage->count();++i) {
			shown[i]=midiPage->visible(i);
			SetAttrs((Object *)midiItems[i].ti_Data,MUIA_ShowMe,shown[i],TAG_DONE);
		}
	}
	TagItem midiItems[MidiPage::MaxFields+3];
	void create(const Item &item) override
	{
		if (hasRows()) { rowControl(item); return; }
		if (item.kind==Entry) {
			const bool numeric=item.id!=InstrumentName;
			const bool signedValue=item.id==SamplePitch || item.id==SampleFine;
			auto *field=MUI_NewObject(MUIC_String,StringFrame,MUIA_String_EditHook,(ULONG)&entryHook,
				MUIA_String_MaxLen,numeric ? MEDInstrumentView::NumericLength+1 : MEDInstrumentView::NameLength+1,
				numeric ? MUIA_String_Accept : TAG_IGNORE,(ULONG)(signedValue ? "-0123456789" : "0123456789"),
				MUIA_String_Contents,(ULONG)instrumentPage->initial(item.id),
				MUIA_Font,(ULONG)font,MUIA_CycleChain,TRUE,TAG_DONE);
			fields[MEDInstrumentView::fieldIndex(item.id)]=field;
			if (field) DoMethod(field,MUIM_Notify,MUIA_String_Acknowledge,MUIV_EveryTime,
			                    application,2,MUIM_Application_ReturnID,Done);
			entries[entryCount++]={Child,(ULONG)MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
				Child,(ULONG)caption(item.text),Child,(ULONG)field,TAG_DONE)};
			return;
		}
		auto &r=*item.range;
		if (item.kind==Choice) {
			fields[item.id]=cycle(midiPage->choices(item.id),r.initial);
			midiItems[item.id]={Child,(ULONG)MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
				Child,(ULONG)caption(item.text),Child,(ULONG)fields[item.id],TAG_DONE)};
			return;
		}
		midiItems[item.id]={Child,(ULONG)slider(item.id,item.text,r.min,r.max,r.initial)};
	}
	void endPanel() override
	{
		if (!hasRows()) return;
		panelItems[itemCount]={TAG_DONE,0};
		panelRows[rowCount++]={Child,(ULONG)MUI_NewObjectA(MUIC_Group,panelItems)};
	}
	Object *midiControls()
	{
		midiPage->build(*this);
		showMidiRows();
		char status[80];
		midiPage->describe(status,sizeof(status));
		midiStatus=caption(status);
		midiItems[midiPage->count()]={Child,(ULONG)midiStatus};
		midiItems[midiPage->count()+1]={TAG_DONE,0};
		return midiGroup=MUI_NewObjectA(MUIC_Group,midiItems);
	}
	ModuleEditor *doc;
	Preferences *prefs;
	TrackerSection section;
	int instrument,index;
	char original[ModuleEditor::MAX_INSTEXT+1];
	static Object *caption(const char *text)
	{
		return MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_Text_Contents,(ULONG)text,TAG_DONE);
	}
	static Object *action(const char *title,ULONG id)
	{
		Object *obj=button(title);
		if (obj) DoMethod(obj,MUIM_Notify,MUIA_Pressed,FALSE,application,2,MUIM_Application_ReturnID,id);
		return obj;
	}
	Object *slider(int n,const char *label,int lo,int hi,int current)
	{
		fields[n]=MUI_NewObject(MUIC_Slider,SliderFrame,MUIA_Font,(ULONG)font,
			MUIA_Slider_Horiz,TRUE,MUIA_Numeric_Min,lo,MUIA_Numeric_Max,hi,
			MUIA_Numeric_Value,current,MUIA_FixWidth,smallLayout?142:250,TAG_DONE);
		return MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
			Child,(ULONG)caption(label),Child,(ULONG)fields[n],TAG_DONE);
	}
	int number(int n) { return int(value(fields[n],MUIA_Numeric_Value)); }

	Object *settings(const char *driver)
	{
		char audio[100];
		snprintf(audio,sizeof(audio),smallLayout?"Audio %.26s":"Audio driver    %s",driver?driver:"None");
		static const char *states[]={"Off","On",NULL};
		fields[2]=cycle(states,prefs->follow);
		fields[3]=cycle(states,prefs->wrap);
		static const char *keys[]={"MilkyTracker","OctaMED v4",NULL};
		static const char *playback[]={"Auto","FastTracker 2","ProTracker 2","ProTracker 3","OctaMED v4",NULL};
		fields[5]=cycle(playback,prefs->playback);
		fields[4]=cycle(keys,prefs->medKeys);
		return MUI_NewObject(MUIC_Group,
			Child,(ULONG)caption(audio),
			Child,(ULONG)MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
				Child,(ULONG)caption("Playback"),Child,(ULONG)fields[5],TAG_DONE),
			Child,(ULONG)MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
				Child,(ULONG)caption("Shortcuts"),Child,(ULONG)fields[4],TAG_DONE),
			Child,(ULONG)slider(0,"Octave",0,7,prefs->octave),
			Child,(ULONG)slider(1,"Row step",0,16,prefs->step),
			Child,(ULONG)MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
				Child,(ULONG)caption(smallLayout?"Follow":"Follow song"),Child,(ULONG)fields[2],
				Child,(ULONG)caption(smallLayout?"Wrap":"Wrap cursor"),Child,(ULONG)fields[3],TAG_DONE),TAG_DONE);
	}
	Object *manual()
	{
		list=MUI_NewObject(MUIC_List,InputListFrame,MUIA_Font,(ULONG)font,
			MUIA_List_ConstructHook,MUIV_List_ConstructHook_String,
			MUIA_List_DestructHook,MUIV_List_DestructHook_String,TAG_DONE);
		return MUI_NewObject(MUIC_Listview,MUIA_Listview_List,(ULONG)list,
			MUIA_FixWidth,smallLayout?272:600,MUIA_FixHeight,classicScreen->Height<400?150:330,TAG_DONE);
	}
	void fillManual()
	{
		SetAttrs(list,MUIA_List_Quiet,TRUE,TAG_DONE);
		auto add=[this](const char *line) {
			while (smallLayout && strlen(line)>31) {
				char part[32];
				int n=31;
				while (n && line[n]!=' ') --n;
				if (!n) n=31;
				memcpy(part,line,n);
				part[n]=0;
				DoMethod(list,MUIM_List_InsertSingle,(ULONG)part,MUIV_List_Insert_Bottom);
				line+=n;
				while (*line==' ') ++line;
			}
			DoMethod(list,MUIM_List_InsertSingle,(ULONG)line,MUIV_List_Insert_Bottom);
		};
		if (smallLayout) {
			add("MilkyTracker / MUI shortcuts");
			add("Ctrl-O   Load    Ctrl-S   Save");
			add("Ctrl-Z   Undo    Ctrl-Y   Redo");
			add("Ctrl-Q   Quit    Arrows   Move");
			add("Space    Toggle step entry");
			add("Z / Q    Note rows");
			add("Click a scope to mute");
		} else {
			add("MilkyTracker on Amiga    /    Native MUI shortcuts");
			add("Ctrl-O   Load     Ctrl-S   Save     Ctrl-Q   Quit");
			add("Space    Step entry     Z / Q   Note rows     Arrows   Move");
			add("Ctrl-Z   Undo     Ctrl-Y   Redo     Click a scope to mute");
		}
		add("Use Instr or Sample to open the corresponding editor.");
		add("Choose Synth there to edit a MED program or generate PCM.");
		add("The desktop manual below also describes PPUI-only tools.");
		char line[72];
		unsigned n=0;
		for (unsigned i=0;i<milkytracker_help_len;++i) {
			char c=milkytracker_help[i];
			if (c=='\r') continue;
			if (c=='\n' || n==(smallLayout?31:sizeof(line)-1)) {
				unsigned split=n;
				if (c!='\n') {
					while (split && line[split-1]!=' ') --split;
					if (!split) split=n;
				}
				char saved=split<n?line[split]:0;
				line[split]=0;
				add(line);
				line[split]=saved;
				n-=split;
				memmove(line,line+split,n);
			}
			if (c!='\n') line[n++]=c;
		}
		if (n) { line[n]=0; add(line); }
		SetAttrs(list,MUIA_List_Quiet,FALSE,TAG_DONE);
	}
	Object *editor(bool sample)
	{
		memset(original,0,sizeof(original));
		if (sample) doc->getSampleName(instrument,index,original,ModuleEditor::MAX_SMPTEXT);
		else doc->getInstrumentName(instrument,original,ModuleEditor::MAX_INSTEXT);
		name=MUI_NewObject(MUIC_String,StringFrame,MUIA_String_MaxLen,sizeof(original),
			MUIA_String_Contents,(ULONG)original,MUIA_Font,(ULONG)font,MUIA_CycleChain,TRUE,TAG_DONE);
		char head[96];
		Object *controls;
		if (sample) {
			auto &s=*doc->getSampleEditor();
			snprintf(head,sizeof(head),"Sample %02X    %lu frames    %d bit",index,
				(unsigned long)s.getSample()->samplen,s.is16Bit()?16:8);
			static const char *modes[]={"Loop off","Forward loop","Ping-pong loop","One-shot loop",NULL};
			loop=cycle(modes,s.getLoopType());
			controls=MUI_NewObject(MUIC_Group,
				Child,(ULONG)slider(0,"Volume",0,64,s.getFT2Volume()),
				Child,(ULONG)slider(1,"Panning",0,255,s.getPanning()),
				Child,(ULONG)slider(2,"Finetune",-128,127,s.getFinetune()),
				Child,(ULONG)loop,TAG_DONE);
		} else {
			const auto *ins=doc->getInstrumentInfo(instrument);
			snprintf(head,sizeof(head),"Instrument %02X    %d sample slots",instrument+1,ins->numUsedSamples);
			controls=MUI_NewObject(MUIC_Group,
				Child,(ULONG)slider(0,"Fadeout",0,4096,std::min<int>(ins->volfade,4096)),
				Child,(ULONG)slider(1,"Vibrato speed",0,255,ins->vibrate),
				Child,(ULONG)slider(2,"Vibrato depth",0,15,ins->vibdepth),
				Child,(ULONG)slider(3,"Vibrato sweep",0,255,ins->vibsweep),TAG_DONE);
		}
		return MUI_NewObject(MUIC_Group,Child,(ULONG)caption(head),Child,(ULONG)name,
			Child,(ULONG)controls,Child,(ULONG)MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
				Child,(ULONG)action("_Load",Load),Child,(ULONG)action("_Save",Save),
				section==TrackerSection::Instrument?Child:TAG_IGNORE,
				section==TrackerSection::Instrument?(ULONG)action("_MIDI",Routing):0,
#ifdef SYNTH
				Child,(ULONG)action("S_ynth",Synth),
#endif
				TAG_DONE),TAG_DONE);
	}
	Object *patternTools()
	{
		static const char *targets[]={"Current track","Current pattern","Whole song",NULL};
		fields[0]=cycle(targets,PatternEdit::Pattern);
		int selected=instrument+1;
		if (section==TrackerSection::Advanced)
			return MUI_NewObject(MUIC_Group,
				Child,(ULONG)caption("Remap instrument numbers"),
				Child,(ULONG)fields[0],
				Child,(ULONG)slider(1,"From",1,ModuleEditor::MAX_INSTRUMENTS,selected),
				Child,(ULONG)slider(2,"To",1,ModuleEditor::MAX_INSTRUMENTS,selected),TAG_DONE);
		static const char *instruments[]={"All instruments","Selected instrument",NULL};
		fields[4]=cycle(instruments,0);
		return MUI_NewObject(MUIC_Group,
			Child,(ULONG)fields[0],Child,(ULONG)fields[4],
			Child,(ULONG)slider(1,"Semitones",-48,48,1),
			Child,(ULONG)slider(2,"First note",1,ModuleEditor::MAX_NOTE,1),
			Child,(ULONG)slider(3,"Last note",1,ModuleEditor::MAX_NOTE,ModuleEditor::MAX_NOTE),TAG_DONE);
	}
	Object *optimizer()
	{
		int unused=doc->removeUnusedPatterns(true);
		char count[48];
		snprintf(count,sizeof(count),"Unused patterns  %d",unused);
		return MUI_NewObject(MUIC_Group,
			Child,(ULONG)caption(count),
			Child,(ULONG)caption("Remove unused patterns and"),
			Child,(ULONG)caption("renumber the order list."),
			Child,(ULONG)caption("This clears pattern undo."),TAG_DONE);
	}
	void apply()
	{
		if (section==TrackerSection::Configuration) {
			prefs->octave=number(0);
			prefs->step=number(1);
			prefs->follow=value(fields[2],MUIA_Cycle_Active)!=0;
			prefs->wrap=value(fields[3],MUIA_Cycle_Active)!=0;
			prefs->playback=value(fields[5],MUIA_Cycle_Active);
			prefs->medKeys=value(fields[4],MUIA_Cycle_Active)!=0;
			return;
		}
		if (section==TrackerSection::Help) return;
		const char *text=(const char *)value(name,MUIA_String_Contents);
		if (section==TrackerSection::Sample) {
			auto &s=*doc->getSampleEditor();
			if (strcmp(original,text)) doc->setSampleName(instrument,index,text,ModuleEditor::MAX_SMPTEXT);
			if (number(0)!=s.getFT2Volume()) s.setFT2Volume(number(0));
			if (number(1)!=s.getPanning()) s.setPanning(number(1));
			if (number(2)!=s.getFinetune()) s.setFinetune(number(2));
			int type=value(loop,MUIA_Cycle_Active);
			if (s.isEditableSample() && type!=s.getLoopType()) s.setLoopType(type);
		} else {
			if (strcmp(original,text)) doc->setInstrumentName(instrument,text,ModuleEditor::MAX_INSTEXT);
			auto *ins=doc->getInstrumentInfo(instrument);
			using Parameter=ModuleEditor::InstrumentParameter;
			if (number(0)!=std::min<int>(ins->volfade,4096))
				doc->setInstrumentParameter(instrument,Parameter::Fadeout,number(0));
			if (number(1)!=ins->vibrate)
				doc->setInstrumentParameter(instrument,Parameter::VibratoSpeed,number(1));
			if (number(2)!=ins->vibdepth)
				doc->setInstrumentParameter(instrument,Parameter::VibratoDepth,number(2));
			if (number(3)!=ins->vibsweep)
				doc->setInstrumentParameter(instrument,Parameter::VibratoSweep,number(3));
		}
	}
public:
	void closePanel() { DoMethod(application,MUIM_Application_ReturnID,Cancel); }
	bool hasRows() const { return section==TrackerSection::Block || section==TrackerSection::MEDTables || section==TrackerSection::MEDSample || section==TrackerSection::MEDFiles || section==TrackerSection::MEDPlay || section==TrackerSection::MEDMisc || section==TrackerSection::MEDEdit || section==TrackerSection::MEDTranspose || section==TrackerSection::Volume || section==TrackerSection::Library || section==TrackerSection::Score; }
	std::unique_ptr<StandardScore> score;
	std::unique_ptr<StandardVolume> volume;
	std::unique_ptr<StandardEdit> keyEditor;
	std::unique_ptr<StandardMisc> misc;
	std::unique_ptr<StandardTables> tables;
	std::unique_ptr<StandardSampleTools> sampleTools;
	std::unique_ptr<StandardFiles> files;
	std::unique_ptr<StandardPlay> play;
	std::unique_ptr<StandardTranspose> transpose;
	bool transposeActive() const { return dialog && section==TrackerSection::MEDTranspose; }
	bool scoreActive() const { return dialog && section==TrackerSection::Score; }
	StandardLibrary library;
	bool libraryActive() const { return dialog && section==TrackerSection::Library; }
	Object *nativeWindow() const { return dialog; }
	PatternEdit edit;
	MEDBlockMenu block;
	void updateMidi()
	{
		if (!midiPage || !dialog) return;
		bool changed=midiPage->statusChanged();
		for (int i=0;i<midiPage->count();++i) {
			if (!shown[i]) continue;
			const int n=midiPage->choices(i) ? int(value(fields[i],MUIA_Cycle_Active)) : number(i);
			if (n!=midiPage->field(i).value) {
				midiPage->change(i,n);
				changed=true;
			}
		}
		if (changed) {
			for (int i=0;i<midiPage->count();++i) {
				if (shown[i]==midiPage->visible(i)) continue;
				if (DoMethod(midiGroup,MUIM_Group_InitChange)) {
					showMidiRows();
					DoMethod(midiGroup,MUIM_Group_ExitChange);
				}
				break;
			}
			char status[80];
			midiPage->describe(status,sizeof(status));
			SetAttrs(midiStatus,MUIA_Text_Contents,(ULONG)status,TAG_DONE);
		}
	}
	bool active() const { return dialog!=NULL; }
	void focusInstrumentField()
	{
		if (!instrumentPage || pendingKey==None) return;
		const Action key=Action(pendingKey);
		pendingKey=None;
		if (key==ClearInstrumentName) {
			instrumentPage->clearName();
			SetAttrs(fields[0],MUIA_String_Contents,(ULONG)"",TAG_DONE);
		}
		instrumentPage->focus(*this,key);
	}
	void open(TrackerSection request,ModuleEditor &module,Preferences &options,const char *driver,
	          std::unique_ptr<MEDInstrumentFields> page={})
	{
		if (active()) return;
		doc=&module;
		prefs=&options;
		section=request;
		instrument=doc->getCurrentInstrumentIndex();
		index=doc->getCurrentSampleIndex();
		Object *body;
		const char *title;
		midiPage.reset();
		instrumentPage=std::move(page);
		switch (section) {
		case TrackerSection::Midi: case TrackerSection::InstrumentMidi:
			midiPage.reset(new MidiPage(module,section==TrackerSection::Midi ? MidiPage::Sync : MidiPage::Instrument));
			title=midiPage->title();
			body=midiControls();
			break;
		case TrackerSection::Advanced: case TrackerSection::Transpose:
			title=section==TrackerSection::Advanced?"Advanced edit":"Transpose";
			body=patternTools();
			break;
		case TrackerSection::Optimize:
			title="Optimize";
			body=optimizer();
			break;
		case TrackerSection::Score:
		case TrackerSection::Library:
		case TrackerSection::MEDEdit:
		case TrackerSection::MEDTables:
		case TrackerSection::MEDSample:
		case TrackerSection::MEDFiles:
		case TrackerSection::MEDPlay:
		case TrackerSection::MEDMisc:
		case TrackerSection::MEDTranspose:
		case TrackerSection::Volume:
		case TrackerSection::Block:
			title=section==TrackerSection::MEDTables ? "MED synth tables" : section==TrackerSection::MEDSample ? "Sample tools" :
			      section==TrackerSection::MEDFiles ? "Files" : section==TrackerSection::MEDPlay ? "Play" : section==TrackerSection::MEDMisc ? "Misc" : section==TrackerSection::MEDEdit ? "Edit" :
			      section==TrackerSection::MEDTranspose ? "Transpose" : section==TrackerSection::Volume ? "Volume" :
			      section==TrackerSection::Score ? "Score" : section==TrackerSection::Library ? "SLIST" :
			      block.rangeMode ? "Range" : "Block";
			rowCount=0;
			panelRows[rowCount++]={MUIA_Group_Spacing,1};
			if (section==TrackerSection::MEDPlay) shiftClick=false;
			if (section==TrackerSection::Library) MEDLibraryDialog::build(*this,true);
			else if (section==TrackerSection::Score) { MEDScoreDialog::build(*this,smallLayout); score->update(); }
			else if (section==TrackerSection::Volume) { MEDVolumeDialog::build(*this); volume->update(); }
			else if (section==TrackerSection::MEDTranspose) { MEDTransposeDialog::build(*this); transpose->update(true); }
			else if (section==TrackerSection::MEDEdit) { MEDEditDialog::build(*this); keyEditor->update(); }
			else if (section==TrackerSection::MEDTables) {
				auto page=[&](MEDTableDialog::Part part) {
					rowCount=1;
					MEDTableDialog::build(*this,part);
					panelRows[rowCount]={TAG_DONE,0};
					return MUI_NewObjectA(MUIC_Group,panelRows);
				};
				auto *commands=page(MEDTableDialog::Tables);
				auto *wave=page(MEDTableDialog::Wave);
				auto *bank=page(MEDTableDialog::Bank);
				tables->pages=MUI_NewObject(MUIC_Group,MUIA_Group_PageMode,TRUE,
					Child,(ULONG)commands,Child,(ULONG)wave,Child,(ULONG)bank,TAG_DONE);
				rowCount=1;
				MEDTableDialog::build(*this,MEDTableDialog::Common);
				panelRows[rowCount++]={Child,(ULONG)tables->pages};
				tables->update();
			}
			else if (section==TrackerSection::MEDSample) {
				auto page=[&](MEDSampleDialog::Part part) {
					rowCount=1;
					MEDSampleDialog::build(*this,part);
					panelRows[rowCount]={TAG_DONE,0};
					return MUI_NewObjectA(MUIC_Group,panelRows);
				};
				auto *effects=page(MEDSampleDialog::Effects);
				auto *wave=page(MEDSampleDialog::Wave);
				sampleTools->pages=MUI_NewObject(MUIC_Group,MUIA_Group_PageMode,TRUE,
					Child,(ULONG)effects,Child,(ULONG)wave,TAG_DONE);
				rowCount=1;
				MEDSampleDialog::build(*this,MEDSampleDialog::Common);
				panelRows[rowCount++]={Child,(ULONG)sampleTools->pages};
				sampleTools->update();
			}
			else if (section==TrackerSection::MEDFiles) { MEDFileDialog::build(*this); files->update(); }
			else if (section==TrackerSection::MEDPlay) { MEDPlayDialog::build(*this); play->update(); }
			else if (section==TrackerSection::MEDMisc) misc->build(*this);
			else block.build(*this);
			panelRows[rowCount]={TAG_DONE,0};
			body=MUI_NewObjectA(MUIC_Group,panelRows);
			break;
		case TrackerSection::Configuration:
			title=smallLayout?"Configuration":"MilkyTracker - Configuration";
			body=settings(driver);
			break;
		case TrackerSection::Help:
			title="MilkyTracker - Help";
			body=manual();
			break;
		case TrackerSection::Instrument: case TrackerSection::Sample:
			if (instrument<0 || instrument>=doc->getNumInstruments() ||
			    (section==TrackerSection::Sample && (index<0 || index>=doc->getNumSamples(instrument) ||
			    !doc->getSampleEditor()->getSample()))) { message("Select an instrument first."); return; }
			if (instrumentPage) {
				title="Instrument";
				entryCount=0;
				pendingKey=None;
#ifdef __amigaos4__
				entryHook.h_Entry=(HOOKFUNC)entryKey;
#else
				entryHook.h_Entry=(HOOKFUNC)HookEntry;
				entryHook.h_SubEntry=(HOOKFUNC)entryKey;
#endif
				entryHook.h_Data=this;
				instrumentPage->build(*this);
				entries[entryCount]={TAG_DONE,0};
				body=MUI_NewObjectA(MUIC_Group,entries);
				break;
			}
			title=section==TrackerSection::Sample ?
				(smallLayout?"Sample editor":"MilkyTracker - Sample editor") :
				(smallLayout?"Instrument editor":"MilkyTracker - Instrument editor");
			body=editor(section==TrackerSection::Sample);
			break;
		default: return;
		}
		Object *footer=section==TrackerSection::Score ? action("_Close",Done) :
			(section==TrackerSection::Help || hasRows()) ? action("_Close",Cancel) :
			MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,Child,(ULONG)action("_Apply",Done),
				Child,(ULONG)action("_Cancel",Cancel),TAG_DONE);
		Object *root=MUI_NewObject(MUIC_Group,Child,(ULONG)body,Child,(ULONG)footer,TAG_DONE);
		if (!root) { message("Could not create section controls."); return; }
		dialog=MUI_NewObject(MUIC_Window,MUIA_Window_Screen,(ULONG)classicScreen,
			MUIA_Window_Title,(ULONG)title,MUIA_Window_SizeGadget,FALSE,
			MUIA_Window_RootObject,(ULONG)root,TAG_DONE);
		if (!dialog) { MUI_DisposeObject(root); message("Could not create window."); return; }
		DoMethod(application,OM_ADDMEMBER,(ULONG)dialog);
		DoMethod(dialog,MUIM_Notify,MUIA_Window_CloseRequest,TRUE,application,2,MUIM_Application_ReturnID,Cancel);
		if (section==TrackerSection::Help) fillManual();
		if (transposeActive()) SetAttrs(dialog,MUIA_Window_DisableKeys,MUIKEYF_WINDOW_CLOSE,TAG_DONE);
		SetAttrs(window,MUIA_Window_Sleep,TRUE,TAG_DONE);
		SetAttrs(dialog,MUIA_Window_Open,TRUE,TAG_DONE);
		if (!value(dialog,MUIA_Window_Open)) { close(); message("Could not open section."); return; }
		if (libraryActive() || scoreActive() || transposeActive() || play || tables || sampleTools) {
			if (libraryActive()) library.begin();
			dialogKeys=keyboard;
			dialogKeys.ehn_Events=play ? IDCMP_MOUSEBUTTONS :
				IDCMP_RAWKEY | ((scoreActive() || sampleTools || tables) ? IDCMP_MOUSEBUTTONS : 0);
			DoMethod(dialog,MUIM_Window_AddEventHandler,&dialogKeys);
		}
		if (instrumentPage) instrumentPage->focus(*this,FocusInstrumentName);
	}
	void close()
	{
		if (!dialog) return;
		if (dialogKeys.ehn_Object) {
			DoMethod(dialog,MUIM_Window_RemEventHandler,&dialogKeys);
			dialogKeys={};
		}
		SetAttrs(dialog,MUIA_Window_Open,FALSE,TAG_DONE);
		DoMethod(application,OM_REMMEMBER,(ULONG)dialog);
		MUI_DisposeObject(dialog);
		dialog=NULL;
		instrumentPage.reset();
		score.reset();
		volume.reset();
		keyEditor.reset();
		misc.reset();
		tables.reset();
		sampleTools.reset();
		files.reset();
		play.reset();
		if (transpose) { transpose->close(); transpose.reset(); }
		SetAttrs(window,MUIA_Window_Sleep,FALSE,MUIA_Window_Activate,TRUE,TAG_DONE);
		redraw=true;
	}
	Action handle(ULONG id)
	{
		if (section==TrackerSection::MEDTables) {
			if (id==Cancel) close();
			else if (id==PanelKey+SynthEditor) { close(); return SynthEditor; }
			else if (id>=PanelKey && id<PanelKey+ActionCount) {
				const Action a=Action(id-PanelKey);
				if (MEDTableDialog::changesBank(a)) return a;
				tables->handle(a,dialog);
			}
			else if (id>=MedCommand+SynthRow && id<=MedCommand+SynthOpcodeLast)
				tables->handle(Action(id-MedCommand),dialog);
			return None;
		}
		if (section==TrackerSection::MEDSample) {
			if (id==Cancel) close();
			else if (sampleTools->model.live()) return MEDSampleDialog::inputCommand(id) ? Action(id) : None;
			else if (id>=NoteKey && id<NoteKey+24) sampleTools->pick(dialog,EnterNote,id-NoteKey);
			else if (id==MedCommand+CancelNotePick || id==MedCommand+Octave12 || id==MedCommand+Octave23)
				sampleTools->pick(dialog,Action(id-MedCommand));
			else if (id>=PanelKey && id<PanelKey+ActionCount && MEDSampleDialog::includes(id-PanelKey))
				return Action(id-PanelKey);
			return None;
		}
		if (section==TrackerSection::MEDPlay || section==TrackerSection::MEDFiles) {
			if (id==Cancel) close();
			else if (id>=PanelKey && id<PanelKey+ActionCount) {
				const Action key=Action(id-PanelKey);
				const auto command=files ? files->handle(key) : play->handle(key);
				if (command!=None) close();
				return command;
			}
			return None;
		}
		if (section==TrackerSection::MEDMisc) {
			if (id==Cancel) close();
			else if (id>=PanelKey && id<PanelKey+ActionCount) {
				const auto command=misc->handle(Action(id-PanelKey));
				if (command!=None) close();
				return command;
			}
			return None;
		}
		if (section==TrackerSection::MEDEdit) {
			if (id==Cancel) { close(); return None; }
			if (id<PanelKey || id>=PanelKey+ActionCount) return None;
			const auto action=Action(id-PanelKey);
			if (action==SetSpacing) input=keyEditor->spacing();
			return action;
		}
		if (transposeActive()) {
			if (id==Cancel) { close(); return None; }
			if (id==MedCommand+CancelNotePick) return CancelNotePick;
			if (id>=NoteKey && id<NoteKey+24 && transpose->picking()) {
				input=id-NoteKey;
				return EnterNote;
			}
			if (id<PanelKey+AffectSong || id>PanelKey+CancelNotePick) return None;
			const auto action=Action(id-PanelKey);
			transpose->prepare(action);
			return action;
		}
		if (scoreActive()) {
			if (id==Cancel || (id==Done && score->handle(None))) { close(); return None; }
			if (id>=PanelKey && id<PanelKey+ActionCount) score->handle(Action(id-PanelKey));
			return None;
		}
		if (libraryActive()) {
			if (id==Cancel) { close(); return None; }
			if (id<PanelKey+SelectName || id>PanelKey+SavePathsSystem) return None;
			return library.handle(Action(id-PanelKey));
		}
		if (section==TrackerSection::Volume) {
			if (id==Cancel) close();
			else if (id>=PanelKey+VolumeTrack0 && id<=PanelKey+MasterUp10) volume->handle(Action(id-PanelKey));
			return None;
		}
		if (section==TrackerSection::Block) {
			if (id==Cancel) { close(); return None; }
			if (id<PanelKey || id>=PanelKey+ActionCount) return None;
			const char *error=block.choose(Action(id-PanelKey),(const char *)value(lines,MUIA_String_Contents),
			                               (const char *)value(scale,MUIA_String_Contents));
			if (error) {
				char title[]="Block / Range",ok[]="_OK";
				MUI_RequestA(application,dialog,0,title,ok,(STRPTR)error,NULL);
				return None;
			}
			if (block.action==None) {
				for (int i=RangeTrack0;i<=ChordReset;++i) {
					const int index=block.switchIndex(i);
					if (index>=0 && rangeSwitches[index])
						SetAttrs(rangeSwitches[index],MUIA_Selected,block.selected(i),TAG_DONE);
				}
				return None;
			}
			close();
			return MEDBlockMenu::opensDialog(block.action) ? block.action : ApplyBlockEdit;
		}
		if (instrumentPage) {
			if (id!=Done && id!=Cancel) return None;
			if (id==Done) {
				MEDInstrumentView::Fields text;
				for (int i=0;i<entryCount;++i) {
					const int key=instrumentPage->id(i);
					text[key]=(const char *)value(fields[MEDInstrumentView::fieldIndex(key)],MUIA_String_Contents);
				}
				if (const char *error=instrumentPage->apply(text)) {
					MUI_RequestA(application,dialog,0,(STRPTR)"Instrument",(STRPTR)"_OK",(STRPTR)error,NULL);
					return None;
				}
			}
			close();
			return SectionApplied;
		}
		if (id<Done || id>Routing) return None;
		if (midiPage) {
			if (id==Done) {
				updateMidi();
				if (const char *error=midiPage->apply()) {
					MUI_RequestA(application,dialog,0,(STRPTR)"MIDI",(STRPTR)"_OK",(STRPTR)error,NULL);
					return None;
				}
			}
			close();
			return None;
		}
		if (id==Done && (section==TrackerSection::Advanced || section==TrackerSection::Transpose ||
		                 section==TrackerSection::Optimize)) {
			edit={};
			edit.operation=section;
			if (section!=TrackerSection::Optimize)
				edit.scope=PatternEdit::Scope(value(fields[0],MUIA_Cycle_Active));
			if (section==TrackerSection::Advanced) {
				edit.from=number(1);
				edit.to=number(2);
			} else if (section==TrackerSection::Transpose) {
				edit.semitones=number(1);
				edit.firstNote=number(2);
				edit.lastNote=number(3);
				if (edit.firstNote>edit.lastNote) {
					MUI_RequestA(application,dialog,0,(STRPTR)"Transpose",(STRPTR)"_OK",
						(STRPTR)"Invalid note range.",NULL);
					return None;
				}
				if (value(fields[4],MUIA_Cycle_Active)) edit.from=instrument+1;
			}
			close();
			return ApplyPatternEdit;
		}
		if (id==Done || id==Save || id==Synth || id==Routing) apply();
		close();
		if (id==Routing) return InstrumentMidi;
		if (id==Synth) return SynthEditor;
		if (id==Load) return section==TrackerSection::Sample?LoadSample:LoadInstrument;
		if (id==Save) return section==TrackerSection::Sample?SaveSample:SaveInstrument;
		return id==Done ? SectionApplied : None;
	}
} sections;
}
