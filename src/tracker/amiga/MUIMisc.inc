// MISC page. Coordinates include the bevel around each native gadget.
// The three destructive choices share one latch, scoped to this page.
class MiscPanel : private TrackerUIUpdates
{
	ClassicPanel<40> panel;
	Object *choices[3], *options[DepthTwo-AddPaths+1];


	// Six scanlines with a wider B. Supply a native font so MUI still
	// handles foreground, clipping, exposure and colour remapping.
	TextFont components;
	void prepareComponent(const TrackerUI::Item &item)
	{
		static UWORD shapes[6][4];
		const int index=*item.text=='R' ? 0 : *item.text=='G' ? 1 : 2;
		for (int y=0;y<6;++y) {
			const auto *row=item.bitmap->bits+y*2;
			shapes[y][index]=(row[0]<<8)|row[1];
		}
		static ULONG loc['R'-'B'+2];
		loc['R'-'B']=9;
		loc['G'-'B']=(16UL<<16)|9;
		loc[0]=(32UL<<16)|9;
		components=small;
		components.tf_LoChar='B';
		components.tf_HiChar='R';
		components.tf_XSize=9;
		components.tf_YSize=6;
		components.tf_Baseline=5;
		components.tf_CharData=shapes;
		components.tf_CharLoc=loc;
		components.tf_Modulo=sizeof(shapes[0]);
	}

	Object *swatch(int i)
	{
		snprintf(ui.backgrounds[i],sizeof(ui.backgrounds[i]),"2:p%lu",pen(i));
		ui.swatches[i]=bindControl((Object *)NewObject(frameSwitchClass->mcc_Class,NULL,
			NoFrame,InnerSpacing(2,1),MUIA_InputMode,MUIV_InputMode_RelVerify,
			MUIA_CycleChain,TRUE,MUIA_ShowSelState,FALSE,
			MUIA_Background,(ULONG)ui.backgrounds[i],TAG_DONE),Action(Color0+i));
		return ui.swatches[i];
	}

public:
	Object *make()
	{
		ui.palette.armed=None;
		return nativeMEDPage(panel,MiscPage,[&](const TrackerUI::Item &item)->Object * {
			using U=TrackerUI;
			const auto action=Action(item.id);
			if (item.bitmap) prepareComponent(item);
			if (action==None) return field(item.text,0,false,true,item.bitmap ? &components : &panelFont);
			if (action>=Color0 && action<=Color7) return swatch(action-Color0);
			if (action>=RedLevel && action<=BlueLevel)
				return ui.rgb[action-RedLevel]=slider(action,item.range->min,item.range->max,item.range->initial,item.text);
			if (action>=Component0 && action<=Component2)
				return ui.colorValues[action-Component0]=framed(field("0",0,false,false,font),Raised);
			auto *face=item.style&U::Proportional ? (item.style&U::Compact ? &panelKeyFont : &panelFont) :
			           item.style&U::Caption ? &captionFont : &small;
			auto *obj=key(action,item.text,0,0,face);
			if (action>=AddPaths && action<=DepthTwo) options[action-AddPaths]=obj;
			if (action>=ArmAll && action<=ArmQuit) choices[action-ArmAll]=obj;
			return obj;
		});
	}

	void disarm()
	{
		if (ui.palette.armed==None) return;
		ui.palette.armed=None;
		ui.palette.updateChoices(*this);
		textField(ui.warning,"");
	}

	Action handle(Action action)
	{
		if (ui.page!=MiscPage-PlayPage) return None;
		const Action result=miscCommand(ui.palette.armed,action);
		ui.palette.updateChoices(*this);
		textField(ui.warning,ui.palette.warning());
		return result;
	}

	void updateColors() { ui.palette.updateColors(*this); }
	void update(const ClassicOptions &v,const ClassicOptions &old,bool all)
	{
		MEDMiscView::updateOptions(*this,v,all ? nullptr : &old);
	}

private:
	void select(int id,bool on) override
	{
		highlight(id>=ArmAll && id<=ArmQuit ? choices[id-ArmAll] : options[id-AddPaths],on);
	}
	void setLabel(int id,const char *label) override { textField(ui.colorValues[id-Component0],label); }
	void setValue(int id,int level,int) override { quiet(ui.rgb[id-RedLevel],MUIA_Numeric_Value,level); }
};

static MiscPanel miscPanel;
