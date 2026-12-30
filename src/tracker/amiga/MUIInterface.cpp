// Native MUI windows and notifications. Tracker commands run on the application thread.
#include "MUIInterface.h"
#include "MEDWelcome.h"
#include "MEDNavigation.h"
#include "MEDShortcuts.h"
#include "MEDPalette.h"
#include "version.h"
#include "TrackerUI.h"
#include "TrackerPiano.h"
#include "SIPButtons.h"
#include "MidiPage.h"
#include "ControlIDs.h"
#include "ModuleEditor.h"
#include "PatternEditor.h"
#include "MEDInstrumentFields.h"
#include "MEDVolumeEditor.h"
#include "MEDSampleEditor.h"
#include "MEDLiveSynth.h"
#include "MEDPlayCommands.h"
#include "MEDPageState.h"
#include "MEDScoreEditor.h"
#include "MEDSongList.h"
#include "SampleEditor.h"
extern unsigned char milkytracker_help[];
extern unsigned int milkytracker_help_len;
#ifdef SYNTH
#include "SynthEditorModel.h"
#endif
#include <vector>
#include <memory>
#include <algorithm>
#include <string>
#if defined(__amigaos4__) && !defined(__USE_INLINE__)
#define __USE_INLINE__
#endif
#include <cstdio>
#include <cstdlib>
#include <new>
#include <initializer_list>
#include <exec/memory.h>
#include <graphics/modeid.h>
#include <graphics/gfxbase.h>
#include <graphics/gfxmacros.h>
#include <cstring>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#ifndef __amigaos4__
#include <clib/alib_protos.h>
#endif
#include <libraries/asl.h>
#include <intuition/sghooks.h>
#include <libraries/mui.h>
#include <proto/muimaster.h>
#ifdef __MORPHOS__
#include <emul/emulregs.h>
#include <emul/emulinterface.h>
#endif

struct Library *MUIMasterBase = NULL;
#ifdef __amigaos4__
struct MUIMasterIFace *IMUIMaster = NULL;
#endif

namespace MUIInterface
{
static Object *application, *window;
static struct MUI_CustomClass *areaClass;
#ifdef MILKY_MUI_OCTAMED
static struct MUI_CustomClass *frameGroupClass,*frameTextClass,*frameSwitchClass,*frameSliderClass;
namespace { static void drawClassicBorder(Object *obj); }
#endif
enum { KeyCommand=0x30000, MedCommand=0x30800, NoteKey=0x31000, NoteRelease=0x31100 };
static const View *activeView;
static MUI_EventHandlerNode keyboard;
static bool shiftClick;
static bool handleKey(const IntuiMessage *event);
static void renderArea(Object *obj,const View &frame,bool full);

#ifdef MILKY_AMIGA_PPC
static ULONG dispatchArea(struct IClass *cl,Object *obj,Msg msg)
#else
// MUI calls a BOOPSI dispatcher with the class, object and message in A0/A2/A1.
static ULONG dispatchArea(register struct IClass *cl __asm("a0"),
                          register Object *obj __asm("a2"),register Msg msg __asm("a1"))
#endif
{
	if (msg->MethodID==MUIM_HandleEvent) {
		const MUIP_HandleEvent *ev=reinterpret_cast<MUIP_HandleEvent *>(msg);
		// MUI 3.8 passes the message and key but lacks the later ehn field.
		if (obj==keyboard.ehn_Object && handleKey(ev->imsg)) return MUI_EventHandlerRC_Eat;
	}
#ifdef MILKY_MUI_OCTAMED
	// MUI 3.8 can paint the bottom of its minimum-height knob into
	// the next control when redrawing a short proportional gadget.
	const bool clip=msg->MethodID==MUIM_Draw && frameSliderClass &&
	                cl==frameSliderClass->mcc_Class && _height(obj)<12;
	APTR region=clip ? MUI_AddClipping(muiRenderInfo(obj),_left(obj),_top(obj),_width(obj),_height(obj)) : NULL;
#endif
	ULONG result=DoSuperMethodA(cl,obj,msg);
#ifdef MILKY_MUI_OCTAMED
	if (clip) MUI_RemoveClipping(muiRenderInfo(obj),region);
#endif
	if (msg->MethodID==MUIM_Draw) {
		ULONG flags=((struct MUIP_Draw *)msg)->flags;
		if (flags & (MADF_DRAWOBJECT|MADF_DRAWUPDATE)) {
#ifdef MILKY_MUI_OCTAMED
			if (cl!=areaClass->mcc_Class) drawClassicBorder(obj);
			else
#endif
			if (activeView) renderArea(obj,*activeView,(flags&MADF_DRAWOBJECT)!=0);
		}
	}
	return result;
}

static struct MUI_CustomClass *createAreaClass(const char *base)
{
#if !defined(__MORPHOS__)
	return MUI_CreateCustomClass(NULL,(STRPTR)base,NULL,0,(APTR)dispatchArea);
#else
	static const auto entry=[]() -> ULONG {
		return dispatchArea((struct IClass *)REG_A0,(Object *)REG_A2,(Msg)REG_A1);
	};
	static struct EmulLibEntry gate={TRAP_LIB,0,reinterpret_cast<void (*)()>(+entry)};
	return MUI_CreateCustomClass(NULL,(STRPTR)base,NULL,0,(APTR)&gate);
#endif
}

static bool classic,windowed,smallLayout,twoPlanes;
static WORD standardHeight=480;
void setScreenHeight(int height) { standardHeight=height; smallLayout=height==240; }
bool isSmall() { return smallLayout; }
static ULONG palettePens[16];
static bool borrowed[16];
void setWindowed(bool inWindow) { windowed=inWindow; }
static ULONG pen(unsigned i) { return palettePens[i]; }
static Object *pattern;
static struct Screen *classicScreen;
static bool redraw;
static unsigned lastDraw;
static int input,selectedColumn;
int patternColumn() { return selectedColumn; }
int inputValue() { return input; }
static TextFont *font;
static BitMap *meter, *patternBitmap;
static PLANEPTR traceMasks;

static bool startWithMedKeys;
bool initialMedKeys() { return startWithMedKeys; }

void configure(bool standard, bool octamed, bool inWindow, bool medKeys)
{
	startWithMedKeys=medKeys;
	setWindowed(inWindow);
#ifdef MILKY_MUI_OCTAMED
	classic=octamed;
#endif
#ifndef MILKY_MUI_STANDARD
	standard=false;
#endif
	if ((octamed && !classic) || (!classic && !standard)) return;
	MUIMasterBase=OpenLibrary("muimaster.library",19);
#ifdef __amigaos4__
	if (MUIMasterBase) {
		IMUIMaster=(MUIMasterIFace *)GetInterface(MUIMasterBase,"main",1,NULL);
		if (!IMUIMaster) {
			CloseLibrary(MUIMasterBase);
			MUIMasterBase=NULL;
		}
	}
#endif
	if (!MUIMasterBase) std::puts("Cannot open muimaster.library v19.");
}

bool enabled() { return MUIMasterBase!=NULL; }

static void notify(Object *object, ULONG attribute, ULONG value, Action action)
{
	DoMethod(object,MUIM_Notify,attribute,value,application,2,MUIM_Application_ReturnID,action);
}

static Object *button(const char *title)
{
	return MUI_MakeObject(MUIO_Button,(ULONG)title,TAG_DONE);
}

static Object *cycle(const void *labels, unsigned initial)
{
	return MUI_NewObject(MUIC_Cycle,MUIA_Cycle_Entries,(ULONG)labels,
	                     MUIA_Cycle_Active,initial,TAG_DONE);
}

static ULONG value(Object *object, ULONG attr)
{
	ULONG result = 0;
	GetAttr(attr,object,&result);
	return result;
}

// A window shares the desktop colour map. Never load a private palette
// into the public screen, even for the low-colour classic layout.
static void mapColors(UWORD *palette,int count)
{
	if (!windowed) {
		if (twoPlanes) {
			// Reserve the desktop contrast pairs and fold the signal pens
			// onto them. The full eight MED colours stay in the document.
			static const UBYTE classicPens[]={0,1,2,3,2,0,1,1,2,2,3,3,3,1,1,1};
			// Standard pens 0..3 are face, background, text and shadow.
			static const UBYTE standardPens[]={0,1,2,3,2,3,0,1,0,2,2,3,1,1,1,2};
			const UBYTE *reduced=classic ? classicPens : standardPens;
			LoadRGB4(&classicScreen->ViewPort,palette,4);
			for (int i=0;i<16;++i) palettePens[i]=reduced[i];
			return;
		}
		LoadRGB4(&classicScreen->ViewPort,palette,count);
		for (int i=0;i<count;++i) palettePens[i]=i;
		return;
	}
	ColorMap *map=classicScreen->ViewPort.ColorMap;
	for (int i=0;i<count;++i) {
		if (borrowed[i]) ReleasePen(map,palettePens[i]);
		ULONG r=(palette[i]>>8)*0x11111111UL,g=((palette[i]>>4)&15)*0x11111111UL,b=(palette[i]&15)*0x11111111UL;
		LONG index=ObtainBestPenA(map,r,g,b,NULL);
		borrowed[i]=index>=0;
		palettePens[i]=index>=0?index:FindColor(map,r,g,b,-1);
	}
}

static bool editorScreen(UWORD *pens,UWORD *palette,int height)
{
	if (windowed) classicScreen=LockPubScreen(NULL);
	else classicScreen=OpenScreenTags(NULL,SA_Pens,(ULONG)pens,
#ifndef MILKY_AMIGA_PPC
		SA_DisplayID,height==256?HIRES_KEY:(smallLayout?LORES_KEY:HIRESLACE_KEY),
#endif
		SA_Width,smallLayout?320:640,SA_Height,height,SA_Depth,twoPlanes?2:4,SA_Type,CUSTOMSCREEN,
		SA_Quiet,TRUE,SA_ShowTitle,FALSE,SA_Title,(ULONG)MILKYTRACKER_VERSION_STRING,TAG_DONE);
	if (!classicScreen) return false;
	memset(borrowed,0,sizeof(borrowed));
	mapColors(palette,16);
	return true;
}

static Object *scrollable(Object *contents)
{
	Object *page=MUI_NewObject(MUIC_Virtgroup,InnerSpacing(0,0),Child,(ULONG)contents,TAG_DONE);
	if (!page) { MUI_DisposeObject(contents); return NULL; }
	Object *group=MUI_NewObject(MUIC_Scrollgroup,MUIA_Scrollgroup_Contents,(ULONG)page,TAG_DONE);
	if (!group) MUI_DisposeObject(page);
	return group;
}

static bool show(Object *contents, const char *title, struct Screen *target=NULL)
{
	if (!contents) return false;
	const bool fullscreen=target && !windowed;
	const int width=smallLayout?320:640, height=classic?256:standardHeight;
	const bool scroll=target && windowed && (target->Width<width+20 || target->Height<height+32);
	if (scroll && !(contents=scrollable(contents))) return false;
	window = MUI_NewObject(MUIC_Window,
		target ? MUIA_Window_Screen : TAG_IGNORE,(ULONG)target,
		fullscreen || scroll ? MUIA_Window_Width : TAG_IGNORE,scroll?MUIV_Window_Width_Screen(96):width,
		fullscreen || scroll ? MUIA_Window_Height : TAG_IGNORE,scroll?MUIV_Window_Height_Screen(94):height,
		MUIA_Window_Borderless,fullscreen,
		MUIA_Window_Backdrop,fullscreen,
		MUIA_Window_DragBar,!fullscreen,
		MUIA_Window_CloseGadget,!fullscreen,
		MUIA_Window_DepthGadget,!fullscreen,
		MUIA_Window_SizeGadget,scroll,
		MUIA_Window_NoMenus,fullscreen,
		fullscreen ? TAG_IGNORE : MUIA_Window_Title,(ULONG)title,
		MUIA_Window_RootObject,(ULONG)contents,TAG_DONE);
	if (!window) { MUI_DisposeObject(contents); return false; }
	application = MUI_NewObject(MUIC_Application,
		MUIA_Application_Title,(ULONG)"MilkyTracker",
		MUIA_Application_Base,(ULONG)"MILKYTRACKER",
		MUIA_Application_Window,(ULONG)window,TAG_DONE);
	if (!application) { MUI_DisposeObject(window); window=NULL; return false; }
	notify(window,MUIA_Window_CloseRequest,TRUE,Quit);
	SetAttrs(window,MUIA_Window_Open,TRUE,TAG_DONE);
	return value(window,MUIA_Window_Open) != 0;
}

static void closeWindow()
{
	activeView=NULL;
	if (keyboard.ehn_Object) {
		DoMethod(window,MUIM_Window_RemEventHandler,&keyboard);
		keyboard={};
	}
	if (application) {
		SetAttrs(window,MUIA_Window_Open,FALSE,TAG_DONE);
		MUI_DisposeObject(application);
	}
	window = application = NULL;
#ifdef MILKY_MUI_OCTAMED
	for (auto *frame:{&frameGroupClass,&frameTextClass,&frameSwitchClass,&frameSliderClass}) {
		if (*frame) MUI_DeleteCustomClass(*frame);
		*frame=NULL;
	}
#endif
	if (areaClass) { MUI_DeleteCustomClass(areaClass); areaClass=NULL; }
	pattern = NULL;
	if (patternBitmap) { WaitBlit(); FreeBitMap(patternBitmap); patternBitmap=NULL; }
	if (meter) { WaitBlit(); FreeBitMap(meter); meter=NULL; }
	if (traceMasks) {
		WaitBlit();
		FreeRaster(traceMasks,ClassicTrace::Width,ClassicTrace::Height*ClassicMeters::Channels);
		traceMasks=NULL;
	}
	if (classicScreen) {
		if (windowed) {
			for (int i=0;i<16;++i)
				if (borrowed[i]) ReleasePen(classicScreen->ViewPort.ColorMap,palettePens[i]);
			UnlockPubScreen(NULL,classicScreen);
		} else CloseScreen(classicScreen);
		classicScreen=NULL;
	}
	if (font) { CloseFont(font); font=NULL; }
}

bool setup(char **screens, const char **drivers, const char **mixers,
           unsigned &screen, unsigned &driver, unsigned &mixer)
{
	Object *screenCycle = cycle(screens,screen);
	Object *driverCycle = cycle(drivers,driver);
	Object *mixCycle = cycle(mixers,mixer);
	Object *run = button("_Run"), *quit = button("_Cancel");
	Object *contents = MUI_NewObject(MUIC_Group,
		Child,(ULONG)screenCycle,Child,(ULONG)driverCycle,Child,(ULONG)mixCycle,
		Child,(ULONG)MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
			Child,(ULONG)run,Child,(ULONG)quit,TAG_DONE),TAG_DONE);
	bool accepted = false;
	if (show(contents,"MilkyTracker setup")) {
		notify(run,MUIA_Pressed,FALSE,Run);
		notify(quit,MUIA_Pressed,FALSE,Quit);
		for (;;) {
			ULONG signals = 0;
			ULONG id = DoMethod(application,MUIM_Application_NewInput,&signals);
			if (id == Run) {
				screen = value(screenCycle,MUIA_Cycle_Active);
				driver = value(driverCycle,MUIA_Cycle_Active);
				mixer = value(mixCycle,MUIA_Cycle_Active);
				accepted = true;
				break;
			}
			if (id == Quit || id == MUIV_Application_ReturnID_Quit) break;
			if (signals && (Wait(signals | SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C)) break;
		}
	}
	closeWindow();
	return accepted;
}

static struct Window *nativeWindow()
{
	return window ? (struct Window *)value(window,MUIA_Window_Window) : NULL;
}

bool isClassic() { return classic; }
bool selectMEDSong(const MEDSongList &songs,int &index)
{
	index=-1;
	if (!songs.multiple()) return true;
	Object *list=MUI_NewObject(MUIC_List,InputListFrame,MUIA_Font,(ULONG)font,
		MUIA_List_ConstructHook,MUIV_List_ConstructHook_String,
		MUIA_List_DestructHook,MUIV_List_DestructHook_String,TAG_DONE);
	Object *view=MUI_NewObject(MUIC_Listview,MUIA_Listview_List,(ULONG)list,
		MUIA_FixWidth,smallLayout?264:304,MUIA_FixHeight,100,TAG_DONE);
	Object *accept=button("_Import"), *cancel=button("_Cancel");
	Object *root=MUI_NewObject(MUIC_Group,Child,(ULONG)view,
		Child,(ULONG)MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
			Child,(ULONG)accept,Child,(ULONG)cancel,TAG_DONE),TAG_DONE);
	if (!root) { message("Cannot create song list."); return false; }
	Object *dialog=MUI_NewObject(MUIC_Window,MUIA_Window_Screen,(ULONG)classicScreen,
		MUIA_Window_Title,(ULONG)"Import one MED song",MUIA_Window_SizeGadget,FALSE,
		MUIA_Window_RootObject,(ULONG)root,TAG_DONE);
	if (!dialog) { MUI_DisposeObject(root); message("Cannot create song window."); return false; }
	DoMethod(application,OM_ADDMEMBER,(ULONG)dialog);
	notify(dialog,MUIA_Window_CloseRequest,TRUE,Quit);
	notify(accept,MUIA_Pressed,FALSE,Run);
	notify(cancel,MUIA_Pressed,FALSE,Quit);
	notify(view,MUIA_Listview_DoubleClick,TRUE,Run);
	for (const auto &label : songs.labels)
		DoMethod(list,MUIM_List_InsertSingle,(ULONG)label.c_str(),MUIV_List_Insert_Bottom);
	SetAttrs(list,MUIA_List_Active,0,TAG_DONE);
	SetAttrs(window,MUIA_Window_Sleep,TRUE,TAG_DONE);
	SetAttrs(dialog,MUIA_Window_Open,TRUE,TAG_DONE);
	const bool opened=value(dialog,MUIA_Window_Open);
	while (opened) {
		ULONG signals=0;
		ULONG id=DoMethod(application,MUIM_Application_NewInput,&signals);
		if (id==Run) {
			ULONG active=value(list,MUIA_List_Active);
			if (active<songs.labels.size()) { index=active; break; }
		}
		if (id==Quit || id==MUIV_Application_ReturnID_Quit) break;
		if (signals && (Wait(signals|SIGBREAKF_CTRL_C)&SIGBREAKF_CTRL_C)) break;
	}
	SetAttrs(dialog,MUIA_Window_Open,FALSE,TAG_DONE);
	DoMethod(application,OM_REMMEMBER,(ULONG)dialog);
	MUI_DisposeObject(dialog);
	SetAttrs(window,MUIA_Window_Sleep,FALSE,MUIA_Window_Activate,TRUE,TAG_DONE);
	redraw=true;
	if (!opened) message("Cannot open song list.");
	return index>=0;
}

MEDSaveScope chooseMEDSaveScope(bool all)
{
	// MorphOS declares the requester arguments as mutable STRPTRs.
	char title[]="MilkyTracker";
	char choices[]="_Current|_All|_Cancel", current[]="_Current|_Cancel";
	char question[]="Which MED songs to save?\nInstruments are shared.";
	char warning[]="Can't preserve all MED songs.";
	LONG choice=MUI_RequestA(application,window,0,title,
		all ? choices : current,all ? question : warning,NULL);
	return choice==1 ? MEDSaveScope::CurrentSong : choice==2 ? MEDSaveScope::AllSongs : MEDSaveScope::Cancel;
}

static Object *requestWindow();

bool confirm(const char *message)
{
	return MUI_RequestA(application,requestWindow(),0,"MilkyTracker","_Yes|_No",(STRPTR)message,NULL)==1;
}
void message(const char *text)
{
	MUI_RequestA(application,requestWindow(),0,"MilkyTracker","_OK",(STRPTR)text,NULL);
}

static const char *requestPath(Object *owner,const char *title,bool save,bool drawer=false)
{
	static char directory[512], path[768];
	TagItem tags[]={{ASLFR_Window,value(owner,MUIA_Window_Window)},{ASLFR_TitleText,(ULONG)title},
		{ASLFR_InitialDrawer,(ULONG)directory},{ASLFR_DoSaveMode,ULONG(save)},
		{ASLFR_DrawersOnly,ULONG(drawer)},{ASLFR_SleepWindow,TRUE},{ASLFR_RejectIcons,TRUE},{TAG_DONE,0}};
	auto *req=(struct FileRequester *)MUI_AllocAslRequest(ASL_FileRequest,tags);
	if (!req) { message("Cannot open the native file requester."); return ""; }
	path[0]=0;
	if (MUI_AslRequest(req,NULL) && strlen((const char *)req->fr_Drawer)<sizeof(directory)) {
		strcpy(directory,(const char *)req->fr_Drawer);
		strcpy(path,directory);
		if (!drawer && !AddPart(path,req->fr_File,sizeof(path))) path[0]=0;
	}
	MUI_FreeAslRequest(req);
	return path;
}

static void transportHelp(Object *obj,Action action)
{
	if (!obj) return;
	if (action==Play) SetAttrs(obj,MUIA_ShortHelp,(ULONG)"Shift-click to record from the start of the song",TAG_DONE);
	if (action==PlayBlock) SetAttrs(obj,MUIA_ShortHelp,(ULONG)"Shift-click to record the current block",TAG_DONE);
}

#include "MUILibrary.inc"
#include "MUIScore.inc"
#include "MUISampleGraph.inc"
#include "MUISynthGraph.inc"
#ifdef MILKY_MUI_OCTAMED
#include "MUIClassic.inc"
#endif
#ifdef MILKY_MUI_STANDARD
#include "MUIStandard.inc"
#else
int gridRows() { return GridRows; }
#endif

#include "MUISections.inc"
static Object *requestWindow() { return (sections.tables || sections.libraryActive() || sections.scoreActive() || sections.transposeActive()) ? sections.nativeWindow() : window; }
static NativeLibrary &activeLibrary()
{
#ifdef MILKY_MUI_OCTAMED
	if (classic) return sampleList;
#endif
	return sections.library;
}
const PatternEdit &patternEdit() { return sections.edit; }
const MEDBlockMenu &blockSelection() { return sections.block; }
void openScore(ModuleEditor &module,Preferences &prefs,MEDPageState &state,bool entry)
{
	if (sections.active()) return;
	sections.score.reset(new StandardScore(state,module,entry));
	sections.open(TrackerSection::Score,module,prefs,nullptr);
}
void openEdit(ModuleEditor &module,Preferences &prefs,const EditView &view)
{
	if (sections.active()) return;
	sections.keyEditor.reset(new StandardEdit(view));
	sections.open(TrackerSection::MEDEdit,module,prefs,nullptr);
}
bool editActive() { return sections.active() && sections.keyEditor!=nullptr; }
void openTables(ModuleEditor &module,Preferences &prefs)
{
	if (sections.active()) return;
	sections.tables.reset(new StandardTables(module));
	sections.open(TrackerSection::MEDTables,module,prefs,nullptr);
}
void applyWaveBank(Action action)
{
	if (sections.tables) sections.tables->handle(action,sections.nativeWindow());
}
void openSampleTools(ModuleEditor &module,Preferences &prefs,PlayerController &player)
{
	if (sections.active()) return;
	sections.sampleTools.reset(new StandardSampleTools(module,player,prefs.octave));
	sections.open(TrackerSection::MEDSample,module,prefs,nullptr);
}
bool sampleToolsChangeAudio(Action action)
{
	return sections.sampleTools && sections.sampleTools->model.changesAudio(action);
}
void applySampleTools(Action action)
{
	if (sections.sampleTools) sections.sampleTools->handle(action,sections.nativeWindow());
}
void openFiles(ModuleEditor &module,Preferences &prefs,MEDFileDialog &files,ClassicOptions &options)
{
	if (sections.active()) return;
	sections.files.reset(new StandardFiles(files,options));
	sections.open(TrackerSection::MEDFiles,module,prefs,nullptr);
}
void openPlay(ModuleEditor &module,Preferences &prefs,PlayerController &player)
{
	if (sections.active()) return;
	sections.play.reset(new StandardPlay(module,player));
	sections.open(TrackerSection::MEDPlay,module,prefs,nullptr);
}
void openMisc(ModuleEditor &module,Preferences &prefs,ClassicOptions &options)
{
	if (sections.active()) return;
	sections.misc.reset(new StandardMisc(module,options));
	sections.open(TrackerSection::MEDMisc,module,prefs,nullptr);
}
void refreshEdit(const EditView &view)
{
	sections.keyEditor->view=view;
	sections.keyEditor->update();
}
void openTranspose(ModuleEditor &module,Preferences &prefs,MEDPageState &state)
{
	if (sections.active()) return;
	sections.transpose.reset(new StandardTranspose(state,module));
	sections.open(TrackerSection::MEDTranspose,module,prefs,nullptr);
}
void openVolume(ModuleEditor &module,Preferences &prefs,MEDPageState &state,PlayerController &player)
{
	if (sections.active()) return;
	sections.volume.reset(new StandardVolume(state,module,player));
	sections.open(TrackerSection::Volume,module,prefs,nullptr);
}
void openBlockMenu(ModuleEditor &module,Preferences &prefs,const MEDBlockMenu &menu)
{
	if (sections.active()) return;
	sections.block=menu;
	sections.open(TrackerSection::Block,module,prefs,nullptr);
}
void openInstrumentFields(ModuleEditor &module,Preferences &prefs,MEDPageState &state,PlayerController &player,Action key)
{
	if (sections.active()) return;
	std::unique_ptr<MEDInstrumentFields> page(new MEDInstrumentFields(state,module,player,key));
	sections.open(TrackerSection::Instrument,module,prefs,nullptr,std::move(page));
}
void openSection(TrackerSection section,ModuleEditor &module,Preferences &prefs,const char *driver)
{
	sections.open(section,module,prefs,driver);
}

#ifdef SYNTH
#include "MUISynth.inc"
#endif
void transferMessage()
{
#ifdef SYNTH
	synth.transferMessage();
#endif
}

void editSynth(ModuleEditor &module,PlayerMaster &master,Action action)
{
#ifdef SYNTH
	synth.open(module,master,action);
#else
	message("Synth editing was disabled at build time.");
#endif
}


const char *instrumentName()
{
#ifdef MILKY_MUI_OCTAMED
	if (classic) return instrumentPanel.name();
#endif
	return "";
}

const char *annotationText()
{
	if (sections.transposeActive()) return sections.transpose->annotation();
#ifdef MILKY_MUI_OCTAMED
	if (classic) return transposePanel.annotation();
#endif
	return "";
}

static bool enteringText()
{
	const ULONG active=value(window,MUIA_Window_ActiveObject);
	if (!active) return false;
#ifdef MILKY_MUI_STANDARD
	if (!classic) return active==(ULONG)normal.find(LISTBOX_SONGTITLE);
#endif
#ifdef MILKY_MUI_OCTAMED
	if (classic) return classicEditing(active);
#endif
	return false;
}

bool acceptsNotes()
{
	if (!activeView || sections.active() || enteringText()) return false;
#ifdef SYNTH
	if (synth.active()) return false;
#endif
	return true;
}

static bool handleKey(const IntuiMessage *event)
{
	static MEDKeys::PTKeyboard pt;
	if (event && event->Class==IDCMP_RAWKEY) {
		if (sections.tables && event->Code<128 && !(event->Qualifier & (8|48|192))) {
			const Action edit=sections.tables->model.shortcut(event->Code,event->Qualifier&3);
			if (edit!=None) {
				DoMethod(application,MUIM_Application_ReturnID,MedCommand+edit);
				return true;
			}
		}
		const bool samplePick=sections.sampleTools && sections.sampleTools->model.picking();
		if (samplePick || (sections.transposeActive() && sections.transpose->picking())) {
			const int note=MEDKeys::noteOffset(event->Code);
			if (note>=0 || event->Code==0x45) {
				DoMethod(application,MUIM_Application_ReturnID,note>=0 ? NoteKey+note : MedCommand+CancelNotePick);
				return true;
			}
			if (samplePick && (event->Code==0x50 || event->Code==0x51)) {
				DoMethod(application,MUIM_Application_ReturnID,MedCommand+(event->Code==0x50 ? Octave12 : Octave23));
				return true;
			}
		}
	}
	if ((sections.libraryActive() || sections.scoreActive() || sections.transposeActive()) &&
	    event && event->Class==IDCMP_RAWKEY) {
		if (event->Code==0x45) {
			sections.closePanel();
			return true;
		}
		return sections.libraryActive() && activeView && activeView->medKeys && (event->Qualifier & 48) &&
		       !(event->Qualifier & (3|8|192)) && sections.library.shortcut(event->Code);
	}
	if (event && sections.sampleTools && sections.sampleTools->model.live())
		return NativeRecorder::input(event,sections.sampleTools->model.graph().mode);
	if (event && event->Class==IDCMP_MOUSEBUTTONS && sections.tables && sections.tables->press(*event))
		return true;
	if (event && event->Class==IDCMP_MOUSEBUTTONS && sections.sampleTools && sections.sampleTools->press(*event))
		return true;
	if (event && event->Class==IDCMP_MOUSEBUTTONS && event->Code==SELECTDOWN) {
		pt.reset();
		shiftClick=(event->Qualifier & (IEQUALIFIER_LSHIFT|IEQUALIFIER_RSHIFT))!=0;
	}
#ifdef MILKY_MUI_OCTAMED
	if (event && classic && activeView && ui.shows(SamplePage) && !sections.active() &&
	    activeView->pcm.mode!=MEDRecorder::Idle) {
		const auto mode=activeView->pcm.mode;
		return NativeRecorder::input(event,mode);
	}
	if (event && event->Class==IDCMP_MOUSEBUTTONS && classic && activeView &&
	    ui.shows(SamplePage) && !sections.active() && samplePanel.button(*event,activeView->pcm)) return true;
#endif
	if (!event || event->Class!=IDCMP_RAWKEY || !acceptsNotes()) return false;
#ifdef MILKY_MUI_OCTAMED
	if (classic && ui.shows(LiveSynthPage) && activeView->live.count &&
	    event->Code<128 && !(event->Qualifier & (8|48|192))) {
		Action edit=activeView->live.shortcut(event->Code,event->Qualifier&3,activeView->entry);
		if (edit!=None) {
			DoMethod(application,MUIM_Application_ReturnID,MedCommand+edit);
			return true;
		}
	}
	if (classic && ui.shows(SampleList) && activeView->medKeys && (event->Qualifier & 48) &&
	    !(event->Qualifier & (3|8|192)) && sampleList.shortcut(event->Code)) return true;
#endif
	if (activeView->medKeys && activeView->editing.alpha && !(event->Qualifier & (3|8|48|192))) {
		const Action selection=MEDKeys::alphaKey(event->Code);
		if (selection!=None) {
			if (!(event->Qualifier&IEQUALIFIER_REPEAT))
				DoMethod(application,MUIM_Application_ReturnID,MedCommand+selection);
			return true;
		}
	}
	if (activeView->chord && activeView->entry && (event->Code&128)) {
		int note=MEDKeys::noteOffset(event->Code&127);
		if (note>=0) {
			DoMethod(application,MUIM_Application_ReturnID,NoteRelease+note);
			return true;
		}
	}
	Action action=None;
	if (activeView->options.ptKeys)
		action=pt.lookup(event->Code,event->Qualifier,activeView->playing);
	else pt.reset();
	const bool ptAction=action!=None;
	if (!ptAction) action=MEDKeys::lookup(event->Code,event->Qualifier,classic);
	if (!ptAction && activeView->medKeys && event->Code<128) {
		const auto &e=activeView->editing;
		Action field=None;
		if (!classic && e.column && !(event->Qualifier & (3|8|48|192))) {
			int digit=MEDKeys::digit(event->Code);
			if (e.column==3 && digit<0)
				for (int i=22;i<26;++i) if (MEDKeys::letters[i]==event->Code) digit=i+10;
			if (event->Code==0x46) digit=0;
			if (digit>=0) field=Action(FieldDigit0+digit);
		}
#ifdef MILKY_MUI_OCTAMED
		if (classic && e.column && ui.shows(PatternPage) && !activeView->trans.picking)
			field=MEDKeys::fieldKey(event->Code,event->Qualifier);
#endif
		if (field!=None) action=field;
		else if (event->Code==0x40 && !(event->Qualifier & (3|8|48|192)))
			action=MEDKeys::spaceKey(e.spaceDelete,activeView->playing,e.column);
		else if (!(event->Qualifier & (3|8|48|192))) {
			if (action==None) action=MEDKeys::keypad(event->Code,e.instrumentPad,e.map2);
		}
	}
	if (action==None) return false;
	// Keep the panel and sequence shortcuts available in the classic layout.
	if (!ptAction && !activeView->medKeys && !(classic && (event->Qualifier&IEQUALIFIER_CONTROL) &&
	    ((action>=PlayPage && action<=RangePage) || action==MidiSettings || (action>=FirstOrder && action<=InsertAdvance) ||
	     (action>=InsertOrder && action<=DecBlock)))) return false;
	// Never let key repeat retrigger transport or destructive clipboard operations.
	if (!(event->Qualifier&IEQUALIFIER_REPEAT) || action==CursorUp || action==CursorDown ||
	    action==CursorLeft || action==CursorRight || action==FieldLeft || action==FieldRight ||
	    action==PrevOrder || action==NextOrder ||
	    action==PrevInstrument || action==NextInstrument)
		DoMethod(application,MUIM_Application_ReturnID,MedCommand+action);
	return true;
}

bool openInterface(bool welcome,bool classicLayout,bool depthTwo,const bool *effects)
{
	twoPlanes=!windowed && depthTwo;
	areaClass=createAreaClass(MUIC_Rectangle);
	if (!areaClass) return false;
	bool ok=false;
#ifdef MILKY_MUI_OCTAMED
	if (classic) ok=openClassic(welcome,effects);
#endif
#ifdef MILKY_MUI_STANDARD
	if (!classic) ok=openStandard(classicLayout);
#endif
	if (!ok) {
		closeWindow();
		std::puts("Could not open the native MUI screen.");
		return false;
	}
	struct Window *w=nativeWindow();
	ScreenToFront(w->WScreen);
	ActivateWindow(w);
	// A single native window handler sees raw keypad and modifier combinations
	// before MUI navigation. Unhandled keys still go to the active gadget.
	keyboard.ehn_Object=pattern;
#ifdef MILKY_MUI_STANDARD
	if (!classic) keyboard.ehn_Object=normal.find(PATTERN_EDITOR);
#endif
	keyboard.ehn_Class=areaClass->mcc_Class;
	keyboard.ehn_Events=IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS;
	keyboard.ehn_Priority=10;
	DoMethod(window,MUIM_Window_AddEventHandler,&keyboard);
	DoMethod(window,MUIM_Notify,MUIA_Window_InputEvent,(ULONG)"control q",application,2,MUIM_Application_ReturnID,KeyCommand+Quit);
	// Use native input expressions so MUI keeps ownership of the window
	// events. String fields and subwindows handle their own keystrokes.
	for (const auto &key:TrackerInputKeys::keys()) {
		int note=TrackerInputKeys::noteOffset(key.id);
		if (note>=0)
			DoMethod(window,MUIM_Notify,MUIA_Window_InputEvent,(ULONG)key.plain,application,2,MUIM_Application_ReturnID,NoteKey+note);
	}
	static const struct { const char *key; Action action; } keys[]={
		{"up",CursorUp},{"down",CursorDown},{"left",CursorLeft},{"right",CursorRight},
		{"delete",EraseNote},{"control z",Undo},{"control y",Redo},
		{"control s",Save},{"control o",Open},{"space",ToggleEntry}
	};
	for (const auto &k:keys)
		DoMethod(window,MUIM_Notify,MUIA_Window_InputEvent,(ULONG)k.key,application,2,MUIM_Application_ReturnID,KeyCommand+k.action);
	redraw=true;
	return true;
}

void waitFrame()
{
#ifdef MILKY_AMIGA_PPC
	WaitTOF();
#else
	// A native refresh may already have crossed vertical blank. Charge
	// that frame to the refresh instead of waiting through another one.
	static ULONG last=0;
	const volatile struct GfxBase *gfx=reinterpret_cast<struct GfxBase *>(GfxBase);
	if (last==gfx->VBCounter) WaitTOF();
	last=gfx->VBCounter;
#endif
}

Action poll()
{
#ifdef SYNTH
	if (synth.active()) synth.updateStatus();
#endif
	ULONG signals=0;
	ULONG id=DoMethod(application,MUIM_Application_NewInput,&signals);
	if (id==Quit || id==MUIV_Application_ReturnID_Quit || (SetSignal(0,SIGBREAKF_CTRL_C)&SIGBREAKF_CTRL_C))
		return Quit;
	if (sections.active()) {
		sections.focusInstrumentField();
		sections.updateMidi();
		if (!id && sections.tables) sections.tables->motion(sections.nativeWindow());
		if (!id && sections.sampleTools) return sections.sampleTools->poll(sections.nativeWindow());
	}
#ifdef MILKY_MUI_OCTAMED
	if (classic && !id) {
		if (activeView && activeView->pcm.mode!=MEDRecorder::Idle) {
			auto *w=nativeWindow();
			if (!w || !(w->Flags&WFLG_WINDOWACTIVE)) return PCMCancel;
		}
		samplePanel.motion();
	}
#endif
	if (!id) return None;
	if (sections.active()) {
		Action action=sections.handle(id);
#ifdef MILKY_MUI_OCTAMED
		if (classic && (action==LoadSample || action==SaveSample ||
		                action==LoadInstrument || action==SaveInstrument))
			return classicAction(FilePage,action);
#endif
		return action;
	}
#ifdef SYNTH
	if (synth.active()) return synth.handle(id);
#endif
	if (classic) redraw=true;
	if (id>=KeyCommand) {
		if (enteringText()) return None;
		if (id>=NoteRelease && id<NoteRelease+24) {
			input=id-NoteRelease;
			return ChordReleased;
		}
		const bool med=activeView && activeView->medKeys;
		const bool shortcut=id>=MedCommand && id<NoteKey;
		const Action key=id>=NoteKey ? EnterNote : Action(id-(shortcut?MedCommand:KeyCommand));
		if (key==Quit) return Quit;
		if (!shortcut && key==ToggleEntry && activeView && activeView->options.ptKeys) return None;
		if (med && !shortcut && (key==ToggleEntry || key==EraseNote ||
		    (key>=CursorUp && key<=CursorRight))) return None;
		if (key==EnterNote) {
			if (!classic && med && activeView && (activeView->editing.alpha || activeView->editing.column)) return None;
			input=id-NoteKey;
		}
#ifdef MILKY_MUI_OCTAMED
		if (classic) {
			if (key==Open || key==Save) return classicAction(FilePage,key);
			if (key==EnterNote && (ui.last.trans.picking || (ui.shows(SamplePage) && ui.last.pcm.picking)))
				return EnterNote;
			if (!shortcut && key==EnterNote && med && (ui.last.editing.column || ui.last.editing.alpha))
				return None;
			if (!med && !shortcut && !ui.last.entry && !ui.shows(EditPage)) return None;
			if ((ui.shows(SampleList) || ui.shows(FilePage) || ui.shows(LiveSynthPage) || ui.shows(SamplePage)) && key==EnterNote) return None;
			return classicAction(key);
		}
#endif
		return key;
	}
#ifdef MILKY_MUI_OCTAMED
	if (classic && id==SampleFilter && shiftClick) return classicAction(WriteFilter);
	if (classic) return id<Quit ? classicAction(recordingAction(Action(id),shiftClick,input)) : None;
#endif
#ifdef MILKY_MUI_STANDARD
	return standardAction(id);
#else
	return None;
#endif
}

void workbench(bool open)
{
	if (windowed) {
		message("Workbench controls require a private screen.");
		return;
	}
	if (open) {
		if (!OpenWorkBench()) message("Could not open Workbench.");
	} else if (confirm("Close the Workbench screen?") && !CloseWorkBench())
		message("Workbench is still in use.");
}

void readEffects(bool *effects)
{
#ifdef MILKY_MUI_OCTAMED
	if (classic) memcpy(effects,ui.effects,sizeof(ui.effects));
#endif
}

bool showEffect(Action effect)
{
#ifdef MILKY_MUI_OCTAMED
	return classic && effect>=History && effect<=Trace && ui.effects[effect-History] &&
	       (effect==History || ui.shows(PatternPage));
#else
	(void)effect;
	return false;
#endif
}

bool showScopes()
{
#ifdef MILKY_MUI_STANDARD
	return !classic && normal.scopesShown();
#else
	return false;
#endif
}

bool showPeaks()
{
#ifdef MILKY_MUI_STANDARD
	return !classic && normal.peaksShown();
#else
	return false;
#endif
}

bool needsUpdate(unsigned now,bool playing,bool edited)
{
	// Modal sections own the active window while the main editor sleeps.
	if (edited && sections.transposeActive()) sections.transpose->update();
	struct Window *w=nativeWindow();
	if (!w || !(w->Flags&WFLG_WINDOWACTIVE)) { redraw=true; return false; }
	// Draw the last frame on stop even if it falls inside the throttle
	// interval. Idle screens need no repeated pattern formatting.
	static bool lastPlaying=false;
	if (!redraw && !edited && playing==lastPlaying && (!playing || now-lastDraw<(classic?50:15))) return false;
	lastPlaying=playing;
	lastDraw=now;
	return true;
}

static void renderArea(Object *obj,const View &v,bool all)
{
	struct RastPort rp=*_rp(obj);
	SetFont(&rp,font);
	SetDrMd(&rp,JAM2);
	if (sections.tables && obj==sections.tables->graph) { sections.tables->paint(rp); return; }
	if (sections.sampleTools && obj==sections.sampleTools->graph) { sections.sampleTools->paint(rp,all); return; }
	if (sections.scoreActive() && obj==sections.score->staff()) { sections.score->draw(rp); return; }
#ifdef MILKY_MUI_OCTAMED
	if (classic) {
		if (obj==ui.scope) paintScope(rp,v,all);
		else if (obj==samplePanel.graph) samplePanel.paint(rp,v.pcm,all);
		else if (obj==livePanel.graph[0] || obj==livePanel.graph[1])
			livePanel.paint(rp,v.live,obj==livePanel.graph[1]);
		else if (obj==notationPanel.staff) notationPanel.paint(rp,v,ui.last,all);
		else if (obj==pattern) {
			if (ui.welcome) paintWelcome(rp);
			else if (ui.shows(PatternPage)) paintGrid(rp,v,all);
		}
		return;
	}
#endif
#ifdef MILKY_MUI_STANDARD
	ULONG id=value(obj,MUIA_UserData);
	if (id==PATTERN_EDITOR) {
		if (smallLayout) SetFont(&rp,&tiny);
		paintPattern(rp,v,lastNormal,all);
	}
	else if (id>=ScopeButton && id<ScopeButton+GridTracks)
		paintSignal(rp,obj,v,id-ScopeButton,all);
#endif
}

void draw(const View &view)
{
	// Escape belongs to the MED editor. Keep the window close gadget
	// and modal dialogs independent of the editor shortcuts.
	static bool medKeys=false,ptKeys=false;
	if (!activeView || medKeys!=view.medKeys || ptKeys!=view.options.ptKeys) {
		medKeys=view.medKeys;
		ptKeys=view.options.ptKeys;
		// In MED mode Tab marks a line. MUI processes gadget traversal
		// independently of the raw-key handler and would also move focus.
		ULONG disabled=medKeys ? MUIKEYF_WINDOW_CLOSE : 0;
		if (medKeys) disabled|=MUIKEYF_GADGET_NEXT;
		if (ptKeys) disabled|=MUIKEYF_GADGET_NEXT|MUIKEYF_GADGET_PREV;
		SetAttrs(window,MUIA_Window_DisableKeys,disabled,TAG_DONE);
	}
	activeView=&view;
	if (sections.active() && sections.play) sections.play->update();
#ifdef MILKY_MUI_OCTAMED
	if (classic) paintClassic(view,redraw);
#endif
#ifdef MILKY_MUI_STANDARD
	if (!classic) paintNormal(view,redraw);
#endif
	redraw=false;
}

void refreshLists(ModuleEditor &module)
{
#ifdef MILKY_MUI_STANDARD
	if (!classic) standardLists(module);
#endif
}
const char *songTitle()
{
#ifdef MILKY_MUI_STANDARD
	if (!classic) return (const char *)value(normal.find(LISTBOX_SONGTITLE),MUIA_String_Contents);
#endif
	return "";
}
const char *fileName(Action action,const char *suffix)
{
	if (sections.libraryActive()) return sections.library.path();
#ifdef MILKY_MUI_OCTAMED
	if (classic) return ui.shows(SampleList) ? sampleList.path() : browser.path();
#endif
#ifdef MILKY_MUI_STANDARD
	const bool save=action==Save || action==SaveInstrument || action==SaveSample;
	const char *title;
	switch (action) {
	case SaveInstrument: title="Save instrument"; break;
	case LoadInstrument: title="Load instrument"; break;
	case SaveSample: title="Save sample (.wav, .iff)"; break;
	case LoadSample: title="Load sample"; break;
	case Save: title="Save module (.med, .xm, .tmm, .mod)"; break;
	default: title="Load module"; break;
	}
	char prompt[48];
	if (save && suffix) {
		snprintf(prompt,sizeof(prompt),"Save %s (%s)",action==Save ? "module" : action==SaveInstrument ? "instrument" : "sample",suffix);
		title=prompt;
	}
	return requestPath(window,title,save);
#else
	return "";
#endif
}
void loadColors(const unsigned short *rgb)
{
#ifdef MILKY_MUI_OCTAMED
	if (classic) {
		miscPanel.disarm();
		ui.palette.begin(rgb ? rgb : defaults,rgb!=nullptr);
		updateColors(true);
		return;
	}
#endif
#ifdef MILKY_MUI_STANDARD
	if (classicScreen) {
		UWORD palette[16];
		MEDPalette::standardPens(palette,rgb);
		mapColors(palette,16);
		redraw=true;
	}
#endif
}

void storeColors(ModuleEditor &module)
{
#ifdef MILKY_MUI_OCTAMED
	if (classic) ui.palette.store(module);
#endif
}

const MEDFileView *fileSelection()
{
#ifdef MILKY_MUI_OCTAMED
	if (classic) return &browser.selection();
#endif
	return nullptr;
}
void selectPage(Action page)
{
#ifdef MILKY_MUI_OCTAMED
	if (classic) classicAction(page);
#endif
}
MEDPaths::Directory *listDirectory() { return activeLibrary().current(); }
void refreshSampleList() { activeLibrary().refresh(); }
void sampleListDiskCommand(Action action) { activeLibrary().diskCommand(action); }
const char *sampleListEntry()
{
#ifdef MILKY_MUI_OCTAMED
	if (classic && ui.shows(SampleList)) return sampleList.entry();
#endif
	return sections.libraryActive() ? sections.library.entry() : NULL;
}
#ifdef MILKY_MUI_OCTAMED
const MEDSampleStroke &sampleStroke() { return samplePanel.stroke; }
bool sampleActive() { return classic && ui.shows(SamplePage); }
bool liveSynthActive() { return classic && ui.shows(LiveSynthPage); }
bool notationActive() { return classic && ui.shows(NotationPage); }
bool patternVisible() { return !classic || ui.shows(PatternPage); }
#endif

void refreshFiles()
{
#ifdef MILKY_MUI_OCTAMED
	if (classic) browser.scan();
#endif
}
void dispose()
{
	sections.close();
#ifdef SYNTH
	synth.close();
#endif
	closeWindow();
#ifdef __amigaos4__
	if (IMUIMaster) DropInterface((struct Interface *)IMUIMaster);
	IMUIMaster=NULL;
#endif
	if (MUIMasterBase) CloseLibrary(MUIMasterBase);
	MUIMasterBase=NULL;
}
}
