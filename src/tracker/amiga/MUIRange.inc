// The sixteen switches belong to the editing mask, independently of mute.
class RangePanel : private TrackerUIUpdates
{
	ClassicPanel<56> panel;
	ClassicPanel<2> chordBox;
	ClassicPanel<1> entryBox[2];
	Object *tracks[16], *ends[4], *entries[2], *chord, *reset;
	TextFont letters,labels;
	WORD letterWidths[96];

	void prepareLabels()
	{
		labels=panelFont;
		labels.tf_CharData=panelNumbers.tf_CharData;
		letters=labels;
		for (int i=0;i<96;++i) letterWidths[i]=ClassicGlyphs::spacedAdvance(i+32);
		letters.tf_CharSpace=letterWidths;
	}

	Object *track(int i)
	{
		char label[]={"0123456789ABCDEF"[i],0};
		tracks[i]=key(Action(RangeTrack0+i),label,0,0,&wide);
		return tracks[i];
	}

	Object *entry(int i,const TrackerUI::Item &item)
	{
		const MEDNumberField f(item);
		Object *obj=MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,f.digits+1,MUIA_String_Accept,(ULONG)"0123456789",MUIA_CycleChain,TRUE,TAG_DONE);
		entries[i]=bindControl(obj,i?EchoMinimum:EchoDistance,MUIA_String_Acknowledge,MUIV_EveryTime);
		WORD left=item.x+f.left;
		return entryBox[i].make(left,item.y+1,f.width,item.height-2,{{obj,left,WORD(item.y+f.top),WORD(f.width),8}},Recessed);
	}

	Object *chordSwitch(const TrackerUI::Item &bounds)
	{
		return nativeMEDPage(chordBox,ChordPanel,[&](const TrackerUI::Item &item)->Object * {
			if (item.id==ChordReset) return reset=key(ChordReset,item.text,0,0,&panelKeyFont);
			return chord=bindControl(MUI_NewObject(MUIC_Text,NoFrame,InnerSpacing(0,0),
				MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_Background,MUII_ButtonBack,
				MUIA_Font,(ULONG)font,MUIA_Text_PreParse,(ULONG)"\33c",
				MUIA_Text_Contents,(ULONG)item.text,MUIA_CycleChain,TRUE,TAG_DONE),ChordMode);
		},&bounds);
	}

	Object *endpoint(int i) { return framed(ends[i]=field("",0,false,false,font),Recessed); }

public:
	Object *make()
	{
		prepareLabels();
		return nativeMEDPage(panel,RangePage,[&](const TrackerUI::Item &item)->Object * {
			const auto action=Action(item.id);
			if (action==None) return field(item.text,0,false,true,
				item.style&TrackerUI::SpacedCaption ? &letters : item.style&TrackerUI::Caption ? &labels : &panelKeyFont);
			if (action>=RangeTrack0 && action<RangeTrack0+16) return track(action-RangeTrack0);
			switch (action) {
			case ChordPanel: return chordSwitch(item);
			case EchoDistance: return entry(0,item);
			case EchoMinimum: return entry(1,item);
			case RangeEndpoint0: return endpoint(0);
			case RangeEndpoint1: return endpoint(1);
			case RangeEndpoint2: return endpoint(2);
			case RangeEndpoint3: return endpoint(3);
			default: return key(action,item.text,0,0,item.style&TrackerUI::NarrowFigures ? &panelNumbers :
			                    item.style&TrackerUI::SpacedCaption ? &letters : &panelKeyFont);
			}
		});
	}

	bool editing(ULONG active) const
	{
		return ui.page==RangePage-PlayPage && (active==(ULONG)entries[0] || active==(ULONG)entries[1]);
	}

	Action acknowledge(Action action)
	{
		int i=action==EchoMinimum;
		int n=atoi((const char *)value(entries[i],MUIA_String_Contents));
		input=MEDRangeView::echoValue(action,n);
		quiet(entries[i],MUIA_String_Integer,input);
		return action;
	}

	void update(const View &v,const View &old,bool all)
	{
		v.range.update(*this,all ? nullptr : &old.range);
	}

private:
	void setButtonText(int id,const char *label) override
	{
		SetAttrs(tracks[id-RangeTrack0],MUIA_Font,(ULONG)(label[1]?font:&wide),
		         MUIA_Text_Contents,(ULONG)label,TAG_DONE);
	}
	void setLabel(int id,const char *label) override { textField(ends[id-RangeEndpoint0],label); }
	void select(int id,bool on) override
	{
		highlight(id==ChordMode ? chord : id==ChordReset ? reset : tracks[id-RangeTrack0],on);
	}
	void setValue(int id,int n,int) override
	{
		quiet(entries[id==EchoMinimum],MUIA_String_Integer,n);
	}
};
static RangePanel rangePanel;
