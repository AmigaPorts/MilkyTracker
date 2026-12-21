// MUI objects live on the public screen. The tracker owns its drawing surface
// and keeps the same keyboard, file dialogs and playback logic in both modes.
#include "MUIInterface.h"
#include <proto/exec.h>
#include <proto/intuition.h>
#include <clib/alib_protos.h>
#include <libraries/mui.h>
#include <proto/muimaster.h>

struct Library *MUIMasterBase = NULL;

namespace MUIInterface
{
static Object *application, *window;

bool available()
{
	if (!MUIMasterBase) MUIMasterBase = OpenLibrary("muimaster.library",19);
	return MUIMasterBase != NULL;
}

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

static bool show(Object *contents, const char *title)
{
	if (!contents) return false;
	window = MUI_NewObject(MUIC_Window,MUIA_Window_Title,(ULONG)title,
	                       MUIA_Window_RootObject,(ULONG)contents,TAG_DONE);
	if (!window) return false;
	application = MUI_NewObject(MUIC_Application,
		MUIA_Application_Title,(ULONG)"MilkyTracker",
		MUIA_Application_Base,(ULONG)"MILKYTRACKER",
		MUIA_Application_Window,(ULONG)window,TAG_DONE);
	if (!application) return false;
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

void openTransport()
{
	if (!MUIMasterBase) return;
	Object *open = button("_Open"), *play = button("_Play");
	Object *stop = button("_Stop"), *save = button("Save _as");
	Object *contents = MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
		Child,(ULONG)open,Child,(ULONG)play,Child,(ULONG)stop,Child,(ULONG)save,TAG_DONE);
	if (show(contents,"MilkyTracker")) {
		notify(open,MUIA_Pressed,FALSE,Open);
		notify(play,MUIA_Pressed,FALSE,Play);
		notify(stop,MUIA_Pressed,FALSE,Stop);
		notify(save,MUIA_Pressed,FALSE,Save);
	}
}

Action poll()
{
	if (!application) return None;
	ULONG signals = 0;
	ULONG id = DoMethod(application,MUIM_Application_NewInput,&signals);
	if (id == Quit || id == MUIV_Application_ReturnID_Quit) closeWindow();
	return id >= Open && id <= Save ? Action(id) : None;
}

void dispose()
{
	closeWindow();
	if (MUIMasterBase) CloseLibrary(MUIMasterBase);
	MUIMasterBase = NULL;
}
}
