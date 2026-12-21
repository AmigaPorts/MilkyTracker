// MUI objects live on the public screen. The tracker owns its drawing surface
// and keeps the same keyboard, file dialogs and playback logic in both modes.
#include "MUIInterface.h"
#include "version.h"
#if defined(__amigaos4__) && !defined(__USE_INLINE__)
#define __USE_INLINE__
#endif
#include <cstdio>
#include <new>
#include <initializer_list>
#include <exec/memory.h>
#include <graphics/modeid.h>
#include <cstring>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#ifndef __amigaos4__
#include <clib/alib_protos.h>
#endif
#include <libraries/mui.h>
#include <proto/muimaster.h>

struct Library *MUIMasterBase = NULL;
#ifdef __amigaos4__
struct MUIMasterIFace *IMUIMaster = NULL;
#endif

namespace MUIInterface
{
static Object *application, *window;

static bool classic, bringForward;
static Object *buttons[Quit], *pattern;
static struct Window *editorWindow;
static struct Screen *classicScreen;
static struct BitMap *scratch;
static UBYTE *pixels;
static unsigned skip;
static TextFont *font;

void configure(bool standard, bool octamed)
{
#ifdef MILKY_MUI_OCTAMED
	classic=octamed;
#endif
#ifndef MILKY_MUI_STANDARD
	standard=false;
#endif
	if (!classic && !standard) return;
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
	if (!MUIMasterBase) std::puts("MUI unavailable. Using the normal tracker interface.");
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

static bool show(Object *contents, const char *title, struct Screen *target=NULL)
{
	if (!contents) return false;
	window = MUI_NewObject(MUIC_Window,
	                       target ? MUIA_Window_Screen : TAG_IGNORE,(ULONG)target,
	                       target ? MUIA_Window_Width : TAG_IGNORE,target ? target->Width : 0,
	                       target ? MUIA_Window_Height : TAG_IGNORE,target ? target->Height : 0,
	                       MUIA_Window_Borderless,target!=NULL,
	                       MUIA_Window_Backdrop,target!=NULL,
	                       MUIA_Window_DragBar,target==NULL,
	                       MUIA_Window_CloseGadget,target==NULL,
	                       MUIA_Window_DepthGadget,target==NULL,
	                       MUIA_Window_SizeGadget,target==NULL,
	                       MUIA_Window_NoMenus,target!=NULL,
	                       target ? TAG_IGNORE : MUIA_Window_Title,(ULONG)title,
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
	if (application) {
		SetAttrs(window,MUIA_Window_Open,FALSE,TAG_DONE);
		MUI_DisposeObject(application);
	}
	window = application = NULL;
	pattern = NULL;
	if (scratch) { FreeBitMap(scratch); scratch=NULL; }
	delete[] pixels;
	pixels=NULL;
	if (classicScreen) { CloseScreen(classicScreen); classicScreen=NULL; }
	memset(buttons,0,sizeof(buttons));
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

static Object *control(Action a, const char *label)
{
	return buttons[a]=button(label);
}

static Object *canvas(bool clickable)
{
	pattern=MUI_NewObject(MUIC_Rectangle,MUIA_HorizWeight,100,
		MUIA_InputMode,clickable ? MUIV_InputMode_RelVerify : MUIV_InputMode_None,
		MUIA_ShowSelState,FALSE,TAG_DONE);
	if (!pattern) return NULL;
	return MUI_NewObject(MUIC_Group,InnerSpacing(0,0),Child,(ULONG)pattern,TAG_DONE);
}

static struct Window *nativeWindow()
{
	return window ? (struct Window *)value(window,MUIA_Window_Window) : NULL;
}

struct Window *openEditor(struct Screen *screen, int width, int height)
{
#ifdef MILKY_MUI_STANDARD
	if (enabled() && !classic && screen && show(canvas(false),"MilkyTracker",screen)) {
		struct Window *w=nativeWindow();
		// The PPUI event loop owns IDCMP for this single canvas. It handles
		// raw keys, button repeats and dragging exactly as on the native display.
		if (w && w->Width==width && w->Height==height && !w->BorderTop && !w->BorderLeft &&
		    ModifyIDCMP(w,IDCMP_CLOSEWINDOW|IDCMP_MOUSEBUTTONS|IDCMP_MOUSEMOVE|IDCMP_RAWKEY)) {
			w->Flags |= WFLG_REPORTMOUSE | WFLG_RMBTRAP;
			editorWindow=w;
			return w;
		}
	}
	closeWindow();
#endif
	return NULL;
}

bool closeEditor(struct Window *w)
{
	if (!editorWindow || w!=editorWindow) return false;
	closeWindow();
	editorWindow=NULL;
	return true;
}

void menu()
{
#ifdef MILKY_MUI_STANDARD
	if (!enabled() || editorWindow) return;
	if (classic && application) { bringForward=true; return; }
	if (application) return;
	Object *contents=MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
		Child,(ULONG)control(Open,"_Open"),Child,(ULONG)control(Play,"_Play"),
		Child,(ULONG)control(Stop,"_Stop"),Child,(ULONG)control(Save,"Save _as"),
		Child,(ULONG)control(Editor,"_Editor"),
#ifdef MILKY_MUI_OCTAMED
		Child,(ULONG)control(SwitchMode,"Classic"),
#endif
		TAG_DONE);
	if (!show(contents,"MilkyTracker")) { closeWindow(); return; }
	for (unsigned i=1; i<Quit; ++i)
		if (buttons[i]) notify(buttons[i],MUIA_Pressed,FALSE,Action(i));
	bringForward=true;
#endif
}

#ifdef MILKY_MUI_OCTAMED
#include "MUIClassic.inc"
#endif

void openInterface()
{
#ifdef MILKY_MUI_OCTAMED
	if (!enabled() || !classic || application) return;
	if (!openClassic()) {
		closeWindow();
		std::puts("Cannot open the classic MUI screen. The editor remains available.");
		return;
	}
	notify(pattern,MUIA_Pressed,TRUE,Hit);
	bringForward=true;
	skip=0;
#endif
}

Action poll()
{
	if (!application || editorWindow) return None;
	if (bringForward) {
		struct Window *w=nativeWindow();
		if (w) { ScreenToFront(w->WScreen); ActivateWindow(w); }
		bringForward=false;
	}
	ULONG signals=0;
	ULONG id=DoMethod(application,MUIM_Application_NewInput,&signals);
#ifdef MILKY_MUI_OCTAMED
	if (id==Hit) {
		struct Window *w=nativeWindow();
		id=w ? hit(w->MouseX-(w->Width-Width)/2,w->MouseY-(w->Height-Height)/2) : None;
	}
#endif
	if (id==Quit || id==MUIV_Application_ReturnID_Quit) {
		closeWindow();
		return None;
	}
	if (id==SwitchMode) {
		closeWindow();
		classic=true;
		openInterface();
		return None;
	}
	if (id>=Open && id<=Editor) {
		struct Window *w=nativeWindow();
		if (w) ScreenToBack(w->WScreen);
		if (!classic) closeWindow();
	}
	if (id) skip=0;
	return id>=Play && id<=Editor ? Action(id) : None;
}

bool needsUpdate()
{
	if (!classic || !pattern || !application) return false;
	if (skip) { --skip; return false; }
	skip=4;
	return true;
}

void draw(const View &view)
{
#ifdef MILKY_MUI_OCTAMED
	if (classic && pattern && font) paintClassic(view);
#endif
}

void dispose()
{
	closeWindow();
#ifdef __amigaos4__
	if (IMUIMaster) DropInterface((struct Interface *)IMUIMaster);
	IMUIMaster=NULL;
#endif
	if (MUIMasterBase) CloseLibrary(MUIMasterBase);
	MUIMasterBase=NULL;
}
}
