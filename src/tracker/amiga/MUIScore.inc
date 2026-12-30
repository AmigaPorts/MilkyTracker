// Both native score views use the same Amiga TextFont strikes and bar primitives.
class NotationFonts
{
protected:
	TextFont symbols, ghostSymbols, music;
	ULONG locations[MEDScore::GlyphCount+1], musicLoc[5];
	WORD advances[MEDScore::GlyphCount+1], kern[MEDScore::GlyphCount+1]={};
	MEDScore::SymbolBits bits,ghostBits;
	UWORD musicBits[7][5];

	void prepareFonts()
	{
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
	void drawStaff(RastPort &rp,const MEDScore::Settings &settings,const MEDScore::Bar &bar,
	               int ox,int oy,int width,ULONG paper,ULONG ink,ULONG cursor,const MEDScore::Window *view)
	{
		TextFont *strike=&symbols;
		auto line=[&](int x,int y,int x2,int y2) {
			Move(&rp,x+ox,y+oy);
			Draw(&rp,x2+ox,y2+oy);
		};
		auto type=[&](MEDScore::Face face,int x,int y,const char *label) {
			SetFont(&rp,face==MEDScore::Music ? &music : face==MEDScore::Symbol ? strike : font);
			Move(&rp,x+ox,y+oy);
			Text(&rp,(STRPTR)label,strlen(label));
		};
		SetDrMd(&rp,JAM1);
		SetAPen(&rp,paper);
		RectFill(&rp,ox,oy+77,ox+width-1,oy+152);
		if (view) {
			SetAPen(&rp,cursor);
			RectFill(&rp,ox+view->cursor(),oy+77,ox+view->cursor()+31,oy+152);
		}
		SetAPen(&rp,ink);
		MEDScore::drawBar(settings,bar,line,type,
			[&](int x,int y,int r,int b) { RectFill(&rp,x+ox,y+oy,r+ox,b+oy); },
			[&](bool ghost) {
				strike=ghost ? &ghostSymbols : &symbols;
				SetDrPt(&rp,ghost ? 0xaaaa : 0xffff);
			},view);
	}
};

class StandardScore : private TrackerUIUpdates, private NotationFonts
{
	MEDScoreEditor model;
	Object *commands[ScoreLast-StaffClick+1]={};
	Object *labels[ScoreSigns-ScoreNote+1]={};
	Object *navigation[ScoreStatus-ScoreBack+1]={};

	Object *&control(int id)
	{
		if (id>=ScoreNote && id<=ScoreSigns) return labels[id-ScoreNote];
		if (id>=ScoreBack && id<=ScoreStatus) return navigation[id-ScoreBack];
		return commands[id-StaffClick];
	}
	void select(int id,bool on) override
	{
		SetAttrs(control(id),MUIA_Selected,on,TAG_DONE);
	}
	void setLabel(int id,const char *label) override
	{
		const bool entry=id>=ScoreTranspose && id<=ScoreEnd;
		SetAttrs(control(id),entry ? MUIA_String_Contents : MUIA_Text_Contents,(ULONG)label,TAG_DONE);
	}
	void setValue(int,int,int) override {}
	const char *field(int id) { return (const char *)value(control(id),MUIA_String_Contents); }
	void print()
	{
		const char *name="";
		if (model.settings().print.toFile) {
			name=requestPath(requestWindow(),"Export score",true);
			if (!name || !*name) return;
		}
		auto result=model.print(name);
		if (result.question && confirm(result.question)) result=model.print(name,true);
		if (result.notice) message(result.notice);
	}
public:
	StandardScore(MEDPageState &state,ModuleEditor &doc,bool entry)
		:model(state,doc,smallLayout,entry) { prepareFonts(); }
	Object *gadget(const TrackerUI::Item &item,ULONG key)
	{
		using U=TrackerUI;
		Object *obj;
		if (item.kind==U::Staff)
			obj=(Object *)NewObject(areaClass->mcc_Class,NULL,MUIA_FillArea,FALSE,
				MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_ShowSelState,FALSE,
				MUIA_FixWidth,item.width,MUIA_FixHeight,item.height,TAG_DONE);
		else if (item.kind==U::Entry)
			obj=MUI_NewObject(MUIC_String,StringFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
				MUIA_String_MaxLen,4,MUIA_String_Accept,(ULONG)(item.id==ScoreTranspose ? "-0123456789" : "0123456789"),
				MUIA_CycleChain,TRUE,MUIA_FixWidth,item.width,TAG_DONE);
		else if (item.kind==U::Label)
			obj=MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,MUIA_Text_Contents,(ULONG)item.text,
				MUIA_Text_SetMin,item.id!=ScoreStatus,TAG_DONE);
		else
			obj=MUI_NewObject(MUIC_Text,ButtonFrame,InnerSpacing(0,0),MUIA_Background,MUII_ButtonBack,
				MUIA_InputMode,MUIV_InputMode_RelVerify,MUIA_Font,(ULONG)font,
				MUIA_Text_PreParse,(ULONG)"\33c",MUIA_Text_Contents,(ULONG)item.text,TAG_DONE);
		if (item.id!=None) control(item.id)=obj;
		if (obj && item.kind!=U::Label) {
			const bool field=item.kind==U::Entry;
			DoMethod(obj,MUIM_Notify,field ? MUIA_String_Acknowledge : MUIA_Pressed,
			         field ? MUIV_EveryTime : FALSE,application,2,MUIM_Application_ReturnID,key);
		}
		return obj;
	}
	void update() { model.update(*this); }
	Object *staff() { return control(StaffClick); }
	void draw(RastPort &rp)
	{
		auto *obj=staff();
		const auto view=model.window();
		drawStaff(rp,model.settings(),model.bar,_left(obj),_top(obj)-77,_width(obj),pen(1),pen(2),pen(0),&view);
	}
	bool handle(Action action)
	{
		int arg=0;
		if (action==StaffClick) {
			auto *w=(struct Window *)value(requestWindow(),MUIA_Window_Window);
			if (!w) return false;
			arg=model.window().point(w->MouseX-_left(staff()),w->MouseY-_top(staff()));
		} else if (action>=ScoreValue && action<=ScoreValueLast) arg=shiftClick;
		const char *error=model.fields(field(ScoreTranspose),field(ScoreFirst),field(ScoreEnd));
		if (!error) {
			if (action==ScorePrint) print();
			else if (action<ScoreTranspose || action>ScoreEnd) error=model.command(action,arg);
		}
		model.update(*this,error);
		MUI_Redraw(staff(),MADF_DRAWOBJECT);
		return !error;
	}
};
