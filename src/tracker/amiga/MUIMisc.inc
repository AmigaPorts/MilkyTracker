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

	ClassicSlot swatch(int i)
	{
		snprintf(ui.backgrounds[i],sizeof(ui.backgrounds[i]),"2:p%lu",pen(i));
		ui.swatches[i]=bindControl((Object *)NewObject(frameSwitchClass->mcc_Class,NULL,
			NoFrame,InnerSpacing(2,1),MUIA_InputMode,MUIV_InputMode_RelVerify,
			MUIA_CycleChain,TRUE,MUIA_ShowSelState,FALSE,
			MUIA_Background,(ULONG)ui.backgrounds[i],TAG_DONE),Action(Color0+i));
		return {ui.swatches[i],WORD(10+20*i),50,20,12};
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
		return panel.make(10,18,448,45,{
			{field("R",0,false,true,&components),13,20,11,10},
			{field("G",0,false,true,&components),13,30,11,10},
			{field("B",0,false,true,&components),13,40,11,10},
			{ui.rgb[0]=slider(RedLevel,0,15,0,"Red"),24,20,134,10},
			{ui.rgb[1]=slider(GreenLevel,0,15,0,"Green"),24,30,134,10},
			{ui.rgb[2]=slider(BlueLevel,0,15,0,"Blue"),24,40,134,10},
			{ui.colorValues[0]=framed(field("0",0,false,false,font),Raised),158,20,12,10},
			{ui.colorValues[1]=framed(field("0",0,false,false,font),Raised),158,30,12,10},
			{ui.colorValues[2]=framed(field("0",0,false,false,font),Raised),158,40,12,10},
			swatch(0),swatch(1),swatch(2),swatch(3),swatch(4),swatch(5),swatch(6),swatch(7),
			{key(ResetColors,"R\nE\nS",0,0,&small),170,20,22,21},
			{key(UndoColors,"UN\nDO",0,0,&small),170,41,22,21},
			{option(PTKeys,"PTKEY",&captionFont),192,18,37,11},
			{field("PATHS:",0,false,true,&panelFont),231,18,43,11},
			{option(AddPaths,"ADD"),274,18,32,11},{option(RemovePaths,"REM"),306,18,32,11},
			{option(NoteB,"H>B"),192,29,37,11},
			{field("WB:",0,false,true,&panelFont),231,29,21,11},
			{key(WorkbenchOpen,"OPEN",0,0,&panelKeyFont),252,29,43,11},
			{key(WorkbenchClose,"CLOSE",0,0,&panelKeyFont),295,29,43,11},
			{key(Optimize,"OPTIMIZE",0,0,&captionFont),192,40,57,11},
			{option(MouseCursor,"MOUSE2"),249,40,54,11},
			{key(SaveClassicPrefs,"SAVE PREFS",0,0,&panelKeyFont),192,51,76,11},
			{option(EightColumns,"NO16"),268,51,35,11},{option(DepthTwo,"DEP2"),303,51,35,11},
			{choices[0]=key(ArmAll,"CLEAR ALL",0,0,&panelFont),340,18,118,11},
			{choices[1]=key(ArmSong,"CLEAR SONG ONLY",0,0,&panelFont),340,29,118,11},
			{choices[2]=key(ArmQuit,"QUIT",0,0,&panelFont),340,40,118,11},
			{key(ConfirmMisc,"^  CONFIRM  ^",0,0,&small),340,51,118,12}
		},Recessed);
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
