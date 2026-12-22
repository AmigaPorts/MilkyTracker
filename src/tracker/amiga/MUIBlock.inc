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

	Object *entry(const TrackerUI::Item &item)
	{
		const Action action=Action(item.id);
		const MEDNumberField field(item);
		bool lines=action==SetBlockRows;
		Object *obj=MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,field.digits+1,MUIA_String_Accept,(ULONG)"0123456789",
			MUIA_CycleChain,TRUE,TAG_DONE);
		(lines?rows:factor)=bindControl(obj,action,MUIA_String_Acknowledge,MUIV_EveryTime);
		return (lines?rowBox:factorBox).make(item.x+2,item.y+1,item.width-4,item.height-2,
			{{obj,WORD(item.x+field.left),WORD(item.y+field.top),WORD(field.width),8}},Recessed);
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
		for (int y=0;y<7;++y)
			for (int i=0;i<4;++i) bits[y][i]=UWORD(ClassicGlyphs::lengthRow(i,y))<<8;
		return nativeMEDPage(panel,BlockPage,[&](const TrackerUI::Item &item)->Object * {
			using U=TrackerUI;
			const auto action=Action(item.id);
			if (item.kind==U::Label) return field(item.text,0,false);
			if (item.kind==U::Entry) return entry(item);
			if (item.style&U::LengthIcon) {
				static const char *const labels[]={"A","B","C","D"};
				return key(action,labels[action-FewerLines],0,0,&arrows);
			}
			if (item.style&U::ClassicDigits) return key(action,item.text);
			TextFont *face=item.style&U::Tiny ? &interval : item.style&U::Caption ? &captionFont : &small;
			return key(action,item.text,0,0,face);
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
