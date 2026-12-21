// The EDIT page shares track state, octave, entry and spacing with the
// permanent strip. All interaction is handled by native MUI gadgets.
class EditPanel
{
	ClassicPanel<57> panel;
	ClassicPanel<1> spacingBox;
	Object *tracks[16], *octaves[9], *advance[7], *pad[3], *spaceDelete;
	Object *editingKey, *spaceKey, *spacing, *program, *contents, *leftAlt, *rightAlt;
	bool refreshSpacing;
	TextFont symbols, modifier;
	ULONG locations[8];
	ULONG bits[7][8];

	void prepareSymbols()
	{
		// Seven symbols for the native advance buttons. Each pair of
		// horizontal arrows distinguishes a whole track from a field.
		symbols=small;
		symbols.tf_LoChar='A';
		symbols.tf_HiChar='G';
		symbols.tf_XSize=18;
		symbols.tf_YSize=7;
		symbols.tf_Baseline=6;
		symbols.tf_CharData=bits;
		symbols.tf_CharLoc=locations;
		symbols.tf_Modulo=sizeof(bits[0]);
		for (int i=0;i<8;++i) locations[i]=(ULONG(i*32)<<16)|18;
		for (int y=0;y<7;++y) {
			int d=y<4?3-y:y-3;
			unsigned horn=d==3?7:d==2?27:51;
			unsigned box=d==0?51:d==1?63:0;
			unsigned waves=y%3==1?25:y%3==2?6:0;
			bits[y][0]=(box<<24) | (horn<<20) | (waves<<14);
			if (y>=2 && y<=5) {
				UWORD triangle=((1<<(2+4*(y-2)))-1)<<(7-2*(y-2));
				bits[y][1]=ULONG(triangle)<<14;
				bits[7-y][2]=bits[y][1];
			}
			unsigned left=255>>(2*d), right=(255<<(2*d))&255;
			bits[y][3]=(right*257)<<14;
			bits[y][4]=(left*257)<<15;
			bits[y][5]=right<<18;
			bits[y][6]=left<<19;
		}
	}

	ClassicSlot track(int i)
	{
		static const char *names[]={"0","1","2","3","4","5","6","7",
		                            "8","9","A","B","C","D","E","F"};
		tracks[i]=key(Action(Mute0+i),names[i]);
		return {tracks[i],WORD(58+22*i),18,22,11};
	}

	ClassicSlot octave(int i)
	{
		static const char *names[]={"1","2","3","4","5","6","7","8","9"};
		octaves[i]=key(Action(EditOctave1+i),names[i],0,0,&small);
		return {octaves[i],WORD(68+17*i),40,17,12};
	}

	ClassicSlot direction(int i)
	{
		static const char *names[]={"A","B","C","D","E","F","G"};
		advance[i]=key(Action(AuditionRow+i),names[i],0,0,&symbols);
		return {advance[i],WORD(45+23*i),52,23,11};
	}

	static Object *caption(const char *text)
	{
		return field(text,0,false,true,&panelFont);
	}

public:
	Object *make()
	{
		prepareSymbols();
		modifier=captionFont;
		modifier.tf_XSize=5;
		refreshSpacing=true;
		spacing=bindControl(MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),
			MUIA_Font,(ULONG)font,MUIA_String_MaxLen,3,MUIA_String_Accept,(ULONG)"0123456789",
			MUIA_CycleChain,TRUE,TAG_DONE),SetSpacing,MUIA_String_Acknowledge,MUIV_EveryTime);
		Object *count=spacingBox.make(424,52,32,10,{{spacing,424,54,32,8}},Raised);
		program=key(NumberProgram,"0");
		if (program) SetAttrs(program,MUIA_UserData,Recessed,TAG_DONE);
		editingKey=key(ToggleEntry,"EDIT ON",0,0,&small);
		Object *entry=MUI_NewObject(MUIC_Group,NoFrame,InnerSpacing(2,1),
			MUIA_Background,MUII_FILL,Child,(ULONG)editingKey,TAG_DONE);
		return panel.make(10,18,448,45,{
			{caption("TRK ON:"),11,18,47,11},
			track(0),track(1),track(2),track(3),track(4),track(5),track(6),track(7),
			track(8),track(9),track(10),track(11),track(12),track(13),track(14),track(15),
			{key(TracksOn,"SET",0,0,&captionFont),410,18,24,11},{key(TracksOff,"CLR",0,0,&captionFont),434,18,24,11},
			{caption("KEYPAD:"),16,29,52,11},
			{pad[0]=key(PadTracks,"TRK ON/OFF",0,0,&panelKeyFont),68,29,73,11},
			{pad[1]=key(PadInstrument,"SEL.INSTR",0,0,&panelKeyFont),141,29,65,11},
			{pad[2]=key(PadMap2,"MAP2",0,0,&panelKeyFont),206,29,36,11},
			{caption("OCTAVE:"),17,40,51,12},
			octave(0),octave(1),octave(2),octave(3),octave(4),octave(5),octave(6),octave(7),octave(8),
			{caption("ADV."),17,52,28,11},
			direction(0),direction(1),direction(2),direction(3),direction(4),direction(5),direction(6),
			{caption("PICK:"),211,52,31,11},
			{key(ClearProgram,"C\nL\nR",0,0,&small),242,29,34,23},
			{program,276,29,13,12},{field("=",0,false,false,&captionFont),289,29,13,12},
			{framed(contents=field("",0,false,false,font),Raised),302,29,76,12},
			{arrow(PrevProgram,MUII_ArrowLeft,20),276,41,20,11},
			{arrow(NextProgram,MUII_ArrowRight,20),296,41,20,11},
			{leftAlt=key(LeftProgram,"L.ALT",0,0,&modifier),316,41,31,11},
			{rightAlt=key(RightProgram,"R.ALT",0,0,&modifier),347,41,31,11},
			{key(PickNote,"NOTE",0,0,&small),242,52,46,11},
			{key(PickRange,"RANGE",0,0,&small),288,52,54,11},
			{key(PickBuffer,"BUF",0,0,&small),342,52,36,11},
			{spaceDelete=key(SpaceDelete,"SPACE=DEL",0,0,&panelKeyFont),378,29,80,10},
			{entry,378,39,80,12},{spaceKey=key(AutoSpace,"SPC",0,0,&small),378,51,44,12},
			{count,422,51,36,12}
		},Recessed);
	}

	bool editing(ULONG active) const { return ui.page==EditPage-PlayPage && active==(ULONG)spacing; }

	Action acknowledge()
	{
		refreshSpacing=true;
		input=atoi((const char *)value(spacing,MUIA_String_Contents));
		return SetSpacing;
	}

	void update(const View &v,const View &old,bool all)
	{
		const auto &e=v.editing, &last=old.editing;
		if (all || v.tracks!=old.tracks || v.firstTrack!=old.firstTrack ||
		    memcmp(v.muted,old.muted,sizeof(v.muted))) {
			for (int i=0;i<16;++i) {
				const bool present=(v.firstTrack&~15)+i<v.tracks;
				highlight(tracks[i],present && !v.muted[i]);
				SetAttrs(tracks[i],MUIA_Disabled,!present,TAG_DONE);
			}
		}
		if (all || v.octave!=old.octave)
			for (int i=0;i<9;++i) highlight(octaves[i],v.octave==i+1);
		if (all || e.instrumentPad!=last.instrumentPad) {
			highlight(pad[0],!e.instrumentPad);
			highlight(pad[1],e.instrumentPad);
		}
		if (all || e.map2!=last.map2) highlight(pad[2],e.map2);
		if (all || e.spaceDelete!=last.spaceDelete) highlight(spaceDelete,e.spaceDelete);
		if (all || v.entry!=old.entry) highlight(editingKey,v.entry);
		if (all || v.step!=old.step) highlight(spaceKey,v.step!=0);
		if (all || refreshSpacing || e.spacing!=last.spacing) {
			char s[12];
			snprintf(s,sizeof(s),"%d",e.spacing);
			quiet(spacing,MUIA_String_Contents,(ULONG)s);
			refreshSpacing=false;
		}
		if (all || e.audition!=last.audition) highlight(advance[0],e.audition);
		auto pair=[&](int i,int dir,int before) {
			if (!all && dir==before) return;
			highlight(advance[i],dir<0);
			highlight(advance[i+1],dir>0);
		};
		pair(1,e.vertical,last.vertical);
		pair(3,-e.track,-last.track);
		pair(5,-e.field,-last.field);
		if (all || e.program!=last.program) {
			char label[]={e.program<10?char('0'+e.program):e.program==10?'L':'R',0};
			textField(program,label);
			highlight(leftAlt,e.program==10);
			highlight(rightAlt,e.program==11);
		}
		if (all || strcmp(e.contents,last.contents)) textField(contents,e.contents);
	}
} editPanel;
