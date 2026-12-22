// TRANS uses independent selectors for the pattern scope and instrument filter.
// The signed playback setting belongs to the song, outside both selectors.
class TransposePanel : private TrackerUIUpdates
{
	ClassicPanel<33> panel;
	ClassicPanel<1> textBox;
	Object *scope[5], *filter[2], *notes[2], *instr[2], *amountSlider, *number, *text;
	TextFont symbols,letters,compact;
	WORD spacing[96],compactSpacing[96];
	ULONG locations[96];
	UWORD bits[7][96];
	WORD advances[96];

	void prepareSymbols()
	{
		using namespace ClassicGlyphs::Transpose;
		letters=panelFont;
		compact=panelKeyFont;
		letters.tf_CharSpace=spacing;
		compact.tf_CharSpace=compactSpacing;
		symbols=panelFont;
		symbols.tf_YSize=7;
		symbols.tf_Baseline=5;
		symbols.tf_CharData=bits;
		symbols.tf_CharLoc=locations;
		symbols.tf_CharSpace=advances;
		symbols.tf_Modulo=sizeof(bits[0]);
		letters.tf_CharData=bits[1];
		for (int i=0;i<96;++i) {
			const char c=i+32;
			spacing[i]=advance(Letters,c);
			compactSpacing[i]=advance(Compact,c);
			locations[i]=(ULONG(i*16)<<16)|width(Symbols,c);
			advances[i]=advance(Symbols,c);
			for (int y=0;y<7;++y) bits[y][i]=row(Symbols,c,y);
		}
	}

	Object *instrument(int index)
	{
		Object *obj=instr[index]=key(index?TargetInstrument:SourceInstrument,"00",0,0,font);
		if (obj) SetAttrs(obj,MUIA_UserData,Recessed,TAG_DONE);
		return obj;
	}

	Object *caption(const char *text) { return field(text,0,false,true,&letters); }

public:
	Object *make()
	{
		prepareSymbols();
		text=bindControl(MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,MEDTransposeView::AnnotationLength+1,MUIA_CycleChain,TRUE,TAG_DONE),SetAnnotation,MUIA_String_Acknowledge,MUIV_EveryTime);
		return nativeMEDPage(panel,TransposePage,[&](const TrackerUI::Item &item)->Object * {
			const auto action=Action(item.id);
			if (action==None) return caption(item.text);
			if (action>=AffectSong && action<=AffectRange)
				return scope[action-AffectSong]=key(action,item.text,0,0,item.style&TrackerUI::Compact ? &compact : &letters);
			switch (action) {
			case AffectAll: case AffectCurrent: return filter[action-AffectAll]=key(action,item.text,0,0,&letters);
			case SourceNote: case TargetNote: return notes[action==TargetNote]=key(action,item.text,0,0,font);
			case SourceInstrument: case TargetInstrument: return instrument(action==TargetInstrument);
			case DeleteInstrumentNotes: return key(action,item.text,0,0,&letters);
			case SetPlayTranspose: return amountSlider=slider(action,item.range->min,item.range->max,item.range->initial,item.text);
			case TransposeValue: return framed(number=field("",0,false,false,font),Recessed);
			case SetAnnotation: {
				const WORD left=item.x+2,top=item.y+1,w=item.width-4;
				return textBox.make(left,top,w,item.height-2,{{text,left,WORD(top+1),w,8}},Recessed);
			}
			default: return key(action,item.text,0,0,&symbols,action==PlayTransposeDown || action==PlayTransposeUp);
			}
		});
	}

	int amount() const { return (LONG)value(amountSlider,MUIA_Numeric_Value); }
	const char *annotation() const { return (const char *)value(text,MUIA_String_Contents); }
	bool editing(ULONG active) const { return ui.page==TransposePage-PlayPage && active==(ULONG)text; }

	void update(const View &v,const View &old,bool all)
	{
		v.trans.update(*this,all ? nullptr : &old.trans);
	}

private:
	void select(int id,bool on) override
	{
		highlight(id<=AffectRange ? scope[id-AffectSong] : id<=AffectCurrent ? filter[id-AffectAll] :
		          notes[id==TargetNote],on);
	}
	void setButtonText(int id,const char *label) override
	{
		textField(id==SourceNote || id==TargetNote ? notes[id==TargetNote] : instr[id==TargetInstrument],label);
	}
	void setLabel(int id,const char *label) override
	{
		if (id==SetAnnotation) quiet(text,MUIA_String_Contents,(ULONG)label);
		else textField(number,label);
	}
	void setValue(int,int amount,int) override { quiet(amountSlider,MUIA_Numeric_Value,amount); }
};

static TransposePanel transposePanel;
