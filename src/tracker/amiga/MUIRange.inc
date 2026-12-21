// The sixteen switches belong to the editing mask, independently of mute.
class RangePanel
{
	ClassicPanel<56> panel;
	ClassicPanel<2> chordBox;
	ClassicPanel<1> entryBox[2];
	Object *tracks[16], *ends[4], *entries[2], *chord, *reset;
	TextFont numbers,letters,labels;
	WORD letterWidths[96];
	UWORD bits[5][96];
	WORD advances[96];
	ULONG glyphs[96];

	void prepareLabels()
	{
		numbers=panelFont;
		letters=panelFont;
		memcpy(bits,panelFont.tf_CharData,sizeof(bits));
		memcpy(advances,panelFont.tf_CharSpace,sizeof(advances));
		memcpy(glyphs,panelFont.tf_CharLoc,sizeof(glyphs));
		letters.tf_CharData=bits;
		labels=letters;
		memcpy(letterWidths,panelFont.tf_CharSpace,sizeof(letterWidths));
		letterWidths['S'-32]=8;
		letterWidths[0]=6;
		letters.tf_CharSpace=letterWidths;
		numbers.tf_CharData=bits;
		numbers.tf_CharSpace=advances;
		numbers.tf_CharLoc=glyphs;
		static const UBYTE digits[][5]={{30,3,14,24,31},{30,3,14,3,30},{27,27,31,3,3}};
		for (int c=0;c<3;++c) {
			int k='2'-32+c;
			for (int y=0;y<5;++y) bits[y][k]=digits[c][y]<<11;
			glyphs[k]=(ULONG(k*16)<<16)|5;
			advances[k]=5;
		}
		advances['1'-32]=4;
		bits[0]['G'-32]=30<<10;
	}

	ClassicSlot track(int i)
	{
		char label[]={"0123456789ABCDEF"[i],0};
		tracks[i]=key(Action(RangeTrack0+i),label,0,0,&wide);
		return {tracks[i],WORD(58+22*i),18,22,11};
	}

	ClassicSlot entry(int i,WORD x)
	{
		Object *obj=MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,4,MUIA_String_Accept,(ULONG)"0123456789",MUIA_CycleChain,TRUE,TAG_DONE);
		entries[i]=bindControl(obj,i?EchoMinimum:EchoDistance,MUIA_String_Acknowledge,MUIV_EveryTime);
		WORD left=x+2;
		return {entryBox[i].make(left,53,24,9,{{obj,left,54,24,8}},Recessed),x,52,28,11};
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
		return panel.make(10,18,448,45,{
			{field("SELECT",0,false,true,&panelKeyFont),14,21,39,5},{colon(),53,21,5,5},
			track(0),track(1),track(2),track(3),track(4),track(5),track(6),track(7),
			track(8),track(9),track(10),track(11),track(12),track(13),track(14),track(15),
			{key(RangeSet,"SET",0,0,&panelKeyFont),410,18,24,11},
			{key(RangeClearTracks,"CLR",0,0,&panelKeyFont),434,18,24,11},
			{key(RangeSelectTrack,"SELECT TRACK",0,0,&letters),10,29,104,11},
			{key(RangeCut,"CUT",0,0,&letters),114,29,58,11},
			{key(RangeCopy,"COPY",0,0,&letters),172,29,58,11},
			{key(RangePaste,"PASTE",0,0,&letters),230,29,58,11},
			{key(RangePasteSelected,"PASTE SELECT",0,0,&panelKeyFont),288,29,80,11},
			{chordSwitch(),368,29,90,11},
			{key(RangeSelectBlock,"SELECT BLOCK",0,0,&letters),10,40,104,11},
			{key(RangeClear,"CLEAR",0,0,&letters),114,40,58,11},
			{key(RangeCancel,"CANCEL",0,0,&letters),172,40,58,11},
			{field("SPREAD",0,false,true,&letters),238,43,46,5},{colon(),284,43,4,5},
			{key(RangeSpread2,"2",0,0,&numbers),288,40,14,11},
			{key(RangeSpread3,"3",0,0,&numbers),302,40,14,11},
			{key(RangeSpread4,"4",0,0,&numbers),316,40,14,11},
			{field("SLIDE",0,false,true,&letters),349,43,33,5},{colon(),382,43,4,5},
			{key(RangeSlide1,"1",0,0,&numbers),386,40,18,11},
			{key(RangeSlide2,"2",0,0,&numbers),404,40,18,11},
			{key(RangeSlideVolume,"VOL",0,0,&letters),422,40,36,11},
			{key(RangeEcho,"NOTE ECHO",0,0,&letters),10,52,76,11},
			{caption("DIST"),90,55,27,5},entry(0,117),
			{caption("MIN"),150,55,22,5},entry(1,172),
			{caption("RANGE"),305,55,39,5},{colon(),344,55,4,5},
			{endpoint(0),348,52,12,11},{caption(">"),362,55,8,5},
			{endpoint(1),370,52,12,11},{endpoint(2),386,52,28,11},
			{caption(">"),416,55,8,5},{endpoint(3),424,52,28,11}
		},Recessed);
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
