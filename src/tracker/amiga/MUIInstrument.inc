// Native INSTR page. Each nested bevel has its own layout origin, so the
// eight-pixel string gadgets keep their baseline even inside an inset.
class InstrumentPanel
{
	Object *fields[SampleDecay-InstrumentName+1];
	Object *number, *size, *level, *sliderLevel, *types[3];
	ClassicPanel<32> panel;
	ClassicPanel<4> pitch, fine;
	ClassicPanel<1> boxes[SampleDecay-InstrumentName+1];

	Object *entry(Action a,WORD x,WORD y,WORD width,Relief relief=Raised)
	{
		const bool name=a==InstrumentName;
		const bool sign=a==SamplePitch || a==SampleFine;
		const int i=a-InstrumentName;
		const char *digits=sign ? "-0123456789" : "0123456789";
		Object *obj=MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,name ? ModuleEditor::MAX_INSTEXT+1 : 11,
			name ? TAG_IGNORE : MUIA_String_Accept,(ULONG)digits,MUIA_CycleChain,TRUE,TAG_DONE);
		fields[i]=bindControl(obj,a,MUIA_String_Acknowledge,MUIV_EveryTime);
		// The name has no extra top margin. All numeric gadgets have one.
		return boxes[i].make(x,y-(name?0:1),width,name?8:9,{{obj,x,y,width,8}},relief);
	}

	static Object *caption(const char *label)
	{
		return field(label,0,false,false,&captionFont);
	}

	static Object *step(Action a,int image,int width)
	{
		return bindControl(arrowButton(image,width),a,MUIA_Timer,MUIV_EveryTime);
	}

public:
	Object *make()
	{
		Object *transpose=pitch.make(160,29,80,20,{
			{caption("TRANSPOSE"),160,29,80,7},
			{entry(SamplePitch,166,38,32,Recessed),164,36,36,11},
			{key(PitchDown,"-"),200,36,18,11},{key(PitchUp,"+"),218,36,18,11}
		},Raised);
		Object *tune=fine.make(244,29,72,20,{
			{caption("FINETUNE"),244,29,72,7},
			{entry(SampleFine,250,38,24,Recessed),248,36,28,11},
			{key(FineDown,"-"),276,36,18,11},{key(FineUp,"+"),294,36,18,11}
		},Raised);
		return nativeMEDPage(panel,InstrumentPage,[&](const TrackerUI::Item &item)->Object * {
			const auto action=Action(item.id);
			if (action==None) return caption(item.text);
			switch (action) {
			case InstrumentNumber: return framed(number=field("",0,false),RaisedNumber);
			case InstrumentName: return entry(InstrumentName,34,19,276);
			case InstrumentMidi: return key(action,item.text);
			case FirstInstrument: return key(action,item.text);
			case PrevInstrument: return step(PrevInstrument,MUII_ArrowLeft,31);
			case NextInstrument: return step(NextInstrument,MUII_ArrowRight,31);
			case LastInstrument: return key(action,item.text);
			case LastUsedInstrument: return key(action,item.text);
			case LoadInstrument: return key(action,item.text);
			case PitchGroup: return transpose;
			case FineGroup: return tune;
			case SampleHold: return entry(SampleHold,346,30,24,Recessed);
			case SampleDecay: return entry(SampleDecay,346,41,24,Recessed);
			case InstrumentLength: return framed(size=field("",0,false),Raised);
			case LoopStart: return entry(LoopStart,406,30,48);
			case LoopLength: return entry(LoopLength,406,41,48);
			case Samples: return types[0]=key(action,item.text,0,0,&captionFont);
			case MEDSynth: return types[1]=key(action,item.text,0,0,&small);
			case MEDHybrid: return types[2]=key(action,item.text,0,0,&captionFont);
			case LevelValue: return framed(level=field("",0,false),Raised);
			case SampleLevel: return sliderLevel=slider(action,item.range->min,item.range->max,item.range->initial,item.text);
			case LevelDown: return step(LevelDown,MUII_ArrowLeft,18);
			case LevelUp: return step(LevelUp,MUII_ArrowRight,18);
			default: return key(action,item.text,0,0,&small);
			}
		});
	}

	bool editing(ULONG active) const
	{
		if (ui.page!=InstrumentPage-PlayPage) return false;
		for (auto *obj:fields) if (active==(ULONG)obj) return true;
		return false;
	}

	const char *name() const { return (const char *)value(fields[0],MUIA_String_Contents); }

	Action handle(Action a)
	{
		if (a>InstrumentName && a<=SampleDecay) {
			const char *text=(const char *)value(fields[a-InstrumentName],MUIA_String_Contents);
			char *end;
			long n=strtol(text,&end,10);
			if (text==end || *end || n< -128 || n>0x3fffffff) return None;
			input=int(n);
		} else if (a==SampleLevel) input=value(sliderLevel,MUIA_Numeric_Value);
		else if (a==PitchDown || a==PitchUp) input=shiftClick ? 12 : 1;
		return a;
	}

	void update(const View &v,const View &old,bool all)
	{
		const auto &s=v.details;
		const auto &last=old.details;
		char buf[24];
		if (all || v.ins!=old.ins) {
			buf[0]=ClassicGrid::instrumentDigit(v.ins>>5);
			buf[1]=ClassicGrid::instrumentDigit(v.ins);
			buf[2]=0;
			textField(number,buf);
		}
		if (all || strcmp(v.instrument,old.instrument))
			quiet(fields[0],MUIA_String_Contents,(ULONG)v.instrument);
		if (all || s.length!=last.length) {
			if (s.length>999999) snprintf(buf,sizeof(buf),"%5uK",s.length/1024);
			else if (s.length) snprintf(buf,sizeof(buf),"%6u",s.length);
			else strcpy(buf,"     -");
			textField(size,buf);
		}
		auto set=[&](Action a,int n,int before) {
			if (!all && n==before) return;
			snprintf(buf,sizeof(buf),"%d",n);
			quiet(fields[a-InstrumentName],MUIA_String_Contents,(ULONG)buf);
		};
		set(LoopStart,s.start,last.start);
		set(LoopLength,s.repeat,last.repeat);
		set(SamplePitch,s.pitch,last.pitch);
		set(SampleFine,s.fine,last.fine);
		set(SampleHold,s.hold,last.hold);
		set(SampleDecay,s.decay,last.decay);
		if (all || s.kind!=last.kind)
			for (int i=0;i<3;++i) highlight(types[i],i==s.kind);
		if (all || s.level!=last.level) {
			snprintf(buf,sizeof(buf),"%02d/%02X",s.level,s.level);
			textField(level,buf);
			quiet(sliderLevel,MUIA_Numeric_Value,s.level);
		}
	}
} instrumentPanel;
