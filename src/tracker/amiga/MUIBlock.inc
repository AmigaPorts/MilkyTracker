// Fixed coordinates are the outer edges of the native frames. The line
// count and scale factor each have a separate inset string gadget.
class BlockPanel
{
	ClassicPanel<44> panel;
	ClassicPanel<1> rowBox, factorBox;
	Object *rows, *factor;
	bool refresh;
	TextFont arrows, interval;
	ULONG locations[5];
	UWORD bits[7][5];

	Object *entry(Action action,WORD x,WORD y,WORD width)
	{
		bool lines=action==SetBlockRows;
		Object *obj=MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,lines?5:3,MUIA_String_Accept,(ULONG)"0123456789",
			MUIA_CycleChain,TRUE,TAG_DONE);
		(lines?rows:factor)=bindControl(obj,action,MUIA_String_Acknowledge,MUIV_EveryTime);
		WORD left=x+(lines?0:2), top=y+1, w=lines?width:16;
		return (lines?rowBox:factorBox).make(x,y,width,9,{{obj,left,top,w,8}},Recessed);
	}

	static Object *button(Action a,const char *label)
	{
		return key(a,label,0,0,&small);
	}

public:
	Object *make()
	{
		// Seven-pixel single and double triangles on the four length keys.
		interval=captionFont;
		interval.tf_XSize=5;
		arrows=small;
		arrows.tf_LoChar='A';
		arrows.tf_HiChar='D';
		arrows.tf_XSize=8;
		arrows.tf_YSize=7;
		arrows.tf_Baseline=6;
		arrows.tf_CharData=bits;
		arrows.tf_CharLoc=locations;
		arrows.tf_Modulo=sizeof(bits[0]);
		for (int i=0;i<5;++i) locations[i]=(ULONG(i*16)<<16)|8;
		for (int y=0;y<7;++y) {
			int d=y<4?3-y:y-3;
			bits[y][0]=(255>>(2*d))<<8;
			bits[y][1]=0xff00<<(2*d);
			bits[y][2]=(0x11*(15>>d))<<8;
			bits[y][3]=(0x11*((15<<d)&15))<<8;
		}
		return panel.make(10,18,448,45,{
			{field("TRK",0,false),10,18,30,11},
			{button(CutTrack,"CUT"),40,18,48,11},{button(CopyTrack,"COPY"),88,18,48,11},
			{button(PasteTrack,"PASTE"),136,18,48,11},{button(SwapTrack,"SWAP"),184,18,48,11},
			{button(InsertTrack,"INS.TR"),234,18,54,11},
			{field("BLK",0,false),10,29,30,11},
			{button(CutBlock,"CUT"),40,29,48,11},{button(CopyBlock,"COPY"),88,29,48,11},
			{button(PasteBlock,"PASTE"),136,29,48,11},{button(SwapBlock,"SWAP"),184,29,48,11},
			{button(DeleteTrack,"DEL.TR"),234,29,54,11},
			{field("TRKS",0,false),288,18,38,11},
			{key(Width4,"4"),326,18,33,11},{key(Width8,"8"),359,18,33,11},
			{key(Width12,"12"),392,18,33,11},{key(Width16,"16"),425,18,33,11},
			{field("LINES",0,false),288,29,46,11},
			{entry(SetBlockRows,336,30,40),334,29,44,11},
			{key(FewerLines,"A",0,0,&arrows),378,29,20,11},
			{key(MoreLines,"B",0,0,&arrows),398,29,20,11},
			{key(TenFewerLines,"C",0,0,&arrows),418,29,20,11},
			{key(TenMoreLines,"D",0,0,&arrows),438,29,20,11},
			{button(Expand,"EXPAND"),10,41,78,11},{entry(SetFactor,90,42,20),88,41,24,11},
			{button(Shrink,"SHRINK"),112,41,78,11},
			{button(GrowLine,"INS.L"),190,41,50,11},{button(RemoveLine,"DEL.L"),240,41,50,11},
			{button(FreeBuffer,"FREE BUF"),290,41,70,11},
			{button(Mark1,"1"),360,41,14,11},{button(Mark2,"2"),374,41,14,11},
			{button(Mark3,"3"),388,41,14,11},{button(Mark4,"4"),402,41,14,11},
			{button(Mark8,"8"),416,41,14,11},{key(Mark16,"16",0,0,&interval),430,41,14,11},
			{button(ClearMarks,"0"),444,41,14,11},
			{button(AppendBlock,"APPEND"),10,52,65,11},{button(AppendDefault,"DF"),75,52,25,11},
			{button(InsertBlock,"INSERT"),100,52,65,11},{button(InsertDefault,"DF"),165,52,25,11},
			{key(RemoveLast,"REMOVE LAST",0,0,&captionFont),190,52,90,11},
			{button(DeleteBlock,"DELETE BLK"),280,52,90,11},
			{button(SplitBlock,"SPLIT"),370,52,44,11},{button(JoinBlock,"JOIN"),414,52,44,11}
		},Recessed);
	}

	bool editing(ULONG active) const
	{
		return ui.page==BlockPage-PlayPage && (active==(ULONG)rows || active==(ULONG)factor);
	}

	Action handle(Action a)
	{
		refresh=true;
		const char *s=(const char *)value(a==SetFactor?factor:rows,MUIA_String_Contents);
		input=atoi(s);
		return a;
	}

	void update(const View &v,const View &old,bool all)
	{
		char s[12];
		if (all || refresh || v.rowCount!=old.rowCount) {
			snprintf(s,sizeof(s),"%d",v.rowCount);
			quiet(rows,MUIA_String_Contents,(ULONG)s);
		}
		if (all || refresh || v.factor!=old.factor) {
			snprintf(s,sizeof(s),"%d",v.factor);
			quiet(factor,MUIA_String_Contents,(ULONG)s);
		}
		refresh=false;
	}
} blockPanel;
