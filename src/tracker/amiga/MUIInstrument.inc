// Native INSTR page. Each nested bevel has its own layout origin, so the
// eight-pixel string gadgets keep their baseline even inside an inset.
class InstrumentPanel : private TrackerUIUpdates, private TrackerUIEntries
{
	Object *fields[SampleDecay-InstrumentName+1];
	Object *number, *size, *level, *sliderLevel, *types[3];
	ClassicPanel<32> panel;
	ClassicPanel<4> pitch, fine;
	ClassicPanel<1> boxes[SampleDecay-InstrumentName+1];

	Object *entry(const TrackerUI::Item &item)
	{
		const auto a=Action(item.id);
		const MEDNumberField bounds(item);
		const WORD x=item.x+bounds.left,y=item.y+bounds.top,width=bounds.width;
		const Relief relief=item.style&TrackerUI::InsetFrame ? Recessed : Raised;
		const bool name=a==InstrumentName;
		const bool sign=a==SamplePitch || a==SampleFine;
		const int i=a-InstrumentName;
		const char *digits=sign ? "-0123456789" : "0123456789";
		Object *obj=MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,name ? MEDInstrumentView::NameLength+1 : bounds.digits+1,
			name ? TAG_IGNORE : MUIA_String_Accept,(ULONG)digits,MUIA_CycleChain,TRUE,TAG_DONE);
		fields[i]=bindControl(obj,a,MUIA_String_Acknowledge,MUIV_EveryTime);
		// The name has no extra top margin. All numeric gadgets have one.
		return boxes[i].make(x,y-(name?0:1),width,name?8:9,{{obj,x,y,width,8}},relief);
	}

	Object *control(const TrackerUI::Item &item)
	{
		using U=TrackerUI;
		const auto action=Action(item.id);
		auto *face=item.style&U::Caption ? &captionFont : item.style&U::Compact ? &small : font;
		if (item.kind==U::Entry) return entry(item);
		if (item.kind==U::Panel) {
			return nativeMEDPage(action==PitchGroup ? pitch : fine,action,
				[&](const U::Item &part) { return control(part); },&item);
		}
		switch (action) {
		case None: return field(item.text,0,false,false,face);
		case InstrumentNumber: return framed(number=field("",0,false),RaisedNumber);
		case InstrumentLength: return framed(size=field("",0,false),Raised);
		case LevelValue: return framed(level=field("",0,false),Raised);
		case SampleLevel: return sliderLevel=slider(action,item.range->min,item.range->max,item.range->initial,item.text);
		default: break;
		}
		if (item.style&U::ArrowMask) {
			const auto arrow=(item.style&U::ArrowMask)==U::Left ? MUII_ArrowLeft : MUII_ArrowRight;
			return bindControl(arrowButton(arrow,item.width),action,MUIA_Timer,MUIV_EveryTime);
		}
		auto *obj=key(action,item.text,0,0,face,MEDInstrumentView::repeats(action));
		if (action==Samples || action==MEDSynth || action==MEDHybrid)
			types[action==Samples ? 0 : action==MEDSynth ? 1 : 2]=obj;
		return obj;
	}

public:
	Object *make()
	{
		return nativeMEDPage(panel,InstrumentPage,[&](const TrackerUI::Item &item) { return control(item); });
	}

	bool editing(ULONG active) const
	{
		if (!ui.shows(InstrumentPage)) return false;
		for (auto *obj:fields) if (active==(ULONG)obj) return true;
		return false;
	}

	const char *name() const { return (const char *)value(fields[0],MUIA_String_Contents); }

	Action handle(Action a)
	{
		// MUI 3.8 can leave the acknowledged string active after Return.
		// Hand subsequent raw keys back to the editor, even for invalid input.
		if (a>=InstrumentName && a<=SampleDecay)
			SetAttrs(window,MUIA_Window_ActiveObject,MUIV_Window_ActiveObject_None,TAG_DONE);
		if (a>InstrumentName && a<=SampleDecay) {
			const char *text=(const char *)value(fields[a-InstrumentName],MUIA_String_Contents);
			char *end;
			long n=strtol(text,&end,10);
			if (text==end || *end || n< -128 || n>0x3fffffff) return None;
			input=int(n);
		} else if (a==SampleLevel) input=value(sliderLevel,MUIA_Numeric_Value);
		else if (a==PitchDown || a==PitchUp) input=MEDInstrumentView::pitchStep(shiftClick);
		return a;
	}

	void update(const View &v,const View &old,bool all)
	{
		const MEDInstrumentView current={v.ins,v.instrument,v.details};
		const MEDInstrumentView last={old.ins,old.instrument,old.details};
		current.update(*this,all ? nullptr : &last);
		ui.focusInstrumentEntry(*this);
	}

private:
	void focusEntry(int id) override
	{
		SetAttrs(window,MUIA_Window_ActiveObject,(ULONG)fields[id-InstrumentName],TAG_DONE);
	}
	void setLabel(int id,const char *label) override
	{
		if (id>=InstrumentName && id<=SampleDecay) {
			auto *field=fields[id-InstrumentName];
			if (value(window,MUIA_Window_ActiveObject)!=(ULONG)field)
				quiet(field,MUIA_String_Contents,(ULONG)label);
		} else textField(id==InstrumentNumber ? number : id==InstrumentLength ? size : level,label);
	}
	void select(int id,bool on) override
	{
		highlight(types[id==Samples ? 0 : id==MEDSynth ? 1 : 2],on);
	}
	void setValue(int,int value,int) override { quiet(sliderLevel,MUIA_Numeric_Value,value); }
} instrumentPanel;
