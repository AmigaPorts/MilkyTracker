// MISC page. Coordinates include the bevel around each native gadget.
// The three destructive choices share one latch, scoped to this page.
class MiscPanel
{
	ClassicPanel<40> panel;
	Object *choices[3], *options[DepthTwo-AddPaths+1];
	Action armed=None;

	// Six scanlines with a wider B. Supply a native font so MUI still
	// handles foreground, clipping, exposure and colour remapping.
	TextFont components;
	void prepareComponents()
	{
		static UWORD shapes[6][4]={
			{0xfe00,0x7e00,0xff00,0}, {0xc300,0xc300,0xc180,0},
			{0xc300,0xc000,0xff00,0}, {0xfe00,0xcf00,0xc180,0},
			{0xc600,0xc300,0xc180,0}, {0xc300,0x7e00,0xff00,0}
		};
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

	Object *option(Action action,const char *label,TextFont *face=&panelKeyFont)
	{
		return options[action-AddPaths]=key(action,label,0,0,face);
	}

public:
	Object *make()
	{
		armed=None;
		prepareComponents();
		return nativeMEDPage(panel,MiscPage,[&](const TrackerUI::Item &item)->Object * {
			const auto action=Action(item.id);
			if (action==None) return field(item.text,0,false,true,item.style==TrackerUI::Compact ? &panelFont : &components);
			if (action==ResetColors) return key(action,"R\nE\nS",0,0,&small);
			if (action==UndoColors) return key(action,"UN\nDO",0,0,&small);
			if (action>=Color0 && action<Color0+8) return swatch(action-Color0);
			switch (action) {
			case RedLevel: return ui.rgb[0]=slider(action,item.range->min,item.range->max,item.range->initial,item.text);
			case GreenLevel: return ui.rgb[1]=slider(action,item.range->min,item.range->max,item.range->initial,item.text);
			case BlueLevel: return ui.rgb[2]=slider(action,item.range->min,item.range->max,item.range->initial,item.text);
			case Component0: return ui.colorValues[0]=framed(field("0",0,false,false,font),Raised);
			case Component1: return ui.colorValues[1]=framed(field("0",0,false,false,font),Raised);
			case Component2: return ui.colorValues[2]=framed(field("0",0,false,false,font),Raised);
			case PTKeys: return option(action,item.text,&captionFont);
			case AddPaths: return option(action,item.text);
			case RemovePaths: return option(action,item.text);
			case NoteB: return option(action,item.text);
			case WorkbenchOpen: return key(action,item.text,0,0,&panelKeyFont);
			case WorkbenchClose: return key(action,item.text,0,0,&panelKeyFont);
			case Optimize: return key(action,item.text,0,0,&captionFont);
			case MouseCursor: return option(action,item.text);
			case SaveClassicPrefs: return key(action,item.text,0,0,&panelKeyFont);
			case EightColumns: return option(action,item.text);
			case DepthTwo: return option(action,item.text);
			case ArmAll: return choices[0]=key(action,item.text,0,0,&panelFont);
			case ArmSong: return choices[1]=key(action,item.text,0,0,&panelFont);
			case ArmQuit: return choices[2]=key(action,item.text,0,0,&panelFont);
			default: return key(action,item.text,0,0,&small);
			}
		});
	}

	void disarm()
	{
		if (armed==None) return;
		highlight(choices[armed-ArmAll],false);
		textField(ui.warning,"");
		armed=None;
	}

	Action handle(Action action)
	{
		if (ui.page!=MiscPage-PlayPage) return None;
		Action previous=armed;
		disarm();
		if (action==ConfirmMisc) {
			if (previous==ArmAll) return ClearAllConfirmed;
			if (previous==ArmSong) return ClearSequence;
			if (previous==ArmQuit) return Quit;
		} else if (action!=previous) {
			armed=action;
			highlight(choices[armed-ArmAll],true);
			textField(ui.warning,"Changes will be lost!");
		}
		return None;
	}

	void update(const ClassicOptions &v,const ClassicOptions &old,bool all)
	{
		const bool values[]={v.addPaths,v.removePaths,v.noteB,v.ptKeys,v.eightColumns,v.mouseCursor,v.depthTwo};
		const bool last[]={old.addPaths,old.removePaths,old.noteB,old.ptKeys,old.eightColumns,old.mouseCursor,old.depthTwo};
		for (int i=0;i<=DepthTwo-AddPaths;++i)
			if (all || values[i]!=last[i]) highlight(options[i],values[i]);
	}
};

static MiscPanel miscPanel;
