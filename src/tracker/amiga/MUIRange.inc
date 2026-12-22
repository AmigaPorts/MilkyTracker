// The sixteen switches belong to the editing mask, independently of mute.
class RangePanel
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
		memcpy(letterWidths,panelFont.tf_CharSpace,sizeof(letterWidths));
		letterWidths['S'-32]=8;
		letterWidths[0]=6;
		letters.tf_CharSpace=letterWidths;
	}

	Object *track(int i)
	{
		char label[]={"0123456789ABCDEF"[i],0};
		tracks[i]=key(Action(RangeTrack0+i),label,0,0,&wide);
		return tracks[i];
	}

	Object *entry(int i,WORD x)
	{
		Object *obj=MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,4,MUIA_String_Accept,(ULONG)"0123456789",MUIA_CycleChain,TRUE,TAG_DONE);
		entries[i]=bindControl(obj,i?EchoMinimum:EchoDistance,MUIA_String_Acknowledge,MUIV_EveryTime);
		WORD left=x+2;
		return entryBox[i].make(left,53,24,9,{{obj,left,54,24,8}},Recessed);
	}

	Object *chordSwitch()
	{
		chord=bindControl(MUI_NewObject(MUIC_Text,NoFrame,InnerSpacing(0,0),
			MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_Background,MUII_ButtonBack,
			MUIA_Font,(ULONG)font,MUIA_Text_PreParse,(ULONG)"\33c",
			MUIA_Text_Contents,(ULONG)"CHORD",MUIA_CycleChain,TRUE,TAG_DONE),ChordMode);
		return chordBox.make(370,30,86,9,{
			{chord,370,30,61,9},{reset=key(ChordReset,"RST",0,0,&panelKeyFont),431,30,25,9}
		},Raised);
	}

	Object *caption(const char *text) { return field(text,0,false,true,&labels); }
	Object *colon() { return caption(":"); }
	Object *endpoint(int i) { return framed(ends[i]=field("",0,false,false,font),Recessed); }

public:
	Object *make()
	{
		prepareLabels();
		return nativeMEDPage(panel,RangePage,[&](const TrackerUI::Item &item)->Object * {
			const auto action=Action(item.id);
			if (action==None) {
				if (*item.text==':') return colon();
				if (item.style==TrackerUI::Caption) return caption(item.text);
				return field(item.text,0,false,true,item.style==TrackerUI::Tiny ? &letters : &panelKeyFont);
			}
			if (action>=RangeTrack0 && action<RangeTrack0+16) return track(action-RangeTrack0);
			switch (action) {
			case RangeSet: return key(action,item.text,0,0,&panelKeyFont);
			case RangeClearTracks: return key(action,item.text,0,0,&panelKeyFont);
			case RangeSelectTrack: return key(action,item.text,0,0,&letters);
			case RangeCut: return key(action,item.text,0,0,&letters);
			case RangeCopy: return key(action,item.text,0,0,&letters);
			case RangePaste: return key(action,item.text,0,0,&letters);
			case RangePasteSelected: return key(action,item.text,0,0,&panelKeyFont);
			case ChordMode: return chordSwitch();
			case RangeSelectBlock: return key(action,item.text,0,0,&letters);
			case RangeClear: return key(action,item.text,0,0,&letters);
			case RangeCancel: return key(action,item.text,0,0,&letters);
			case RangeSpread2: return key(action,item.text,0,0,&panelNumbers);
			case RangeSpread3: return key(action,item.text,0,0,&panelNumbers);
			case RangeSpread4: return key(action,item.text,0,0,&panelNumbers);
			case RangeSlide1: return key(action,item.text,0,0,&panelNumbers);
			case RangeSlide2: return key(action,item.text,0,0,&panelNumbers);
			case RangeSlideVolume: return key(action,item.text,0,0,&letters);
			case RangeEcho: return key(action,item.text,0,0,&letters);
			case EchoDistance: return entry(0,item.x);
			case EchoMinimum: return entry(1,item.x);
			case RangeEndpoint0: return endpoint(0);
			case RangeEndpoint1: return endpoint(1);
			case RangeEndpoint2: return endpoint(2);
			case RangeEndpoint3: return endpoint(3);
			default: return key(action,item.text,0,0,&small);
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
		input=std::max(1,std::min(i?64:999,n));
		quiet(entries[i],MUIA_String_Integer,input);
		return action;
	}

	void update(const View &v,const View &old,bool all)
	{
		for (int i=0;i<16;++i) {
			if (all || (v.firstTrack>>4)!=(old.firstTrack>>4)) {
				char label[8];
				snprintf(label,sizeof(label),"%X",(v.firstTrack&~15)+i);
				SetAttrs(tracks[i],MUIA_Font,(ULONG)(v.firstTrack>=16?font:&wide),
					MUIA_Text_Contents,(ULONG)label,TAG_DONE);
			}
			if (all || v.selectedTracks[i]!=old.selectedTracks[i]) highlight(tracks[i],v.selectedTracks[i]);
		}
		if (all || v.chord!=old.chord) highlight(chord,v.chord);
		if (all || v.chordReset!=old.chordReset) highlight(reset,v.chordReset);
		if (all || v.echoDistance!=old.echoDistance) quiet(entries[0],MUIA_String_Integer,v.echoDistance);
		if (all || v.echoMinimum!=old.echoMinimum) quiet(entries[1],MUIA_String_Integer,v.echoMinimum);
		auto endpoints=[&](int i,int n,int previous) {
			if (!all && n==previous) return;
			char label[12];
			if (n<0) strcpy(label,i<2?"-":"---");
			else snprintf(label,sizeof(label),i<2?"%X":"%03d",i<2?n%16:n);
			textField(ends[i],label);
		};
		const auto &e=v.editing,&o=old.editing;
		endpoints(0,e.firstTrack,o.firstTrack);
		endpoints(1,e.lastTrack,o.lastTrack);
		endpoints(2,e.firstRow,o.firstRow);
		endpoints(3,e.lastRow,o.lastRow);
	}
};
static RangePanel rangePanel;
