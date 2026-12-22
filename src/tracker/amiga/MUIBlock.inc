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
		return nativeMEDPage(panel,BlockPage,[&](const TrackerUI::Item &item)->Object * {
			const auto action=Action(item.id);
			if (action==None) return field(item.text,0,false);
			switch (action) {
			case Width4: return key(action,item.text);
			case Width8: return key(action,item.text);
			case Width12: return key(action,item.text);
			case Width16: return key(action,item.text);
			case SetBlockRows: return entry(SetBlockRows,336,30,40);
			case FewerLines: return key(FewerLines,"A",0,0,&arrows);
			case MoreLines: return key(MoreLines,"B",0,0,&arrows);
			case TenFewerLines: return key(TenFewerLines,"C",0,0,&arrows);
			case TenMoreLines: return key(TenMoreLines,"D",0,0,&arrows);
			case SetFactor: return entry(SetFactor,90,42,20);
			case Mark16: return key(action,item.text,0,0,&interval);
			case RemoveLast: return key(action,item.text,0,0,&captionFont);
			default: return key(action,item.text,0,0,&small);
			}
		});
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
