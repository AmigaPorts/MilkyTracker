// The two signal areas are the only graphics on this page. The command
// columns, including the selectable rows, are native MUI text objects.
class LiveSynthPanel
{
	ClassicPanel<16> upper;
	ClassicPanel<80> lower;
	ClassicPanel<6> columns[4];
	ClassicPanel<1> entries[4];
	Object *cells[4][6],*speed[2],*index,*hex,*last,*length,*stretch,*volume,*start,*end;
	Object *edit[2],*pixel,*line,*blend,*left;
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
	ClassicSlot button(Action a,const char *name,WORD x,WORD y,WORD w,WORD h=11)
	{
		return {key(a,name,0,0,&panelKeyFont),x,y,w,h};
	}
	Object *numeric(Action a,bool sign=false)
	{
		return bindControl(MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,sign?5:4,MUIA_String_Accept,(ULONG)(sign?"-0123456789":"0123456789"),
			MUIA_CycleChain,TRUE,TAG_DONE),a,MUIA_String_Acknowledge,MUIV_EveryTime);
	}
	ClassicSlot cell(int col,int row,int x,int width)
	{
		auto *obj=MUI_NewObject(MUIC_Text,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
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
	static void number(Object *obj,int n,const char *format="%d")
	{
		char s[12]={};
		if (n>=0) snprintf(s,sizeof s,format,n);
		textField(obj,s);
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
		auto *empty=group(Vertical,{label("NO LIVE MED PROGRAM"),key(SynthEditor,"MILKYSYNTH / MED"),
			group(Horizontal,{key(MEDSynth,"SYNTH"),key(MEDHybrid,"HYBRID")})});
		// Only the live controls need a program. Keep the shared editor
		// and conversion buttons usable for sample instruments.
		firstBinding=ui.count;
		unavailable=false;
		left=group(Pages,{area(0),empty,label("HYBRID PCM"),label("WAVE EXCEEDS 128 BYTES")},256,64);
		index=numeric(WaveIndex);
		length=numeric(WaveLength);
		stretch=numeric(WaveStretch,true);
		volume=numeric(WaveVolume,true);
		// In the Workbench scroll group MUI 3.8 clips the combined page.
		// Keep the waveform bank and controls in separate layout hooks.
		Object *waves=upper.make(0,77,640,67,{
			{edge(White),1,77,639,1},{edge(Shadow),0,77,1,1},
			{edge(Shadow),0,78,2,66},{edge(White),638,78,2,66},
			{framed(left,Recessed),12,78,260,66},{framed(area(1),Recessed),370,78,260,66},
			button(WaveCopyLeft,"<COPY",272,78,49),button(WaveCopyRight,"COPY>",321,78,49),
			button(WaveExchange,"<EXCHANGE>",272,89,98),
			button(WaveMix,"<MIX",272,100,48),button(WaveAdd,"<ADD",320,100,50),
			{edit[0]=key(WaveEditLeft,"<EDIT",0,0,&panelKeyFont),272,111,48,11},
			{edit[1]=key(WaveEditRight,"EDIT>",0,0,&panelKeyFont),320,111,50,11},
			button(WaveUndo,"UNDO",272,122,98),button(WaveAll,"RANGE ALL",272,133,98),
		});
		Object *controls=lower.make(0,144,640,53,{
			{edge(Shadow),0,144,2,52},{edge(White),638,144,2,52},
			{edge(Shadow),0,196,69,1},{edge(Shadow),310,196,329,1},
			{edge(White),639,196,1,1},
			{label("WF:"),10,147,21,5},{entries[0].make(33,145,28,9,{{index,37,146,24,8}},Recessed),31,144,32,11},
			{framed(hex=field("",0,false),Recessed),63,144,24,11},
			button(WavePrev,"-",87,144,20),button(WaveNext,"+",107,144,20),
			{label("/"),127,146,12,7},{framed(last=field("",0,false),Recessed),139,144,28,11},
			{label("LEN:"),167,147,31,5},{entries[1].make(200,145,28,9,{{length,204,146,24,8}},Recessed),198,144,32,11},
			button(WaveShorter,"-",230,144,20),button(WaveLonger,"+",250,144,20),
			{pixel=key(WavePixel,"PIXEL",0,0,&panelKeyFont),272,144,44,11},
			{line=key(WaveLine,"LINE",0,0,&panelKeyFont),316,144,38,11},
			{blend=key(WaveBlend,"MIX",0,0,&panelKeyFont),354,144,34,11},
			{label("ADD:"),8,158,30,5},{label("DEL:"),8,169,30,5},
			button(WaveInsert,"HERE",38,155,42),button(WaveAppend,"LAST",80,155,42),
			button(WaveDelete,"HERE",38,166,42),button(WaveDropLast,"LAST",80,166,42),
			{label("RNG:"),123,158,29,5},button(WaveCut,"CUT",152,155,32),
			button(WaveCopy,"COPY",184,155,40),button(WavePaste,"PASTE",224,155,46),
			button(WaveClear,"CLR",270,155,30),button(WaveDouble,"DBL",300,155,30),
			button(WaveReverse,"REV",330,155,30),button(WaveRotateLeft,"<",360,155,14),
			button(WaveRotateRight,">",374,155,14),{label("TRANSFORM:"),123,169,71,5},
			button(WaveMark,"START",194,166,50),button(WaveTransform,"DO!!",244,166,56),
			{label("STRETCH:"),9,180,60,5},{label("VOL.CHG.:"),7,190,62,5},
			{entries[2].make(71,178,35,8,{{stretch,72,178,32,8}},Raised),69,177,39,10},
			{entries[3].make(71,188,35,8,{{volume,72,188,32,8}},Raised),69,187,39,10},
			button(WaveFirst,"<",108,177,14,20),button(WaveMiddle,"+",122,177,14,20),button(WaveLast,">",136,177,14,20),
			button(WaveSine,"SIN",150,177,40,10),button(WaveDown,"RMP-",190,177,40,10),
			button(WaveTriangle,"TRI",150,187,40,10),button(WaveUp,"RMP+",190,187,40,10),
			button(WaveSquare,"SQR",230,177,40,10),button(WaveNoise,"NOIS",270,177,40,10),
			button(WaveZero,"CLR",230,187,40,10),button(WaveReset,"ALL",270,187,40,10),
			{label("SPEED:"),330,168,45,5},{label("VOL"),316,177,30,5},{label("WF"),316,188,30,5},
			{speed[0]=key(SynthVolSpeed,""),346,174,20,11},{speed[1]=key(SynthWaveSpeed,""),346,185,20,11},
			{arrow(SynthFaster,MUII_ArrowUp,20),366,174,20,11},{arrow(SynthSlower,MUII_ArrowDown,20),366,185,20,11},
			column(0,394,28),column(1,423,20),column(2,444,36),column(3,481,36),
			{arrow(SynthUp,MUII_ArrowUp,12),517,146,12,25},{arrow(SynthDown,MUII_ArrowDown,12),517,171,12,25},
			button(SynthInsert,"INS",530,146,32),button(SynthDelete,"DEL",562,146,32),
			button(SynthTransition,"G.TRN",594,146,36),{label("RANGE START"),536,161,90,5},
			{label("RANGE END"),536,179,76,5},
			{framed(start=field("",0,false),Recessed),539,167,32,11},
			{framed(end=field("",0,false),Recessed),539,185,32,11},
			button(WaveStartDown,"-",571,167,20),button(WaveStartUp,"+",591,167,20),
			button(WaveEndDown,"-",571,185,20),button(WaveEndUp,"+",591,185,20)
		});
		lastBinding=ui.count;
		return group(Vertical,{waves,controls},640,120);
	}
	bool editing(ULONG active) const
	{
		return active && (active==(ULONG)index || active==(ULONG)length ||
			active==(ULONG)stretch || active==(ULONG)volume);
	}
	Action shortcut(unsigned code,bool entry)
	{
		switch (code) {
		case 0x4c: return SynthUp;
		case 0x4d: return SynthDown;
		case 0x4e: return SynthRight;
		case 0x4f: return SynthLeft;
		}
		if (!entry) return None;
		if (code==0x44) return SynthInsert;
		if (code==0x46) return SynthDelete;
		int n=MEDKeys::digit(code);
		return n>=0 && n<16 ? Action(SynthDigit+n) : None;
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
				input=c<2 ? y/8-2 : (c-2)*6+y/8;
				return c<2 ? SynthRow : SynthColumn;
			}
			return None;
		}
		if (a==WaveIndex || a==WaveLength || a==WaveStretch || a==WaveVolume) {
			auto *field=a==WaveIndex ? index : a==WaveLength ? length : a==WaveStretch ? stretch : volume;
			const char *str=(const char *)value(field,MUIA_String_Contents);
			const bool valid=str && *str && (*str!='-' || str[1]) && !strchr(str+1,'-');
			input=valid ? atoi(str) : 0;
			if (a==WaveIndex) {
				if (ui.last.live.index) quiet(index,MUIA_String_Integer,ui.last.live.index);
				else quiet(index,MUIA_String_Contents,(ULONG)"0");
			}
			else if (a==WaveLength) quiet(length,MUIA_String_Integer,ui.last.live.waves[0].size);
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
		// MUI 3.8 treats a newly created empty string as integer zero.
		// Set the actual text so wave zero is visible on first entry.
		if (s.index) quiet(index,MUIA_String_Integer,s.index);
		else quiet(index,MUIA_String_Contents,(ULONG)(s.count?"0":""));
		number(hex,s.count?s.index:-1,"%02X");
		number(last,s.count-1,"%02d");
		if (s.waves[0].size) quiet(length,MUIA_String_Integer,s.waves[0].size);
		else quiet(length,MUIA_String_Contents,(ULONG)"");
		number(start,s.count?s.start:-1);
		number(end,s.count?s.end:-1);
		for (int c=0;c<2;++c) {
			auto &t=s.tables[c];
			number(speed[c],s.count?t.speed:-1,"%X");
			highlight(speed[c],s.count && s.speedTable==c);
			highlight(edit[c],s.count && int(s.right)==c);
			if ((c || s.waves[0].size) && (v.ins!=old.ins || s.count!=old.live.count || s.right!=old.live.right ||
			    s.start!=old.live.start || s.end!=old.live.end ||
			    memcmp(&s.waves[c],&old.live.waves[c],sizeof(MEDWave))))
				MUI_Redraw(graph[c],MADF_DRAWOBJECT);
		}
		highlight(pixel,!s.line);
		highlight(line,s.line);
		highlight(blend,s.blend);
		for (int i=0;i<6;++i) {
			int row=s.row+i-2;
			bool valid=s.count && row>=0 && row<128;
			number(cells[0][i],valid?row:-1,"%03d");
			number(cells[1][i],valid?row:-1,"%02X");
			for (int c=0;c<2;++c) {
				auto &t=s.tables[c];
				auto *obj=cells[2+c][i];
				if (valid && row<t.length) {
					auto *name=MEDTableEditor::mnemonic(c,t.bytes[row]);
					if (name) textField(obj,name);
					else number(obj,t.bytes[row],"%02X");
				} else textField(obj,"");
				if (i==2) highlight(obj,s.count && c==s.column);
			}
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
		for (int j=1;j<64;j+=2) {
			int tick=(j&3)==3 || j==29 ? 3 : 2;
			for (int i=0;i<tick;++i) { point(i,j); point(127-i,j); }
		}
		for (int j=side?3:11;j<64;j+=8) for (int i=7;i<127;i+=8) point(i,j);
		for (int i=7;i<=63;i=2*i+1) {
			point(i,62);
			point(i,63);
		}
		memset(mask+31*32,255,32);
		for (int i=1;i<128;i+=2) { point(i,29); point(i,30); }
		for (int i=3;i<128;i+=4) { point(i,32); point(i,33); }
		for (int i=3;i<128;i+=8) if (i<20 || i>106) point(i,34);
		SetAPen(&rp,pen(Ink));
		SetBPen(&rp,pen(Paper));
		SetDrMd(&rp,JAM2);
		BltTemplate(mask,0,32,&rp,0,0,256,64);
		auto &w=s.waves[side];
		if (s.count && w.size) {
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
			if (side==int(s.right) && (s.start || s.end<w.size-1)) {
				SetWriteMask(&rp,pen(Paper)^pen(White));
				RectFill(&rp,2*s.start,0,2*s.end+1,63);
			}
		}
		BltBitMapRastPort(patternBitmap,0,0,&screen,x,y,256,64,0xc0);
	}
} livePanel;
