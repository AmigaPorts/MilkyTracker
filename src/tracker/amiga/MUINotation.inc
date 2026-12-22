// The score is a signal area like the tracker grid. Everything below the
// staff is a native gadget, including the ten note-length selectors.
class NotationPanel : private TrackerUIUpdates
{
	ClassicPanel<64> panel;
	ClassicPanel<16> parts[3];
	ClassicPanel<1> entryBox[3];
	ClassicPanel<5> noteBox,restBox;
	TextFont labels, letters;
	WORD labelWidths[96],letterWidths[96];
	Object *objects[ScoreLast-ScoreInsert+1], *entries[3],*signs,*length,*note;
	TextFont symbols, ghostSymbols, music;
	ULONG locations[MEDScore::GlyphCount+1], musicLoc[5];
	WORD advances[MEDScore::GlyphCount+1], kern[MEDScore::GlyphCount+1];
	MEDScore::SymbolBits bits,ghostBits;
	UWORD musicBits[7][5];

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
			for (int y=0;y<7;++y) musicBits[y][c]=MEDScore::icon[c][y]<<6;
		}
		symbols=music;
		symbols.tf_Flags|=FPF_PROPORTIONAL;
		symbols.tf_HiChar='A'+MEDScore::GlyphCount-1;
		symbols.tf_YSize=14;
		symbols.tf_Baseline=13;
		symbols.tf_CharData=bits;
		symbols.tf_Modulo=sizeof(bits[0]);
		symbols.tf_CharLoc=locations;
		symbols.tf_CharSpace=advances;
		symbols.tf_CharKern=kern;
		for (int c=0;c<MEDScore::GlyphCount;++c) {
			const int width=MEDScore::symbolWidth(c);
			locations[c]=(ULONG(c*16)<<16)|width;
			advances[c]=width;
		}
		MEDScore::makeSymbols(bits);
		MEDScore::makeGhostSymbols(ghostBits,bits);
		ghostSymbols=symbols;
		ghostSymbols.tf_CharData=ghostBits;
	}
	// The panel's 16-pixel selectors align the narrow figures at x+6.
	Object *selector(Action action,int value)
	{
		char label[]={"0123456789ABCDEF"[value],0};
		Object *obj=key(action,label,0,0,&panelNumbers);
		if (obj && value!=1) SetAttrs(obj,MUIA_InnerLeft,4,TAG_DONE);
		return obj;
	}
	Object *duration(int i)
	{
		char label[]={char('A'+i),0};
		return bindControl(MUI_NewObject(MUIC_Text,NoFrame,InnerSpacing(0,0),
			MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_Font,(ULONG)&symbols,
			MUIA_Text_SetMin,FALSE,MUIA_Text_SetVMax,FALSE,MUIA_Text_PreParse,(ULONG)"\33c",
			MUIA_Text_Contents,(ULONG)label,MUIA_Background,MUII_SHINE,TAG_DONE),Action(ScoreValue+i));
	}
public:
	Object *staff;
	Object *keyButton()
	{
		prepareSymbols();
		return key(NotationPage,"ABCD",0,0,&music);
	}
	Object *gadget(const TrackerUI::Item &item)
	{
		using U=TrackerUI;
		const Action id=Action(item.id);
		const char *label=item.text;
		if (item.kind==U::Panel) {
			auto make=[&](const U::Item &child) { return gadget(child); };
			if (id==ScoreControls) return nativeMEDPage(panel,id,make,&item);
			if (id==ScoreNotes || id==ScoreRests)
				return nativeMEDPage(id==ScoreNotes ? noteBox : restBox,id,make,&item);
			return nativeMEDPage(parts[id-ScoreBank0],id,make,&item);
		}
		if (id==StaffClick)
			return staff=bindControl((Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_FillArea,FALSE,
				MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,MUIA_FixHeight,item.height,TAG_DONE),StaffClick);
		if (item.kind==U::Entry) {
			const int index=id-ScoreTranspose;
			TextFont *face=item.style&U::NarrowFigures ? &compactGridFont : font;
			Object *amount=entries[index]=bindControl(MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)face,
				MUIA_String_MaxLen,4,MUIA_String_AdvanceOnCR,FALSE,MUIA_CycleChain,TRUE,
				MUIA_String_Accept,(ULONG)(id==ScoreTranspose ? "-0123456789" : "0123456789"),TAG_DONE),
				id,MUIA_String_Acknowledge,MUIV_EveryTime);
			return entryBox[index].make(item.x+2,item.y+1,item.width-4,item.height-2,
				{{amount,WORD(item.x+2),WORD(item.y+2),WORD(item.width-4),8}},Recessed);
		}
		if (item.kind==U::Label) {
			if (item.style&U::InsetFrame) {
				Object *obj=field("",0,false,false,font);
				if (id==ScoreSigns) signs=obj;
				if (id==ScoreNote) note=obj;
				if (id==ScoreLength) length=obj;
				return framed(obj,Recessed);
			}
			return field(label,0,false,true,item.style&U::Bold ? &labels : item.style&U::Compact ? &panelKeyFont : &letters);
		}
		Object *obj=nullptr;
		if (id>=ScoreValue && id<=ScoreValueLast) obj=duration(id-ScoreValue);
		else if (id>=ScorePreset && id<=ScorePresetLast) obj=selector(id,id-ScorePreset+1);
		else if (id>=ScoreShow && id<=ScoreLast) obj=selector(id,(id-ScoreShow)%16);
		else if (id==Sharps || id==Flats) obj=key(id,id==Sharps ? "C" : "D",0,0,&music);
		else if (id==ThreeFour || id==FourFour || id==FewerSigns || id==MoreSigns) obj=key(id,label);
		else obj=key(id,label,0,0,&panelKeyFont);
		return objects[id-ScoreInsert]=obj;
	}
	Object *body()
	{
		// In a scrolling MUI 3.8 group keep the staff separate from the
		// control layout hook so it cannot clip the buttons below it.
		struct Body : TrackerUI {
			NotationPanel &owner;
			Object *controls=nullptr;
			explicit Body(NotationPanel &n):owner(n) {}
			void create(const Item &item) override {
				Object *child=owner.gadget(item);
				if (item.id==ScoreControls) controls=child;
			}
			void endPanel() override {}
		} body(*this);
		buildMEDPageLayout(body,NotationPage);
		return group(Vertical,{staff,body.controls},640,120);
	}
	bool editing(ULONG active) const {
		for (auto *obj:entries) if (active && active==(ULONG)obj) return true;
		return false;
	}
	Action handle(Action a)
	{
		if (a==StaffClick) {
			struct Window *w=nativeWindow();
			int x=w->MouseX-WORD(value(staff,MUIA_LeftEdge));
			int y=w->MouseY-WORD(value(staff,MUIA_TopEdge));
			if (x<0 || x>=640 || y<0 || y>=76) return None;
			input=x+((y+77)<<10);
		} else if (a>=ScoreTranspose && a<=ScoreEnd) {
			input=atoi((const char *)value(entries[a-ScoreTranspose],MUIA_String_Contents));
			SetAttrs(window,MUIA_Window_ActiveObject,MUIV_Window_ActiveObject_None,TAG_DONE);
		} else if (a>=ScoreValue && a<=ScoreValueLast) input=shiftClick;
		return a;
	}
	void update(const View &v,const View &old,bool all)
	{
		const bool cursor=all || v.row!=old.row || v.block!=old.block;
		MEDScore::update(*this,v.score,v.bar,v.ins,v.row,all || v.ins!=old.ins,cursor);
		if (cursor) MUI_Redraw(staff,all?MADF_DRAWOBJECT:MADF_DRAWUPDATE);
	}
	void select(int id,bool on) override { highlight(objects[id-ScoreInsert],on); }
	void setLabel(int id,const char *label) override
	{
		if (id>=ScoreTranspose && id<=ScoreEnd) {
			Object *obj=entries[id-ScoreTranspose];
			if (value(window,MUIA_Window_ActiveObject)!=(ULONG)obj)
				quiet(obj,MUIA_String_Contents,(ULONG)label);
		}
		else textField(id==ScoreNote ? note : id==ScoreLength ? length : signs,label);
	}
	void setValue(int,int,int) override {}
	// Staff coordinates are in the 640x256 editor space. Compose one bar in
	// the grid's spare bitmap. Between bars only move the two cursor strips.
	void drawBar(RastPort &rp,const View &v)
	{
		TextFont *strike=&symbols;
		auto line=[&](int x,int y,int x2,int y2) {
			Move(&rp,x,y-77);
			Draw(&rp,x2,y2-77);
		};
		auto type=[&](MEDScore::Face face,int x,int y,const char *label) {
			SetFont(&rp,face==MEDScore::Music ? &music : face==MEDScore::Symbol ? strike : font);
			Move(&rp,x,y-77);
			Text(&rp,(STRPTR)label,strlen(label));
		};
		SetDrMd(&rp,JAM1);
		SetAPen(&rp,pen(White));
		RectFill(&rp,0,0,639,75);
		SetAPen(&rp,pen(Ink));
		MEDScore::drawBar(v.score,v.bar,line,type,
			[&](int x,int y,int r,int b) { RectFill(&rp,x,y-77,r,b-77); },
			[&](bool ghost) {
				strike=ghost ? &ghostSymbols : &symbols;
				SetDrPt(&rp,ghost ? 0xaaaa : 0xffff);
			});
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
