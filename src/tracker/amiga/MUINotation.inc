// The score is a signal area like the tracker grid. Everything below the
// staff is a native gadget, including the ten note-length selectors.
class NotationPanel
{
	ClassicPanel<64> panel;
	ClassicPanel<16> parts[3];
	ClassicPanel<1> transposeBox;
	ClassicPanel<5> noteBox,restBox;
	TextFont labels, letters;
	WORD labelWidths[96],letterWidths[96];
	Object *tracks[3][16], *presets[5], *values[10], *hide, *save, *numbers;
	Object *insert,*remove,*amount,*signs,*sharp,*flat,*three,*four,*length,*note;
	TextFont symbols, music;
	ULONG locations[11], musicLoc[5];
	WORD advances[11], kern[11];
	UWORD bits[14][11], musicBits[7][5];

	void prepareSymbols()
	{
		// Native font strikes for notes, rests and the panel selector.
		labels=panelFont;
		labels.tf_CharData=panelNumbers.tf_CharData;
		memcpy(labelWidths,labels.tf_CharSpace,sizeof(labelWidths));
		labelWidths['S'-32]=8;
		labelWidths[0]=6;
		labels.tf_CharSpace=labelWidths;
		letters=panelKeyFont;
		letters.tf_CharData=panelNumbers.tf_CharData;
		memcpy(letterWidths,letters.tf_CharSpace,sizeof(letterWidths));
		letterWidths['N'-32]=9;
		letterWidths['G'-32]=8;
		letterWidths['T'-32]=8;
		letters.tf_CharSpace=letterWidths;
		static const UWORD icon[4][7]={
			{6,5,4,4,28,60,24},{60,102,230,102,14,24,48},
			{36,126,36,36,126,36,36},{32,32,32,60,38,44,48}
		};
		music=*font;
		music.tf_LoChar='A';
		music.tf_HiChar='D';
		music.tf_YSize=7;
		music.tf_XSize=12;
		music.tf_Baseline=6;
		music.tf_CharData=musicBits;
		music.tf_Modulo=sizeof(musicBits[0]);
		music.tf_CharLoc=musicLoc;
		music.tf_CharSpace=music.tf_CharKern=NULL;
		for (int c=0;c<4;++c) {
			musicLoc[c]=(ULONG(c*16)<<16)|12;
			for (int y=0;y<7;++y) musicBits[y][c]=icon[c][y]<<6;
		}
		symbols=music;
		symbols.tf_Flags|=FPF_PROPORTIONAL;
		symbols.tf_HiChar='J';
		symbols.tf_YSize=14;
		symbols.tf_Baseline=13;
		symbols.tf_CharData=bits;
		symbols.tf_Modulo=sizeof(bits[0]);
		symbols.tf_CharLoc=locations;
		symbols.tf_CharSpace=advances;
		symbols.tf_CharKern=kern;
		static const int widths[]={10,10,10,15,15,12,12,6,8,9};
		for (int c=0;c<10;++c) {
			locations[c]=(ULONG(c*16)<<16)|widths[c];
			advances[c]=widths[c];
		}
		for (int i=0;i<5;++i) {
			for (int y=9;y<14;++y) {
				unsigned head=(y==9 || y==13)?0x3f00:(y==10 || y==12)?0x7f80:0xffc0;
				if (i<2 && y>9 && y<13) head&=~0x1e00;
				bits[y][i]=head;
			}
			if (i) for (int y=0;y<12;++y) bits[y][i]|=0x00c0;
			for (int flag=3;flag<=i;++flag)
				for (int y=0;y<6;++y) bits[y+4*(flag-3)][i]|=0xc0>>(y<4?y+1:4);
		}
		bits[6][5]=bits[8][6]=0xfff0;
		bits[7][5]=bits[8][5]=bits[6][6]=bits[7][6]=0x1f80;
		for (int y=2;y<12;++y) {
			bits[y][7]=0xe000>>((y-1)%4);
			bits[y][8]=bits[y][9]=0x0300<<((y-2)/2);
		}
		bits[3][8]|=0x7800;
		bits[3][9]|=bits[7][9]|=0x7800;
	}
	// The panel's 16-pixel selectors align the narrow figures at x+6.
	Object *selector(Action action,int value)
	{
		char label[]={"0123456789ABCDEF"[value],0};
		Object *obj=key(action,label,0,0,&panelNumbers);
		if (obj && value!=1) SetAttrs(obj,MUIA_InnerLeft,4,TAG_DONE);
		return obj;
	}
	ClassicSlot part(int row,int ch)
	{
		return {tracks[row][ch]=selector(Action(ScoreShow+16*row+ch),ch),
		        WORD(376+16*ch),WORD(153+11*row),16,11};
	}
	ClassicSlot bank(int r)
	{
		WORD y=153+11*r;
		return {parts[r].make(376,y,256,11,{
			part(r,0),part(r,1),part(r,2),part(r,3),part(r,4),part(r,5),part(r,6),part(r,7),
			part(r,8),part(r,9),part(r,10),part(r,11),part(r,12),part(r,13),part(r,14),part(r,15)
		}),376,y,256,11};
	}
	ClassicSlot duration(int i,WORD x,WORD w)
	{
		char label[]={char('A'+i),0};
		values[i]=bindControl(MUI_NewObject(MUIC_Text,NoFrame,InnerSpacing(0,0),
			MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_Font,(ULONG)&symbols,
			MUIA_Text_SetMin,FALSE,MUIA_Text_SetVMax,FALSE,MUIA_Text_PreParse,(ULONG)"\33c",
			MUIA_Text_Contents,(ULONG)label,MUIA_Background,MUII_SHINE,TAG_DONE),Action(ScoreValue+i));
		return {values[i],x,155,w,16};
	}
	ClassicSlot preset(int i)
	{
		return {presets[i]=selector(Action(ScorePreset+i),i+1),WORD(302+16*i),186,16,11};
	}
	Object *caption(const char *text) { return field(text,0,false,true,&letters); }
	Object *legend(const char *text) { return field(text,0,false,true,&labels); }
	Object *valueBox(bool rest)
	{
		Object *box=rest ? restBox.make(196,155,59,16,{
			duration(5,196,15),duration(6,211,14),duration(7,225,8),duration(8,233,10),duration(9,243,12)
		},InkFrame) : noteBox.make(117,155,72,16,{
			duration(0,117,13),duration(1,130,12),duration(2,142,12),duration(3,154,17),duration(4,171,18)
		},InkFrame);
		return box;
	}
	Object *printer(const char *text)
	{
		// No Amiga printer driver is connected to the tracker yet.
		Object *obj=key(None,text,0,0,&panelKeyFont);
		if (obj) SetAttrs(obj,MUIA_Disabled,TRUE,TAG_DONE);
		return obj;
	}
public:
	Object *staff;
	Object *keyButton()
	{
		prepareSymbols();
		return key(NotationPage,"ABCD",0,0,&music);
	}
	Object *body()
	{
		staff=bindControl((Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_FillArea,FALSE,
			MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,MUIA_FixHeight,76,TAG_DONE),StaffClick);
		amount=bindControl(MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,4,MUIA_String_Accept,(ULONG)"-0123456789",MUIA_CycleChain,TRUE,TAG_DONE),
			ScoreTranspose,MUIA_String_Acknowledge,MUIV_EveryTime);
		auto command=[](Action action,const char *label) { return key(action,label,0,0,&panelKeyFont); };
		// In MUI 3.8's scrolling Workbench group the staff can clip its
		// siblings if included in their layout hook. Stack the two native
		// areas separately at the original 76/44 line boundary.
		Object *controls=panel.make(0,153,640,44,{
			{printer("PRINT"),11,153,50,11},{printer("HEADER"),61,153,50,11},
			{printer("NOTES"),11,164,50,11},{printer("TEXT"),61,164,50,11},
			{printer(">FILE"),11,175,50,11},{printer("FFEED"),61,175,50,11},
			{field("BLKS:",0,false,true,&panelKeyFont),9,189,29,5},{framed(field("",0,false),Recessed),38,186,20,11},
			{caption(">"),58,189,5,5},{framed(field("",0,false),Recessed),63,186,20,11},
			{printer("ALL"),83,186,28,11},
			{valueBox(false),115,154,76,18},{valueBox(true),194,154,63,18},
			{insert=command(ScoreInsert,"INS"),115,172,28,11},{remove=command(ScoreDelete,"DEL"),143,172,29,11},
			{legend("NT"),174,175,16,5},{caption(":"),190,175,4,5},{framed(note=field("",0,false,false,font),Recessed),194,172,30,11},
			{caption("L:"),225,175,10,5},{framed(length=field("",0,false,false,font),Recessed),235,172,22,11},
			{legend("INS:"),115,189,26,5},{hide=command(ScoreHide,"HIDE"),141,186,37,11},
			{caption("T:"),180,189,12,5},{transposeBox.make(194,187,32,9,{{amount,194,188,32,8}},Recessed),192,186,36,11},
			{numbers=command(ScoreNumbers,"NUM"),231,186,34,11},
			{legend("SHOW"),285,156,39,5},{legend("TRACKS"),324,156,48,5},{caption(":"),372,156,4,5},
			{legend("GHO"),279,167,24,5},{caption("ST"),303,167,21,5},
			{legend("TRACKS"),324,167,48,5},{caption(":"),372,167,4,5},
			{legend("SEL."),304,178,28,5},{legend("TRACK"),332,178,40,5},{caption(":"),372,178,4,5},
			bank(0),bank(1),bank(2),
			{caption("PSET:"),269,189,33,5},preset(0),preset(1),preset(2),preset(3),preset(4),
			{command(ScoreClear,"CLR"),382,186,26,11},{save=command(ScoreSave,"SAVE"),408,186,32,11},
			{caption("SIG:"),450,189,22,5},{framed(signs=field("",0,false,false,font),Recessed),472,186,16,11},
			{key(FewerSigns,"-"),488,186,16,11},{key(MoreSigns,"+"),504,186,16,11},
			{sharp=key(Sharps,"C",0,0,&music),520,186,16,11},{flat=key(Flats,"D",0,0,&music),536,186,16,11},
			{field("TS",0,false,true,&panelKeyFont),557,189,15,5},{caption(":"),572,189,4,5},{three=key(ThreeFour,"3/4"),576,186,28,11},
			{four=key(FourFour,"4/4"),604,186,28,11}
		});
		return group(Vertical,{staff,controls},640,120);
	}
	bool editing(ULONG active) const { return active==(ULONG)amount; }
	Action handle(Action a)
	{
		if (a==StaffClick) {
			struct Window *w=nativeWindow();
			int x=w->MouseX-WORD(value(staff,MUIA_LeftEdge));
			int y=w->MouseY-WORD(value(staff,MUIA_TopEdge));
			if (x<0 || x>=640 || y<0 || y>=76) return None;
			input=x+((y+77)<<10);
		} else if (a==ScoreTranspose) {
			input=atoi((const char *)value(amount,MUIA_String_Contents));
			SetAttrs(window,MUIA_Window_ActiveObject,MUIV_Window_ActiveObject_None,TAG_DONE);
		} else if (a>=ScoreValue && a<=ScoreValueLast) input=shiftClick;
		return a;
	}
	void update(const View &v,const View &old,bool all)
	{
		const auto &s=v.score;
		auto &n=s.notation;
		if (all || v.ins!=old.ins) {
			for (int ch=0;ch<16;++ch) {
				auto state=n.visibility(s.preset,ch);
				highlight(tracks[0][ch],state==MEDNotation::Shown);
				highlight(tracks[1][ch],state==MEDNotation::Ghost);
				highlight(tracks[2][ch],n.selected(s.preset)==ch);
			}
			for (int i=0;i<5;++i) highlight(presets[i],i==s.preset);
			for (int i=0;i<10;++i) highlight(values[i],(i>=5)==s.rest && (s.duration&(16>>(i%5))));
			highlight(three,n.rows()==12);
			highlight(four,n.rows()==16);
			highlight(sharp,!n.flag(MEDNotation::Flats));
			highlight(flat,n.flag(MEDNotation::Flats));
			highlight(hide,n.hidden(v.ins));
			highlight(save,n.save);
			highlight(numbers,s.numbers);
			highlight(insert,s.tool==MEDScore::Insert);
			highlight(remove,s.tool==MEDScore::Delete);
			char str[12];
			snprintf(str,sizeof(str),"%d",n.signature());
			textField(signs,str);
			snprintf(str,sizeof(str),"%d",s.duration);
			textField(length,str);
			snprintf(str,sizeof(str),"%d",n.transpose(v.ins));
			quiet(amount,MUIA_String_Contents,(ULONG)str);
		}
		if (all || v.row!=old.row || v.block!=old.block) {
			int ch=n.selected(s.preset);
			int key=ch>=0 ? v.bar.notes[ch][v.row%n.rows()].note : 0;
			char str[8]="---";
			if (key && key<=63) snprintf(str,sizeof(str),"%.2s%d","C-C#D-D#E-F-F#G-G#A-A#B-"+2*((key-1)%12),(key-1)/12+1);
			textField(note,str);
			MUI_Redraw(staff,all?MADF_DRAWOBJECT:MADF_DRAWUPDATE);
		}
	}
	// Staff coordinates are in the 640x256 editor space. Compose one bar in
	// the grid's spare bitmap. Between bars only move the two cursor strips.
	void drawBar(RastPort &rp,const View &v)
	{
		auto &s=v.score;
		auto &n=s.notation;
		auto line=[&](int x,int y,int x2,int y2) {
			Move(&rp,x,y-77);
			Draw(&rp,x2,y2-77);
		};
		auto type=[&](TextFont *face,int x,int y,const char *label) {
			SetFont(&rp,face);
			Move(&rp,x,y-77);
			Text(&rp,(STRPTR)label,strlen(label));
		};
		SetDrMd(&rp,JAM1);
		SetAPen(&rp,pen(White));
		RectFill(&rp,0,0,639,75);
		SetAPen(&rp,pen(Ink));
		for (int x:{12,13,626,627}) line(x,95,x,135);
		for (int i=0;i<5;++i) {
			line(13,95+4*i,626,95+4*i);
			line(13,119+4*i,626,119+4*i);
		}
		char label[12];
		snprintf(label,sizeof(label),"%03d",v.bar.first);
		type(font,16,85,label);
		type(&music,20,131,"B");
		// Treble clef with its loop centred on the G line.
		const WORD clef[]={27,116,29,116,32,113,26,97,26,94,29,90,31,93,30,96,21,104,20,108,
		                  23,111,31,111,34,109,34,106,32,104,27,104,24,106,25,108,27,109};
		for (unsigned i=2;i<sizeof(clef)/sizeof(WORD);i+=2)
			line(clef[i-2],clef[i-1],clef[i],clef[i+1]);
		const bool flats=n.flag(MEDNotation::Flats);
		static const int sy[2][6]={{95,101,93,99,105,97},{103,97,105,99,107,101}};
		for (int i=0;i<n.signature();++i)
			for (int j=0;j<2;++j) type(&music,37+9*i,sy[flats][i]+(j?31:3),flats?"D":"C");
		const int origin=n.rows()==12?144:112;
		for (int y:{101,125}) {
			type(font,origin-15,y,n.rows()==12?"3":"4");
			type(font,origin-15,y+8,"4");
		}
		if (v.bar.count<n.rows()) line(origin+32*v.bar.count+2,95,origin+32*v.bar.count+2,135);
		MEDScore::Accidentals accidentals(n);
		int lastInstrument=0;
		for (int j=0;j<v.bar.count;++j) {
			for (auto state:{MEDNotation::Ghost,MEDNotation::Shown}) {
				SetAPen(&rp,pen(state==MEDNotation::Ghost?Shadow:Ink));
				for (int ch=0;ch<16;++ch) {
					if (n.visibility(s.preset,ch)!=state) continue;
					const auto &event=v.bar.notes[ch][j];
					if (!event.note) continue;
					const int x=origin+32*j+8;
					if (s.numbers && ch==n.selected(s.preset) && event.instrument!=lastInstrument) {
						snprintf(label,sizeof(label),"%02d",event.instrument);
						type(font,x,85,label);
						lastInstrument=event.instrument;
					}
					const int a=event.length;
					const int glyph=a>=16?0:a>=8?1:a>=4?2:a>=2?3:4;
					if (event.note==XModule::NOTE_CUT) {
						label[0]='F'+glyph;
						label[1]=0;
						type(&symbols,x,110,label);
						continue;
					}
					const int y=MEDScore::ordinate(event.note,flats);
					if (y<85 || y>143) continue;
					for (int l=91;l>=y;l-=4) line(x-3,l,x+12,l);
					for (int l=139;l<=y;l+=4) line(x-3,l,x+12,l);
					if (y==115) line(x-3,y,x+12,y);
					switch (accidentals.apply(event.note)) {
					case MEDScore::Accidentals::Natural:
						line(x-9,y-4,x-9,y+2);
						line(x-4,y-2,x-4,y+4);
						line(x-9,y-1,x-4,y-2);
						line(x-9,y+2,x-4,y+1);
						break;
					case MEDScore::Accidentals::Flat: type(&music,x-12,y+3,"D"); break;
					case MEDScore::Accidentals::Sharp: type(&music,x-12,y+3,"C"); break;
					default: break;
					}
					label[0]='A'+glyph;
					label[1]=0;
					// Low pitches use ascending stems. Near the upper edge
					// use descending stems so no glyph crosses the bitmap.
					if (y>=89) type(&symbols,x,y+2,label);
					else {
						RectFill(&rp,x,y-78,x+8,y-76);
						if (glyph) line(x,y,x,y+11);
					}
					if (a==3 || a==6 || a==12) RectFill(&rp,x+13,y-78,x+14,y-77);
				}
			}
		}
	}
	void paint(RastPort &screen,const View &v,const View &old,bool all)
	{
		if (!patternBitmap || !v.score.notation.initialized) return;
		const int x=WORD(value(staff,MUIA_LeftEdge)), y=WORD(value(staff,MUIA_TopEdge));
		int rows=v.score.notation.rows();
		const int origin=rows==12?144:112;
		RastPort rp;
		InitRastPort(&rp);
		rp.BitMap=patternBitmap;
		auto cursor=[&](int row) {
			int left=origin+32*(row%rows);
			SetWriteMask(&rp,pen(White)^pen(Ink));
			SetDrMd(&rp,COMPLEMENT);
			RectFill(&rp,left,0,left+31,74);
		};
		auto copy=[&](int row) {
			int left=origin+32*(row%rows);
			BltBitMapRastPort(patternBitmap,left,0,&screen,x+left,y,32,75,0xc0);
		};
		if (all || v.block!=old.block || v.bar.first!=old.bar.first) {
			drawBar(rp,v);
			cursor(v.row);
			BltBitMapRastPort(patternBitmap,0,0,&screen,x,y,640,76,0xc0);
		} else if (v.row!=old.row) {
			cursor(old.row);
			cursor(v.row);
			copy(old.row);
			copy(v.row);
		}
	}
} notationPanel;
