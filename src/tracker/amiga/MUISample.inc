// SMPED uses native keys and strings. Only the signal is a custom area.
// The pattern bitmap is idle while the sample page owns the lower group.
class SamplePanel : private TrackerUIUpdates
{
	ClassicPanel<64> panel;
	Object *controls[PCMLength-PCMGraph+1];
	Object *&control(int id) { return controls[id-PCMGraph]; }
	int anchor=-1;
	int point() const
	{
		auto *w=nativeWindow();
		if (!w) return -1;
		const int x=w->MouseX-WORD(value(graph,MUIA_LeftEdge));
		const int y=w->MouseY-WORD(value(graph,MUIA_TopEdge));
		return x>=0 && x<640 && y>=0 && y<64 ? int(MEDSampleView::point(x,y)) : -1;
	}
	void setLabel(int id,const char *label) override
	{
		if (id==PCMLength) textField(control(id),label);
		else if (value(window,MUIA_Window_ActiveObject)!=(ULONG)control(id))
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
			return graph=bindControl((Object *)NewObject(areaClass->mcc_Class,NULL,
				MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,
				MUIA_FixHeight,64,MUIA_FillArea,FALSE,TAG_DONE),a);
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
	struct Plot {
		RastPort *rp;
		void range(int a,int b)
		{
			SetAPen(rp,pen(Shadow));
			RectFill(rp,a,0,b-1,63);
		}
		void baseline()
		{
			SetAPen(rp,pen(Ink));
			Move(rp,0,32);
			Draw(rp,639,32);
		}
		void marker(int i) { Move(rp,i,0); Draw(rp,i,63); }
		void signal(const unsigned char *points,bool dots)
		{
			SetAPen(rp,pen(White));
			if (dots) {
				for (int i=0;i<640;++i) WritePixel(rp,i,points[i]);
			} else {
				Move(rp,0,points[0]);
				for (int i=1;i<640;++i) Draw(rp,i,points[i]);
			}
		}
		void overview(int a,int b)
		{
			SetAPen(rp,pen(Ink));
			RectFill(rp,a,59,b,62);
		}
	};
public:
	Object *graph;
	Object *body()
	{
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
		for (int a=PCMStart;a<=PCMPhase;++a)
			if ((ULONG)control(a)==focus) return true;
		return false;
	}
	void press() { anchor=point(); }
	Action handle(Action a)
	{
		if (a==PCMGraph) {
			int end=point();
			if (end<0 || anchor<0) return None;
			input=MEDSampleView::stroke(anchor,end);
			anchor=-1;
		} else if (a>=PCMStart && a<=PCMPhase) {
			const auto *text=(const char *)value(control(a),MUIA_String_Contents);
			const bool ok=MEDSampleEditor::number(text,input);
			SetAttrs(window,MUIA_Window_ActiveObject,MUIV_Window_ActiveObject_None,TAG_DONE);
			if (!ok) return None;
		}
		return a;
	}
	void update(const MEDSampleView &v,const MEDSampleView &old,bool all)
	{
		if (!all && !memcmp(&v,&old,sizeof(v))) return;
		v.update(*this);
		MUI_Redraw(graph,MADF_DRAWOBJECT);
	}
	void paint(RastPort &screen,const MEDSampleView &v)
	{
		if (!patternBitmap) return;
		RastPort rp;
		InitRastPort(&rp);
		rp.BitMap=patternBitmap;
		SetAPen(&rp,pen(Paper));
		RectFill(&rp,0,0,639,63);
		Plot plot={&rp};
		v.plot(plot);
		BltBitMapRastPort(patternBitmap,0,0,&screen,WORD(value(graph,MUIA_LeftEdge)),
			WORD(value(graph,MUIA_TopEdge)),640,64,0xc0);
	}
} samplePanel;
