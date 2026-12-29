// The two signal areas are the only graphics on this page. The command
// columns, including the selectable rows, are native MUI text objects.
class LiveSynthPanel : private TrackerUIUpdates
{
	ClassicPanel<4> emptyPanel;
	ClassicPanel<16> upper;
	ClassicPanel<80> lower;
	ClassicPanel<6> columns[4];
	ClassicPanel<1> entries[4];
	Object *cells[4][6],*controls[WaveDrawRight-SynthRow+1],*values[4],*left;
	Object *&control(int id) { return controls[id-SynthRow]; }
	unsigned firstBinding,lastBinding;
	bool unavailable;
	// The panel bevel ends at the sides of the bottom bank. A single
	// surrounding frame would paint over the keys' lower-right corners.
	struct Edge { Object *object; Pen color; };
	Edge edges[9];
	unsigned edgeCount;
	Object *edge(Pen color)
	{
		auto *obj=MUI_NewObject(MUIC_Rectangle,NoFrame,InnerSpacing(0,0),
			MUIA_Background,(ULONG)ui.backgrounds[color],TAG_DONE);
		edges[edgeCount++]={obj,color};
		return obj;
	}
	Object *label(const char *s) { return field(s,0,false,false,&panelKeyFont); }
	Object *numeric(Action a,bool sign=false)
	{
		return bindControl(MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,sign?5:4,MUIA_String_Accept,(ULONG)(sign?"-0123456789":"0123456789"),
			MUIA_CycleChain,TRUE,TAG_DONE),a,MUIA_String_Acknowledge,MUIV_EveryTime);
	}
	ClassicSlot cell(int col,int row,int x,int width)
	{
		auto *obj=(Object *)NewObject(frameTextClass->mcc_Class,NULL,NoFrame,InnerSpacing(0,0),
			MUIA_UserData,SynthCell+6*col+row,MUIA_Font,(ULONG)font,
			MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,
			MUIA_Text_SetMin,FALSE,MUIA_Text_SetVMax,FALSE,MUIA_Text_PreParse,(ULONG)"\33c",
			MUIA_Background,row==2?MUII_SHINE:MUII_BACKGROUND,TAG_DONE);
		cells[col][row]=bindControl(obj,col<2 ? SynthRow : SynthColumn);
		return {obj,WORD(x+2),WORD(147+8*row),WORD(width-4),8};
	}
	ClassicSlot column(int c,WORD x,WORD w)
	{
		return {columns[c].make(x+2,147,w-4,48,{
			cell(c,0,x,w),cell(c,1,x,w),cell(c,2,x,w),
			cell(c,3,x,w),cell(c,4,x,w),cell(c,5,x,w)
		},Recessed),x,146,w,50};
	}
	Object *area(int side)
	{
		graph[side]=bindControl((Object *)NewObject(areaClass->mcc_Class,NULL,
			MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,
			MUIA_FixHeight,64,MUIA_FillArea,FALSE,TAG_DONE),side?WaveDrawRight:WaveDraw);
		return graph[side];
	}
	void setLabel(int id,const char *label) override
	{
		if (id>=SynthCell) textField(cells[(id-SynthCell)/6][(id-SynthCell)%6],label);
		else if (id>=WaveHex) textField(values[id-WaveHex],label);
		else if (id==WaveIndex || id==WaveLength)
			quiet(control(id),MUIA_String_Contents,(ULONG)label);
		else textField(control(id),label);
	}
	void select(int id,bool on) override
	{
		highlight(control(id),on);
	}
	void setValue(int,int,int) override {}
	Object *gadget(const TrackerUI::Item &r)
	{
		using U=TrackerUI;
		const Action a=Action(r.id);
		switch (r.kind) {
		case U::Waveform: return framed(a==WaveDraw ? left : area(1),Recessed);
		case U::List: return column((a-SynthCell)/6,r.x,r.width).object;
		case U::Label:
			if (a==None) return label(r.text);
			return framed(values[a-WaveHex]=field("",0,false),Recessed);
		case U::Entry: {
			const bool sign=a==WaveStretch || a==WaveVolume;
			const int i=a==WaveIndex ? 0 : a==WaveLength ? 1 : a==WaveStretch ? 2 : 3;
			Object *field=control(a)=numeric(a,sign);
			return entries[i].make(r.x+2,r.y+1,r.width-4,r.height-2,
				{{field,WORD(r.x+(sign?3:6)),WORD(r.y+(sign?1:2)),WORD(sign?32:24),8}},
				sign ? Raised : Recessed);
		}
		case U::Button:
			if (r.style&U::ArrowMask)
				return arrow(a,(r.style&U::ArrowMask)==U::Up ? MUII_ArrowUp : MUII_ArrowDown,r.width);
			return control(a)=r.style&U::Compact ? key(a,r.text,0,0,&panelKeyFont) : key(a,r.text);
		default: return nullptr;
		}
	}
public:
	Object *graph[2];
	void remap()
	{
		for (unsigned i=0;i<edgeCount;++i)
			SetAttrs(edges[i].object,MUIA_Background,(ULONG)ui.backgrounds[edges[i].color],TAG_DONE);
	}
	Object *body()
	{
		edgeCount=0;
		struct Empty : TrackerUI {
			std::vector<ClassicSlot> children;
			void create(const Item &item) override
			{
				auto *control=item.kind==Label ? field(item.text,0,false,false,&panelKeyFont) : key(Action(item.id),item.text);
				children.push_back({control,WORD(item.x),WORD(item.y),WORD(item.width),WORD(item.height)});
			}
			void endPanel() override {}
		} choice;
		buildMEDSynthEmpty(choice);
		auto *empty=emptyPanel.makeGroup(14,79,256,64,choice.children,Flat);
		// Only the live controls need a program. Keep the shared editor
		// and conversion buttons usable for sample instruments.
		firstBinding=ui.count;
		unavailable=false;
		left=group(Pages,{area(0),empty,label("HYBRID PCM"),label("NEEDS 2-128 BYTE LOOP")},256,64);
		struct Banks : TrackerUI {
			LiveSynthPanel &page;
			std::vector<ClassicSlot> top,bottom;
			explicit Banks(LiveSynthPanel &page):page(page) {}
			void create(const Item &r) override
			{
				auto &slots=r.y<144 ? top : bottom;
				slots.push_back({page.gadget(r),WORD(r.x),WORD(r.y),WORD(r.width),WORD(r.height)});
			}
			void endPanel() override {}
		} banks(*this);
		banks.top={{edge(White),1,77,639,1},{edge(Shadow),0,77,1,1},
		           {edge(Shadow),0,78,2,66},{edge(White),638,78,2,66}};
		banks.bottom={{edge(Shadow),0,144,2,52},{edge(White),638,144,2,52},
		              {edge(Shadow),0,196,69,1},{edge(Shadow),310,196,329,1},{edge(White),639,196,1,1}};
		buildMEDSynthLayout(banks);
		auto *waves=upper.makeGroup(0,77,640,67,banks.top,Flat);
		auto *buttons=lower.makeGroup(0,144,640,53,banks.bottom,Flat);
		lastBinding=ui.count;
		return group(Vertical,{waves,buttons},640,120);
	}
	bool editing(ULONG active)
	{
		return active && (active==(ULONG)control(WaveIndex) || active==(ULONG)control(WaveLength) ||
			active==(ULONG)control(WaveStretch) || active==(ULONG)control(WaveVolume));
	}
	Action handle(Action a)
	{
		auto *w=nativeWindow();
		if (a==SynthColumn || a==SynthRow) {
			for (int c=0;c<4;++c) {
				auto *obj=cells[c][0];
				int x=w->MouseX-WORD(value(obj,MUIA_LeftEdge));
				int y=w->MouseY-WORD(value(obj,MUIA_TopEdge));
				if (x<0 || x>=int(value(obj,MUIA_Width)) || y<0 || y>=48) continue;
				return SynthView::cell(c*6+y/8,input);
			}
			return None;
		}
		if (a==WaveIndex || a==WaveLength || a==WaveStretch || a==WaveVolume) {
			auto *field=control(a);
			const char *str=(const char *)value(field,MUIA_String_Contents);
			const bool valid=SynthView::numeric(str,input);
			if (a==WaveIndex) {
				if (ui.last.live.index) quiet(field,MUIA_String_Integer,ui.last.live.index);
				else quiet(field,MUIA_String_Contents,(ULONG)"0");
			}
			else if (a==WaveLength) quiet(field,MUIA_String_Integer,ui.last.live.waves[0].size);
			SetAttrs(window,MUIA_Window_ActiveObject,MUIV_Window_ActiveObject_None,TAG_DONE);
			if (!valid) return None;
		}
		if (a==WaveDraw || a==WaveDrawRight) {
			auto *obj=graph[a==WaveDrawRight];
			int x=w->MouseX-WORD(value(obj,MUIA_LeftEdge));
			int y=w->MouseY-WORD(value(obj,MUIA_TopEdge));
			if (x<0 || x>=256 || y<0 || y>=64) return None;
			input=(x/2)+(y<<8);
		}
		return a;
	}
	void update(const View &v,const View &old,bool all)
	{
		auto &s=v.live;
		if (!all && v.ins==old.ins && !memcmp(&s,&old.live,sizeof(s))) return;
		if (unavailable!=(!s.count)) {
			unavailable=!s.count;
			for (unsigned i=firstBinding;i<lastBinding;++i)
				if (ui.bindings[i].action!=None)
					SetAttrs(ui.bindings[i].object,MUIA_Disabled,unavailable,TAG_DONE);
		}
		const int page=!s.count ? 1 : s.waves[0].size ? 0 : s.hybrid && !s.index ? 2 : 3;
		SetAttrs(left,MUIA_Group_ActivePage,page,TAG_DONE);
		s.update(*this);
		if (all || s.count!=old.live.count || s.field!=old.live.field || s.column!=old.live.column)
			for (int c=0;c<2;++c) if (s.column==c || old.live.column==c)
				for (int i=1;i<=3;++i) MUI_Redraw(cells[2+c][i],MADF_DRAWOBJECT);
		for (int c=0;c<2;++c) {
			if ((c || s.waves[0].size) && (v.ins!=old.ins || s.count!=old.live.count || s.right!=old.live.right ||
			    s.start!=old.live.start || s.end!=old.live.end ||
			    memcmp(&s.waves[c],&old.live.waves[c],sizeof(MEDWave))))
				MUI_Redraw(graph[c],MADF_DRAWOBJECT);
		}
	}
	void paint(RastPort &screen,const SynthView &s,int side)
	{
		auto *obj=graph[side];
		const int x=WORD(value(obj,MUIA_LeftEdge)),y=WORD(value(obj,MUIA_TopEdge));
		if (!patternBitmap) return;
		RastPort rp;
		InitRastPort(&rp);
		rp.BitMap=patternBitmap;
		// The pattern and synth pages are mutually exclusive. Share their
		// chip-memory mask and composite each signal off screen before one blit.
		static_assert(ClassicTrace::Bytes*ClassicMeters::Channels>=64*32,"wave mask");
		if (!traceMasks) return;
		WaitBlit();
		UBYTE *mask=traceMasks;
		memset(mask,0,64*32);
		auto point=[&](int i,int j) { mask[32*j+i/4]|=0xc0>>((i&3)*2); };
		SynthView::grid(side,point);
		SetAPen(&rp,pen(Ink));
		SetBPen(&rp,pen(Paper));
		SetDrMd(&rp,JAM2);
		BltTemplate(mask,0,32,&rp,0,0,256,64);
		auto &w=s.waves[side];
		if ((s.count || side) && w.size) {
			// Hunk 18+$e8e XORs the third plane at y=110-(v>>2).
			// Workbench shares its pens so use its contrasting pair.
			WaitBlit();
			memset(mask,0,64*32);
			for (int i=0;i<w.size;++i) point(i,31-(w.points[i]>>2));
			SetDrMd(&rp,COMPLEMENT);
			SetWriteMask(&rp,windowed ? pen(Paper)^pen(Ink) : twoPlanes ? 2 : 4);
			BltTemplate(mask,0,32,&rp,0,0,256,64);
			if (w.size<128) {
				SetWriteMask(&rp,windowed ? pen(Paper)^pen(Shadow) : 1);
				Move(&rp,2*w.size,0);
				Draw(&rp,2*w.size,63);
			}
			if (s.count && side==int(s.right) && (s.start || s.end<w.size-1)) {
				SetWriteMask(&rp,pen(Paper)^pen(White));
				RectFill(&rp,2*s.start,0,2*s.end+1,63);
			}
		}
		BltBitMapRastPort(patternBitmap,0,0,&screen,x,y,256,64,0xc0);
	}
} livePanel;
