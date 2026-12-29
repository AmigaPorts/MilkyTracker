// SMPED uses native keys and strings. Only the signal is a custom area.
// The pattern bitmap is idle while the sample page owns the lower group.
class SamplePanel : private TrackerUIUpdates
{
	ClassicPanel<68> panel;
	bool restoreMenus=false;
	Object *controls[PCMFromLoop-PCMGraph+1];
	Object *&control(int id) { return controls[id-PCMGraph]; }
	void setLabel(int id,const char *label) override
	{
		if (value(window,MUIA_Window_ActiveObject)!=(ULONG)control(id))
			quiet(control(id),MUIA_String_Contents,(ULONG)label);
	}
	void setButtonText(int id,const char *label) override { textField(control(id),label); }
	void setEnabled(int id,bool enabled) override
	{
		if (bool(value(control(id),MUIA_Disabled))==enabled)
			SetAttrs(control(id),MUIA_Disabled,!enabled,TAG_DONE);
	}
	void select(int id,bool on) override { highlight(control(id),on); }
	void setValue(int,int,int) override {}
	Object *gadget(const TrackerUI::Item &r)
	{
		const auto a=Action(r.id);
		switch (r.kind) {
		case TrackerUI::Waveform:
			return graph=(Object *)NewObject(areaClass->mcc_Class,NULL,
				MUIA_FixHeight,64,MUIA_FillArea,FALSE,TAG_DONE);
		case TrackerUI::Label:
			if (a==None) return field(r.text,0,false,false,&panelKeyFont);
			return control(a)=field(r.text,0,false,false,font);
		case TrackerUI::Entry:
			control(a)=bindControl(MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),
				MUIA_Font,(ULONG)font,MUIA_String_MaxLen,MEDNumberField(r).digits+1,
				MUIA_String_Accept,(ULONG)"0123456789",MUIA_CycleChain,TRUE,TAG_DONE),
				a,MUIA_String_Acknowledge,MUIV_EveryTime);
			return framed(control(a),Raised);
		case TrackerUI::Button: return control(a)=key(a,r.text,0,0,&panelKeyFont);
		default: return nullptr;
		}
	}
public:
	Object *graph;
	MEDSampleStroke stroke;
	Object *body()
	{
		stroke.active=false;
		restoreMenus=false;
		struct Layout : TrackerUI {
			SamplePanel &page;
			std::vector<ClassicSlot> children;
			explicit Layout(SamplePanel &page):page(page) {}
			void create(const Item &item) override
			{
				children.push_back({page.gadget(item),WORD(item.x),WORD(item.y),WORD(item.width),WORD(item.height)});
			}
			void endPanel() override {}
		} layout(*this);
		buildMEDSampleLayout(layout);
		return panel.makeGroup(0,77,640,120,layout.children,Flat);
	}
	bool editing(ULONG focus)
	{
		for (int a=PCMLength;a<=PCMPhase;++a)
			if ((ULONG)control(a)==focus) return true;
		return false;
	}
	bool button(const IntuiMessage &event,const MEDSampleView &v)
	{
		return NativeSampleGraph::press(graph,stroke,event,v,PCMGraph);
	}
	void motion()
	{
		if (stroke.active) NativeSampleGraph::motion(graph,stroke,ui.shows(SamplePage) ? nativeWindow() : nullptr);
	}
	Action handle(Action a)
	{
		if (a>=PCMLength && a<=PCMPhase) {
			const auto *text=(const char *)value(control(a),MUIA_String_Contents);
			const bool ok=MEDSampleEditor::number(text,input);
			SetAttrs(window,MUIA_Window_ActiveObject,MUIV_Window_ActiveObject_None,TAG_DONE);
			if (!ok) return None;
		}
		return a;
	}
	void update(const MEDSampleView &v,const MEDSampleView &old,bool all)
	{
		// During capture Intuition must deliver MENUDOWN to the window
		// instead of opening the Workbench menu strip.
		if (auto *w=nativeWindow()) {
			if (v.mode!=MEDRecorder::Idle && !(w->Flags&WFLG_RMBTRAP)) {
				restoreMenus=true;
				w->Flags|=WFLG_RMBTRAP;
			} else if (v.mode==MEDRecorder::Idle && restoreMenus) {
				restoreMenus=false;
				w->Flags&=~WFLG_RMBTRAP;
			}
		}
		if (memcmp(&v,&old,sizeof(v))) stroke.active=false;
		else if (!all) return;
		if (all || v.mode<MEDRecorder::Monitor || v.mode!=old.mode) v.update(*this);
		MUI_Redraw(graph,MADF_DRAWOBJECT);
	}
	void paint(RastPort &screen,const MEDSampleView &v,bool all)
	{
		NativeSampleGraph::paint(graph,patternBitmap,screen,v,stroke,all,Paper,Ink,Shadow,White);
	}
} samplePanel;
