// TRANS uses independent selectors for the pattern scope and instrument filter.
// The signed playback setting belongs to the song, outside both selectors.
class TransposePanel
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
		// Native text buttons can mix the short captions and arrow glyphs.
		letters=panelFont;
		compact=panelKeyFont;
		memcpy(spacing,letters.tf_CharSpace,sizeof(spacing));
		memcpy(compactSpacing,compact.tf_CharSpace,sizeof(compactSpacing));
		letters.tf_CharSpace=spacing;
		compact.tf_CharSpace=compactSpacing;
		spacing['S'-32]=8;
		compactSpacing['L'-32]=7;
		symbols=panelFont;
		symbols.tf_YSize=7;
		symbols.tf_Baseline=5;
		symbols.tf_CharData=bits;
		symbols.tf_CharLoc=locations;
		symbols.tf_CharSpace=advances;
		symbols.tf_Modulo=sizeof(bits[0]);
		memcpy(bits[1],panelFont.tf_CharData,5*sizeof(bits[0]));
		letters.tf_CharData=bits[1];
		// The panel has a rounded G and a wide diagonal cross.
		bits[1]['G'-32]=30<<10;
		for (int y=1;y<=5;++y) bits[y]['X'-32]=(y==3?30:51)<<10;
		memcpy(locations,panelFont.tf_CharLoc,sizeof(locations));
		memcpy(advances,panelFont.tf_CharSpace,sizeof(advances));
		auto glyph=[&](char c,int width,std::initializer_list<unsigned> rows) {
			int index=c-32,y=0;
			locations[index]=(ULONG(index*16)<<16)|width;
			advances[index]=width;
			for (unsigned row:rows) bits[y++][index]=row<<(16-width);
		};
		glyph('>',12,{0,48,60,4095,60,48,0});
		glyph('=',14,{0,816,3900,16383,3900,816,0});
		glyph('[',8,{3,15,63,255,63,15,3});
		glyph(']',8,{192,240,252,255,252,240,192});
		glyph('^',8,{24,60,126,255,24,24,0});
		glyph('v',8,{24,24,255,126,60,24,0});
		glyph('2',5,{0,30,3,14,24,31,0});
		advances['2'-32]=8;
		advances['T'-32]=9;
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
			MUIA_String_MaxLen,71,MUIA_CycleChain,TRUE,TAG_DONE),SetAnnotation,MUIA_String_Acknowledge,MUIV_EveryTime);
		return panel.make(10,18,448,45,{
			{caption("AFFECT:"),22,21,48,5},
			{scope[0]=key(AffectSong,"  SONG",0,0,&letters),70,18,50,11},
			{scope[1]=key(AffectBlock," BLOCK",0,0,&letters),120,18,52,11},
			{scope[2]=key(AffectTrack," TRACK",0,0,&letters),172,18,50,11},
			{scope[3]=key(AffectTracks," SEL.TRKS",0,0,&compact),222,18,56,11},
			{scope[4]=key(AffectRange,"RANGE",0,0,&letters),278,18,54,11},
			{caption("INSTR:"),339,21,41,5},
			{filter[0]=key(AffectAll,"  ALL",0,0,&letters),380,18,34,11},
			{filter[1]=key(AffectCurrent,"  CURR",0,0,&letters),414,18,44,11},
			{caption("INSTR:"),15,33,41,5},{caption("NO"),142,32,16,5},{caption("TE:"),158,32,20,5},
			{notes[0]=key(SourceNote,"---",0,0,font),178,29,28,11},
			{key(ReplaceNote,">",0,0,&symbols),206,29,20,11},
			{key(SwapNotes,"=",0,0,&symbols),226,29,20,11},
			{notes[1]=key(TargetNote,"---",0,0,font),246,29,28,11},
			{key(TransposeUp,"1/2^",0,0,&symbols),274,29,44,11},
			{key(TransposeDown,"1/2v",0,0,&symbols),318,29,44,11},
			{key(OctaveUp," OCT^",0,0,&symbols),362,29,48,11},
			{key(OctaveDown," OCTv",0,0,&symbols),410,29,48,11},
			{key(DeleteInstrumentNotes," DEL",0,0,&letters),12,40,34,11},
			{instrument(0),46,40,20,11},
			{key(ReplaceInstrument,">",0,0,&symbols),66,40,20,11},
			{key(SwapInstruments,"=",0,0,&symbols),86,40,20,11},
			{instrument(1),106,40,20,11},
			{caption("PLAY"),138,43,37,5},{caption("TRANSPOSE:"),175,43,76,5},
			{amountSlider=slider(SetPlayTranspose,-12,12,0,"Playback semitones"),251,40,132,11},
			{key(PlayTransposeDown,"[",0,0,&symbols,true),383,40,22,11},
			{key(PlayTransposeUp," ]",0,0,&symbols,true),405,40,22,11},
			{framed(number=field("",0,false,false,font),Recessed),427,40,31,11},
			{caption("TEXT:"),15,54,35,5},
			{textBox.make(52,52,404,9,{{text,52,53,404,8}},Recessed),50,51,408,11}
		},Recessed);
	}

	int amount() const { return (LONG)value(amountSlider,MUIA_Numeric_Value); }
	const char *annotation() const { return (const char *)value(text,MUIA_String_Contents); }
	bool editing(ULONG active) const { return ui.page==TransposePage-PlayPage && active==(ULONG)text; }

	void update(const View &v,const View &old,bool all)
	{
		const auto &t=v.trans;
		char buf[16];
		if (all || t.scope!=old.trans.scope)
			for (int i=0;i<5;++i) highlight(scope[i],t.scope==i);
		for (int i=0;i<2;++i) {
			if (all || t.current!=old.trans.current) highlight(filter[i],t.current==i);
			if (all || t.picking!=old.trans.picking) highlight(notes[i],t.picking==i+1);
			if (all || strcmp(v.transposeNotes[i],old.transposeNotes[i])) textField(notes[i],v.transposeNotes[i]);
			if (all || t.instrument[i]!=old.trans.instrument[i]) {
				snprintf(buf,sizeof(buf),"%02d",t.instrument[i]);
				textField(instr[i],buf);
			}
		}
		if (all || v.playTranspose!=old.playTranspose) {
			snprintf(buf,sizeof(buf),"%c%02d",v.playTranspose<0?'-':' ',abs(v.playTranspose));
			textField(number,buf);
			quiet(amountSlider,MUIA_Numeric_Value,v.playTranspose);
		}
		if (all || strcmp(v.annotation,old.annotation)) quiet(text,MUIA_String_Contents,(ULONG)v.annotation);
	}
};

static TransposePanel transposePanel;
