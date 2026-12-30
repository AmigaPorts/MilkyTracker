
/* *  tracker/amiga/CGX_Main.cpp
 *
 *  Copyright 2017 Marlon Beijer
 *  Copyright 2020 neoman
 *
 *  This file is part of Milkytracker.
 *
 *  Milkytracker is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  Milkytracker is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with Milkytracker.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

/*
 *  CGX_Main.cpp
 *  MilkyTracker AGA/RTG Amiga front end
 *
 *  Created by Marlon Beijer on 17.09.17.
 *  Rewritten by neoman as full AGA/RTG port without SDL in 2020
 */

#ifdef HAVE_CONFIG_H
#	include "config.h"
#endif
#if defined(__AMIGA__) || defined(__amigaos4__)
#	ifndef AFB_68080
#		define AFB_68080 10
#	endif
#	ifndef AFF_68080
#		define AFF_68080 (1<<AFB_68080)
#	endif
#	if defined(WARPOS) && !defined(AFF68060)
#		define AFF_68060 1
#	endif
#endif
#if defined(__AMIGA__) || defined(WARPUP) || defined(__WARPOS__) || defined(AROS) || defined(__amigaos4__) || defined(__morphos__)
#	include "amigaversion.h"
#endif

#include "timestamp.h"
#include <graphics/modeid.h>
#include <cybergraphx/cybergraphics.h>
#include <graphics/gfxbase.h>
#include "AmigaApplication.h"
#include "AmigaMIDI.h"
#ifdef MILKY_LINK
#include "TrackerLink.h"
#endif
#include "Log.h"
#ifdef MILKY_MUI
#include "MUIInterface.h"
#endif
#include "PPUI.h"
#include "XMFile.h"
#include "XModule.h"
#include "TrackerSettingsDatabase.h"
#include "PPSystem_Amiga.h"

#define MAX_DISPLAY_MODES 		128

#define GID_BASE				10000
#define GID_SCREEN_MODE 		(GID_BASE + 1)
#define GID_AUDIO_DRV			(GID_BASE + 2)
#define GID_AUDIO_DRV_DESC		(GID_BASE + 3)
#define GID_AUDIO_MIXER			(GID_BASE + 4)
#define GID_AUDIO_MIXER_DESC	(GID_BASE + 5)
#define GID_RUN					(GID_BASE + 6)
#define GID_QUIT				(GID_BASE + 7)
#define GID_BUILD_INFO			(GID_BASE + 8)
#define GID_SPECS				(GID_BASE + 9)

#define STR2(a) #a
#define STR(a) STR2(a)

extern struct ExecBase * SysBase;

struct Library * IntuitionBase = NULL;
struct Library * KeymapBase = NULL;
struct Library * GfxBase = NULL;
struct Library * P96Base = NULL;
struct Library * CyberGfxBase = NULL;
struct Library * VampireBase = NULL;
struct Library * IconBase = NULL;

static int cpuType = 0;
static bool hasFPU = false;
static bool hasAMMX = false;
static bool useSAGA = false;
static bool isV4Core = false;
static BPTR programDirLock = 0;

struct Device * TimerBase = NULL;
static struct IORequest timereq;
static struct timeval startTime;

AmigaApplication * app = NULL;

static AmigaApplication::AudioDriver drivers[] = {
	AmigaApplication::Paula,
	AmigaApplication::AHI,
	AmigaApplication::PaulaAHI,
	AmigaApplication::Arne
};

static const char *driverNames[] = {
	"Paula", "AHI", "Paula + AHI",
	NULL,
	NULL
};

static const char *driverDescs[] = {
	"4 DMA + split mixer", "Stereo / 16-bit", "1-4 DMA, 5+ AHI card",
	NULL,
	NULL
};

static AmigaApplication::AudioMixer mixTypes[] = {
	AmigaApplication::ResampleHW,
	AmigaApplication::DirectOut,
	AmigaApplication::MixDown
};

static const char *mixTypeNames[] = {
	"ResampleHW",
	"DirectOut",
	"MixDown",
	NULL
};

static const char *mixTypeDescs[] = {
	"Fastest with DMA Resampler",
	"Slow with CPU Resampler",
	"Slowest with CPU Resampler",
	NULL
};

static LONG displayCount = -1;
static LONG * displayModeIDs = NULL;
static PPSize * displayModeSizes = NULL;
static char ** displayModeNames = NULL;
static struct List * displayModeLabels; 
static UWORD * displayModeDepths = NULL;
static AudioDriverInterface * audioDriver = NULL;

static struct {
	long setup;
	long ahi;
	long hybrid, paula;
	long planar;
	long aga;
	long rtg;
	long mui;
	long octamed, medkeys;
	long windowed, fullscreen, interlaced, small;
	LONG *dmaDelay, *dmaLevel;
	char *midiIn,*midiOut;
	LONG syncIn,syncOut,*clockDiv,camd;
	LONG link,linkStart,linkSend,*linkPort,*linkCreate;
	char *file;
} args;

SamplePool::Target sampleTarget()
{
	if (app && app->getAudioDriver() == AmigaApplication::PaulaAHI)
		return app->isAMMX() ? SamplePool::Arne : SamplePool::Paula;
	if (!app || app->getAudioMixer() != AmigaApplication::ResampleHW) return SamplePool::Software;
	if (app->getAudioDriver() == AmigaApplication::Arne) return SamplePool::Arne;
	if (app->getAudioDriver() == AmigaApplication::Paula) return SamplePool::Paula;
	return SamplePool::Software;
}

APTR AllocSample(ULONG size)
{
	return AllocVec(size,(sampleTarget()==SamplePool::Paula ? MEMF_CHIP : MEMF_PUBLIC) | MEMF_CLEAR);
}

void FreeSample(APTR mem)
{
	FreeVec(mem);
}

bool ForceLogPeriod() {
	if(!app)
		return false;
	return app->getAudioDriver() != AmigaApplication::PaulaAHI &&
	       app->getAudioDriver() != AmigaApplication::AHI && app->getAudioMixer() == AmigaApplication::ResampleHW;
}

AudioDriverInterface * CreateAudioDriver() {
	if(!app)
		return NULL;

	return app->createAudioDriver();
}

int GetAudioDriverResolution() {
	if(!app)
		return 8;

	return app->getAudioDriver() == AmigaApplication::AHI || sampleTarget()==SamplePool::Arne ||
	       app->getAudioDriver() == AmigaApplication::Arne ? 16 : 8;
}

BPTR GetProgramDirLock() {
    return programDirLock;
}

void PrintStackSize() {
	struct Task * task = FindTask(NULL);
	ULONG currentstack = (ULONG) task->tc_SPUpper - (ULONG) task->tc_SPLower;
	INFO("Current stack: %lu", currentstack);
}

void QueryKeyModifiers() {
	if(!app)
		return;

	if(app->isShiftPressed())
		setKeyModifier(KeyModifierSHIFT);
	else
		clearKeyModifier(KeyModifierSHIFT);

	if(app->isCtrlPressed())
		setKeyModifier(KeyModifierCTRL);
	else
		clearKeyModifier(KeyModifierCTRL);

	if(app->isAltPressed())
		setKeyModifier(KeyModifierALT);
	else
		clearKeyModifier(KeyModifierALT);
}

pp_uint32 PPGetTickCount() {
    struct timeval endTime;

	if(!TimerBase) {
		return 0;
	}

	GetSysTime(&endTime);
    SubTime(&endTime, &startTime);

    return endTime.tv_secs * 1000 + endTime.tv_micro / 1000;
}

bool QueryClassicBrowser(bool currentSetting) {
	// For SAGA PIP and fullscreen mode, always use the classic browser on Amiga
	if(app && ((app->isSAGA() && app->isV4()) || app->isFullScreen())) {
		return true;
	}
	return currentSetting;
}

// A planar Workbench usually cannot fit the editor and window borders.
// Windowed planar modes are explicit choices for this launch only.
static LONG persistentDisplayID(LONG id)
{
	if (id == AmigaApplication::HIRES_WINDOW) return HIRES_KEY;
	if (id == AmigaApplication::HIRES_AGA_WINDOW) return AmigaApplication::AGA_HIRES;
	if (id == AmigaApplication::SMALL_WINDOW) return LORES_KEY;
	if (id == AmigaApplication::SMALL_AGA_WINDOW) return AmigaApplication::AGA_SMALL;
	if (id == AmigaApplication::PLANAR_WINDOW) return HIRESLACE_KEY;
	if (id == AmigaApplication::AGA_WINDOW) return AmigaApplication::AGA_MODE;
	return id;
}

static void loadBootConfig(AmigaApplication * app)
{
	TrackerSettingsDatabase * settingsDatabase = new TrackerSettingsDatabase();

	if (XMFile::exists(System::getConfigFileName())) {
		XMFile f(System::getConfigFileName());
		settingsDatabase->serialize(f);
	}

	if(settingsDatabase->hasKey("AMIGA_DISPLAY_ID")) {
		app->setDisplayID(persistentDisplayID(settingsDatabase->restore("AMIGA_DISPLAY_ID")->getIntValue()));
	} else {
		app->setDisplayID(-255);
		args.setup = 1;
	}

	if(settingsDatabase->hasKey("AMIGA_AUDIO_DRIVER")) {
		app->setAudioDriver(static_cast<AmigaApplication::AudioDriver>(settingsDatabase->restore("AMIGA_AUDIO_DRIVER")->getIntValue()));
	} else {
		app->setAudioDriver((cpuType == 68080) ? AmigaApplication::Arne : AmigaApplication::Paula);
	}

	if(settingsDatabase->hasKey("AMIGA_AUDIO_MIXER")) {
		app->setAudioMixer(static_cast<AmigaApplication::AudioMixer>(settingsDatabase->restore("AMIGA_AUDIO_MIXER")->getIntValue()));
	} else {
		app->setAudioMixer(AmigaApplication::ResampleHW);
	}

	delete settingsDatabase;
}

static void saveBootConfig(AmigaApplication * app)
{
	TrackerSettingsDatabase * settingsDatabase = new TrackerSettingsDatabase();
	if (XMFile::exists(System::getConfigFileName())) {
		XMFile previous(System::getConfigFileName());
		settingsDatabase->serialize(previous);
	}
	XMFile f(System::getConfigFileName(), true);

	settingsDatabase->store("AMIGA_DISPLAY_ID", persistentDisplayID(app->getDisplayID()));
	settingsDatabase->store("AMIGA_AUDIO_DRIVER", app->getAudioDriver());
	settingsDatabase->store("AMIGA_AUDIO_MIXER", app->getAudioMixer());

	settingsDatabase->serialize(f);

	delete settingsDatabase;
}

static bool checkHardware()
{
	cpuType = 0;
	hasFPU = false;
	hasAMMX = false;

	if ((SysBase->AttnFlags & AFF_68080) != 0)
		cpuType = 68080;
	else if ((SysBase->AttnFlags & AFF_68060) != 0)
		cpuType = 68060;
	else if ((SysBase->AttnFlags & AFF_68040) != 0)
		cpuType = 68040;
	else if ((SysBase->AttnFlags & AFF_68030) != 0)
		cpuType = 68030;
	else if ((SysBase->AttnFlags & AFF_68020) != 0)
		cpuType = 68020;
	else if ((SysBase->AttnFlags & AFF_68010) != 0)
		cpuType = 68010;
	else
		cpuType = 68000;

	if ((SysBase->AttnFlags & (AFF_FPU40 | AFF_68881 | AFF_68882)) != 0)
		hasFPU = true;

	if (cpuType == 68080) {
		hasAMMX = true;
		useSAGA = true;

		driverNames[2] = "Arne + AHI";
		driverDescs[2] = "1-16 DMA, 17+ AHI card";
		driverNames[3] = "Arne (Apollo Core)";
		driverDescs[3] = "16-ch/16-bit";

		UWORD model = (*((UWORD *)0xdff3fc)) >> 8;
		TRACE("Apollo model: %08x", model);
		if(model == 0x03 || model == 0x05 || model == 0x08)
			isV4Core = true;
	}

#ifdef __HAVE_68881__
	return hasFPU;
#else
	return true;
#endif
}

static void reallocDisplayModes(BOOL renew)
{	
	struct Node * c, * n;

	if(displayCount >= 0) {
		if(c = displayModeLabels->lh_Head) {
			while(displayModeLabels->lh_Head->ln_Succ) {
				n = c->ln_Succ;
				if(c->ln_Name) {
					delete[] c->ln_Name;
				}
				Remove(c);
				FreeMem(c, sizeof(struct Node));
				c = n;
			}
		}
		FreeMem(displayModeLabels, sizeof(struct List));
		displayModeLabels = NULL;
	}
	
	if(renew) {
		displayCount = 0;
		displayModeLabels = (struct List *) AllocMem(sizeof(struct List), MEMF_CLEAR);
		NewList(displayModeLabels);
	} else {
		displayCount = -1;
	}
}

#define ADD_DISPLAY_MODE(ID, W, H, DEPTH)                             \
	do {                                                              \
		struct Node * n = NULL;                                       \
		displayModeIDs[displayCount] = ID;                            \
		displayModeSizes[displayCount] = PPSize(W, H);                \
		displayModeDepths[displayCount] = DEPTH;                      \
		if(n = (Node *) AllocMem(sizeof(struct Node), MEMF_CLEAR)) {  \
			n->ln_Name = displayModeNames[displayCount];              \
			AddTail(displayModeLabels, n);                           \
		}                                                             \
		displayCount++;                                               \
	} while(0);

static Screen * discoverDisplayModes(LONG preferred)
{
	ULONG modeID, readID;
	ULONG result;
	bool firstRun = true;
	DisplayInfoHandle displayHandle;
	struct DisplayInfo displayInfo;
	struct DimensionInfo dimensionInfo;
	struct MonitorInfo monitorInfo;
	struct NameInfo nameInfo;
	struct Screen * pubScreen;

	if(!(pubScreen = LockPubScreen(NULL)))
		return NULL;
	
	reallocDisplayModes(TRUE);
	
	displayModeIDs = new LONG[MAX_DISPLAY_MODES];
	memset(displayModeIDs, 0, MAX_DISPLAY_MODES * sizeof(LONG));
	displayModeNames = new char *[MAX_DISPLAY_MODES];
	memset(displayModeNames, 0, MAX_DISPLAY_MODES * sizeof(char *));
	displayModeSizes = new PPSize[MAX_DISPLAY_MODES];
	memset(displayModeSizes, 0, MAX_DISPLAY_MODES * sizeof(PPSize));
	displayModeDepths = new UWORD[MAX_DISPLAY_MODES];
	memset(displayModeDepths, 0, MAX_DISPLAY_MODES * sizeof(UWORD));

#ifdef MILKY_AMIGA_SDL
	displayModeNames[displayCount] = new char[64];
	strcpy(displayModeNames[displayCount], "SDL RTG: 640x480, RGB565");
	ADD_DISPLAY_MODE(AmigaApplication::SDL_FULL, 640, 480, 16);
	displayModeNames[displayCount] = new char[64];
	strcpy(displayModeNames[displayCount], "Win: SDL RTG 640x480, RGB565");
	ADD_DISPLAY_MODE(AmigaApplication::SDL_WINDOW, 640, 480, 16);
	return pubScreen;
#endif
	if (preferred==AmigaApplication::AGA_HIRES || preferred==AmigaApplication::AGA_MODE || preferred==AmigaApplication::AGA_SMALL || args.setup)
		SetChipRev(SETCHIPREV_BEST);
	const bool agaAvailable=reinterpret_cast<struct GfxBase *>(GfxBase)->ChipRevBits0 & GFXF_AA_LISA;
	const bool desktopPlanar=GetBitMapAttr(pubScreen->RastPort.BitMap,BMA_FLAGS)&BMF_STANDARD;
	for (int win=0;win<=(desktopPlanar?1:0);++win) {
		const int heights[]={256,240,480};
		for (int height : heights) {
			const int width=height==240 ? 320 : 640;
			for (int aga=0;aga<=(agaAvailable?1:0);++aga) {
				const LONG id=AmigaApplication::planarMode(aga,height,win);
				displayModeNames[displayCount]=new char[64];
				sprintf(displayModeNames[displayCount],"%s%s: %dx%d, %d colors",
					win?"Win: ":"",aga?"AGA":"OCS/ECS/AGA",width,height,aga?256:16);
				ADD_DISPLAY_MODE(id,width,height,aga?8:4);
			}
		}
	}
	if (!P96Base && !CyberGfxBase)
		return pubScreen;

	do {
		bool isWindowed = false;

		//
		// First run:
		// Get current screen and check if we could support it for windowed mode
		//
		if(firstRun) {
			modeID = GetVPModeID(&(pubScreen->ViewPort));
			isWindowed = true;
			firstRun = false;
		}

		// Get and check a lot of data :-P
		if(!(modeID & MONITOR_ID_MASK))
			continue;
		if(ModeNotAvailable(modeID))
			continue;
		if(!(displayHandle = FindDisplayInfo(modeID)))
			continue;

		readID = modeID;
		if(isWindowed)
			modeID = INVALID_ID;

		if(!(result = GetDisplayInfoData(displayHandle, (UBYTE *) &displayInfo, sizeof(struct DisplayInfo), DTAG_DISP, 0)))
			continue;
		if(!(result = GetDisplayInfoData(displayHandle, (UBYTE *) &dimensionInfo, sizeof(struct DimensionInfo), DTAG_DIMS, 0)))
			continue;
		if(!(result = GetDisplayInfoData(displayHandle, (UBYTE *) &monitorInfo, sizeof(struct MonitorInfo), DTAG_MNTR, 0)))
			continue;
		if(!(result = GetDisplayInfoData(displayHandle, (UBYTE *) &nameInfo, sizeof(struct NameInfo), DTAG_NAME, 0)))
			continue;

		// Requirement is 640x480x16 RTG for now
		if(dimensionInfo.Nominal.MaxX+1 < 640)
			continue;
		if(dimensionInfo.Nominal.MaxY+1 < 480)
			continue;
		// DimensionInfo reports eight bitplanes even for some 16/32-bit
		// modes. Query the RTG driver for the actual pixel depth.
		if (P96Base) {
			if (!p96GetModeIDAttr(readID, P96IDA_ISP96)) continue;
			dimensionInfo.MaxDepth = p96GetModeIDAttr(readID,P96IDA_DEPTH);
		} else {
			if (!IsCyberModeID(readID)) continue;
			dimensionInfo.MaxDepth = GetCyberIDAttr(CYBRIDATTR_DEPTH,readID);
		}
		// Render RGB565 into true-colour desktop windows. Both RTG
		// blitters convert the source format to the screen format.
		if (isWindowed && dimensionInfo.MaxDepth>16) dimensionInfo.MaxDepth=16;
		if (!(isWindowed && useSAGA && isV4Core) &&
		    dimensionInfo.MaxDepth != 8 && dimensionInfo.MaxDepth != 16) continue;

		TRACE("%03ld: %08lx: %5ldx%5ld %2ldbpp Win: %c PAL: %c PF: %08lx Name: %s", 
			displayCount, 
			modeID, 
			dimensionInfo.Nominal.MaxX+1, dimensionInfo.Nominal.MaxY+1,
			dimensionInfo.MaxDepth,
			isWindowed ? 'Y' : 'N',
			displayInfo.PropertyFlags & DIPF_IS_PAL ? 'Y' : 'N',
			displayInfo.PropertyFlags, nameInfo.Name);

		// Insert display mode
		if(isWindowed) {
			if(useSAGA && isV4Core) {
				displayModeNames[displayCount] = new char[256];
				strcpy(displayModeNames[displayCount], "Win: 640x480 SAGA-PiP 16-bit");
				ADD_DISPLAY_MODE(-1, 640, 480, 16);

				displayModeNames[displayCount] = new char[256];
				strcpy(displayModeNames[displayCount], "Win: 640x480 SAGA-PiP 8-bit");
				ADD_DISPLAY_MODE(-2, 640, 480, 8);
			} else {
				displayModeNames[displayCount] = new char[256];
				strcpy(displayModeNames[displayCount], "Win: 640x480 4-bit");
				ADD_DISPLAY_MODE(-3, 640, 480, 4);

				displayModeNames[displayCount] = new char[256];
				sprintf(displayModeNames[displayCount], "Win: 640x480 %ld-bit", long(dimensionInfo.MaxDepth));
				ADD_DISPLAY_MODE(-4, 640, 480, dimensionInfo.MaxDepth);
			}
		} else {
			displayModeNames[displayCount] = new char[256];
			sprintf(displayModeNames[displayCount], "FS: %s", nameInfo.Name);
			ADD_DISPLAY_MODE(readID, dimensionInfo.Nominal.MaxX+1, dimensionInfo.Nominal.MaxY+1, dimensionInfo.MaxDepth);
		}

		// Bail out when we reached the max number of display modes
		if(displayCount >= MAX_DISPLAY_MODES-1)
			break;

	} while((modeID = NextDisplayInfo(modeID)) != INVALID_ID);

	// If no screen mode has been detected, bail out
	if(displayCount == 0) {
		UnlockPubScreen(NULL, pubScreen);
		pubScreen = NULL;

		return NULL;
	}

	return pubScreen;
}

static const char * setupErrors[] = {
	"",
	"GadTools error",
	"Cannot create setup window",
	"Cannot detect valid screen modes",
};

static int setup(AmigaApplication * app)
{
	int ret = 0;
	struct Gadget * gadgetList = NULL, * gadget;
	struct NewGadget newGadget = {0};
	struct Window * window;
	struct Screen * pubScreen;
	long winWidth, winHeight;
	bool setupRunning = true;
	struct Gadget * driverDesc, * mixTypeDesc;
	char build_info[256] = {0};
	char specs[256] = {0};
	char winTitle[256] = {0};
	bool foundDisplay = false;
	int displayIndex;
	unsigned driverIndex = 0;
	while (driverNames[driverIndex] && drivers[driverIndex] != app->getAudioDriver()) ++driverIndex;
	if (!driverNames[driverIndex]) { driverIndex = 0; app->setAudioDriver(drivers[0]); }

	#ifdef MILKY_MUI
	if (MUIInterface::enabled()) {
		// Native MUI owns its screen. Never enumerate or start an SDL or RTG display.
		const bool classic=MUIInterface::isClassic();
		unsigned mode=(args.windowed?1:0)+(classic?0:args.small?2:args.interlaced?4:0), mix=app->getAudioMixer();
		if (mix>2) mix=0;
		char full[]="640x256 fullscreen", win[]="640x256 window";
		char small[]="320x240 fullscreen", smallWin[]="320x240 window";
		char hires[]="640x480 fullscreen", hiresWin[]="640x480 window";
		char *screens[]={full,win,classic?NULL:small,smallWin,hires,hiresWin,NULL};
		if (args.setup && !MUIInterface::setup(screens,driverNames,mixTypeNames,mode,driverIndex,mix))
			return 1;
		MUIInterface::setWindowed(mode&1);
		MUIInterface::setScreenHeight(mode<2 ? 256 : mode<4 ? 240 : 480);
		app->setAudioDriver(drivers[driverIndex]);
		app->setAudioMixer(mixTypes[mix]);
		return 0;
	}
#endif
	INFO("Starting setup", NULL);

	if(!(pubScreen = discoverDisplayModes(app->getDisplayID()))) {
		ERROR("Error discovering display mode", NULL);
		return -4;
	}

	// Search selected display
	for(displayIndex = 0; displayIndex < displayCount; displayIndex++) {
		if(displayModeIDs[displayIndex] == app->getDisplayID()) {
			foundDisplay = true;
			break;
		}
	}

#ifdef MILKY_AMIGA_SDL
	if (args.rtg || args.fullscreen || args.windowed) {
		displayIndex = args.windowed ? 1 : 0;
		foundDisplay = true;
	}
#else
	if (args.windowed) {
		foundDisplay=false;
		for (int i=0;i<displayCount;++i) {
			const LONG id=displayModeIDs[i];
			if (id>=0) continue;
			const bool planar=AmigaApplication::planarWindow(id);
			if (planar && (args.rtg || id!=AmigaApplication::planarMode(args.aga,args.small?240:args.interlaced?480:256,true))) continue;
			if (!planar && (args.planar || args.aga || args.small || args.interlaced)) continue;
			if (!foundDisplay || (!planar && displayModeDepths[i]>displayModeDepths[displayIndex])) {
				foundDisplay=true;
				displayIndex=i;
			}
		}
		if (!foundDisplay) ret=-4;
	} else if (args.rtg) {
		foundDisplay = false;
		for (int i=0; i<displayCount; ++i) {
			if (displayModeIDs[i] < 0 || AmigaApplication::planarScreen(displayModeIDs[i])) continue;
			if (!foundDisplay || displayModeDepths[i]>displayModeDepths[displayIndex] ||
			    (displayModeDepths[i]==displayModeDepths[displayIndex] &&
			     displayModeSizes[i].width<displayModeSizes[displayIndex].width)) {
				displayIndex = i;
				foundDisplay = true;
			}
		}
		if (!foundDisplay) ret = -4;
	} else if (args.fullscreen && foundDisplay && displayModeIDs[displayIndex]<0)
		foundDisplay=false;
#endif
	if (args.rtg) args.setup=0;

	// If not found, take first
	if(!foundDisplay) {
		displayIndex = 0;
	}

    app->setDisplayID(displayModeIDs[displayIndex]);
    app->setWindowSize(displayModeSizes[displayIndex]);
    app->setBpp(displayModeDepths[displayIndex]);

	// Show setup only if forced or if prefs have not been stored already
	if(args.setup) {
		// Create Gadtools UI
		gadget = CreateContext(&gadgetList);
		if(!gadget) {
			ERROR("Cannot create context!", NULL);
			return -2;
		}

		newGadget.ng_VisualInfo = GetVisualInfo(pubScreen, TAG_END);
		newGadget.ng_TextAttr 	= pubScreen->Font;
		newGadget.ng_Flags 		= 0;

		newGadget.ng_LeftEdge   = pubScreen->WBorLeft + 4;
		newGadget.ng_TopEdge    = pubScreen->WBorTop + pubScreen->RastPort.TxHeight + 5;
		newGadget.ng_Width      = 40 * pubScreen->RastPort.TxWidth + 20;
		newGadget.ng_Height     = pubScreen->RastPort.TxHeight + 6;

		sprintf(build_info, "Built for %ld on %s", AMIGA_ARCH, NOW);

		newGadget.ng_GadgetText = NULL;
		newGadget.ng_GadgetID   = GID_BUILD_INFO;
		gadget = CreateGadget(TEXT_KIND, gadget, &newGadget,
			GTTX_Text, build_info,
			TAG_END);
		if(!gadget) {
			ERROR("Cannot create gadget %d!", newGadget.ng_GadgetID);
			return -2;
		}

		sprintf(specs, "Specs: %ld, FPU: %s, SAGA: %s, AMMX: %s, V4: %s",
			cpuType,
			hasFPU ? "Y" : "N",
			useSAGA ? "Y" : "N",
			hasAMMX ? "Y" : "N",
			isV4Core ? "Y" : "N");

		newGadget.ng_GadgetText = NULL;
		newGadget.ng_GadgetID   = GID_SPECS;
		newGadget.ng_TopEdge   += newGadget.ng_Height;
		gadget = CreateGadget(TEXT_KIND, gadget, &newGadget,
			GTTX_Text, specs,
			TAG_END);
		if(!gadget) {
			ERROR("Cannot create gadget %d!", newGadget.ng_GadgetID);
			return -2;
		}

		newGadget.ng_LeftEdge   = pubScreen->WBorLeft + 4 + 14 * pubScreen->RastPort.TxWidth;
		newGadget.ng_TopEdge   += newGadget.ng_Height + 4;
		newGadget.ng_Height     = pubScreen->RastPort.TxHeight * 7;
		newGadget.ng_GadgetText = "Screen mode";
		newGadget.ng_GadgetID   = GID_SCREEN_MODE;
		newGadget.ng_Flags      = PLACETEXT_LEFT;
		gadget = CreateGadget(LISTVIEW_KIND, gadget, &newGadget,
			GTLV_Labels, displayModeLabels,
			GTLV_Selected, displayIndex,
			GTLV_MakeVisible, displayIndex,
			GTLV_ShowSelected, NULL,
			TAG_END);
		if(!gadget) {
			ERROR("Cannot create gadget %d!", newGadget.ng_GadgetID);
			return -2;
		}

		newGadget.ng_TopEdge   += newGadget.ng_Height + 4;
		newGadget.ng_Height     = pubScreen->RastPort.TxHeight + 6;
		newGadget.ng_GadgetText = "Audio driver";
		newGadget.ng_GadgetID   = GID_AUDIO_DRV;
		gadget = CreateGadget(CYCLE_KIND, gadget, &newGadget,
			GTCY_Labels, driverNames,
			GTCY_Active, driverIndex,
			TAG_END);
		if(!gadget) {
			ERROR("Cannot create gadget %d!", newGadget.ng_GadgetID);
			return -2;
		}

		newGadget.ng_TopEdge   += newGadget.ng_Height;
		newGadget.ng_GadgetText = NULL;
		newGadget.ng_GadgetID   = GID_AUDIO_DRV_DESC;
		gadget = CreateGadget(TEXT_KIND, gadget, &newGadget,
			GTTX_Text, driverDescs[driverIndex],
			TAG_END);
		if(!gadget) {
			ERROR("Cannot create gadget %d!", newGadget.ng_GadgetID);
			return -2;
		}
		driverDesc = gadget;

		newGadget.ng_TopEdge   += newGadget.ng_Height + 4;
		newGadget.ng_GadgetText = "Mixer type";
		newGadget.ng_GadgetID   = GID_AUDIO_MIXER;
		gadget = CreateGadget(CYCLE_KIND, gadget, &newGadget,
			GTCY_Labels, mixTypeNames,
			GTCY_Active, app->getAudioMixer(),
			TAG_END);
		if(!gadget) {
			ERROR("Cannot create gadget %d!", newGadget.ng_GadgetID);
			return -2;
		}

		newGadget.ng_TopEdge   += newGadget.ng_Height;
		newGadget.ng_GadgetText = NULL;
		newGadget.ng_GadgetID   = GID_AUDIO_MIXER_DESC;
		gadget = CreateGadget(TEXT_KIND, gadget, &newGadget,
			GTTX_Text, mixTypeDescs[app->getAudioMixer()],
			TAG_END);
		if(!gadget) {
			ERROR("Cannot create gadget %d!", newGadget.ng_GadgetID);
			return -2;
		}
		mixTypeDesc = gadget;

		newGadget.ng_LeftEdge   = pubScreen->WBorLeft + 4;
		newGadget.ng_TopEdge   += newGadget.ng_Height + 8;
		newGadget.ng_Width      = 27 * pubScreen->RastPort.TxWidth + 8;
		newGadget.ng_GadgetText = "Run";
		newGadget.ng_GadgetID   = GID_RUN;
		newGadget.ng_Flags      = 0;
		gadget = CreateGadget(BUTTON_KIND, gadget, &newGadget,
			TAG_END);
		if(!gadget) {
			ERROR("Cannot create gadget %d!", newGadget.ng_GadgetID);
			return -2;
		}

		newGadget.ng_LeftEdge  += newGadget.ng_Width + 4;
		newGadget.ng_GadgetText = "Quit";
		newGadget.ng_GadgetID   = GID_QUIT;
		gadget = CreateGadget (BUTTON_KIND, gadget, &newGadget,
			TAG_END);
		if(!gadget) {
			ERROR("Cannot create gadget %d!", newGadget.ng_GadgetID);
			return -2;
		}

		// Open setup dialog
		winWidth = newGadget.ng_LeftEdge + newGadget.ng_Width + 4 + pubScreen->WBorRight;
		winHeight = newGadget.ng_TopEdge + newGadget.ng_Height + 4 + pubScreen->WBorBottom;

		strcpy(winTitle, "MilkyTracker Setup");

		window = OpenWindowTags(NULL,
			WA_Width,  		winWidth,
			WA_Height, 		winHeight,
			WA_Left,   		(pubScreen->Width - winWidth) >> 1,
			WA_Top,    		(pubScreen->Height - winHeight) >> 1,
			WA_PubScreen,	pubScreen,
			WA_Title,		winTitle,
			WA_Flags,		WFLG_CLOSEGADGET | WFLG_DRAGBAR | WFLG_DEPTHGADGET | WFLG_ACTIVATE,
			WA_IDCMP,		IDCMP_CLOSEWINDOW | IDCMP_VANILLAKEY | IDCMP_REFRESHWINDOW | BUTTONIDCMP | CYCLEIDCMP | STRINGIDCMP | LISTVIEWIDCMP,
			WA_Gadgets,		gadgetList,
			TAG_END
		);

		if(window) {
			struct IntuiMessage *imsg;

			GT_RefreshWindow(window, NULL);
			UnlockPubScreen(NULL, pubScreen);
			pubScreen = NULL;

			INFO("Starting setup window loop", NULL);
			do {
				if(Wait((1L << window->UserPort->mp_SigBit) | SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C)
					setupRunning = false;

				while(imsg = GT_GetIMsg(window->UserPort)) {
					switch(imsg->Class) {
					case IDCMP_GADGETUP:
						gadget = (struct Gadget *) imsg->IAddress;
						switch (gadget->GadgetID) {
						case GID_SCREEN_MODE: {
								long num;
								GT_GetGadgetAttrs(gadget, window, NULL, GTLV_Selected, &num, TAG_END);
								app->setDisplayID(displayModeIDs[num]);
								app->setWindowSize(displayModeSizes[num]);
								app->setBpp(displayModeDepths[num]);
							}
							break;
						case GID_AUDIO_DRV: {
								long num;
								GT_GetGadgetAttrs(gadget, window, NULL, GTCY_Active, &num, TAG_END);
								GT_SetGadgetAttrs(driverDesc, window, NULL, GTTX_Text, driverDescs[num], TAG_END);
								app->setAudioDriver(drivers[num]);
							}
							break;
						case GID_AUDIO_MIXER: {
								long num;
								GT_GetGadgetAttrs(gadget, window, NULL, GTCY_Active, &num, TAG_END);
								GT_SetGadgetAttrs(mixTypeDesc, window, NULL, GTTX_Text, mixTypeDescs[num], TAG_END);
								app->setAudioMixer(mixTypes[num]);
							}
							break;
						case GID_RUN:
							setupRunning = false;
							break;
						case GID_QUIT:
							setupRunning = false;
							ret = 1;
							break;
						}
						break;
					case IDCMP_VANILLAKEY:
						if(imsg->Code == 0x1b) {
							setupRunning = false;
							ret = -1;
						}
						break;
					case IDCMP_CLOSEWINDOW:
						setupRunning = false;
						ret = -1;
						break;
					case IDCMP_REFRESHWINDOW:
						GT_BeginRefresh(window);
						GT_EndRefresh(window, TRUE);
						break;
					}

					GT_ReplyIMsg (imsg);
				}
			} while(setupRunning);

			CloseWindow(window);
		} else {
			INFO("Could not open setup window", NULL);
			ret = -3;
		}

		FreeGadgets(gadgetList);
		FreeVisualInfo(newGadget.ng_VisualInfo);
	}

	if(pubScreen)
		UnlockPubScreen(NULL, pubScreen);

	delete[] displayModeNames;
	delete[] displayModeIDs;
	delete[] displayModeSizes;
	delete[] displayModeDepths;

	return ret;
}

static int boot(int argc, char * argv[])
{
	int ret = 0;
	EasyStruct easyStruct;
	bool fromWorkbench;
	char exePath[256] = {0};
	BPTR dirLock, oldDir;
	struct DiskObject * diskObj;

	INFO("Booting application", NULL);

	if (args.link || args.linkStart || args.linkSend || args.linkPort || args.linkCreate) {
#ifdef MILKY_LINK
		if (args.syncIn) { puts("Choose LINK or SYNCIN."); return 5; }
		if (args.linkPort && (*args.linkPort<1024 || *args.linkPort>65535)) {
			puts("LINKPORT must be 1024 to 65535.");
			return 5;
		}
		if (args.linkCreate && (*args.linkCreate<20 || *args.linkCreate>999)) {
			puts("LINKCREATE needs a tempo from 20 to 999 BPM.");
			return 5;
		}
		if (const char *error=TrackerLink::open(args.linkPort ? *args.linkPort : 0,
		                                     {args.linkStart!=0,args.linkSend!=0},
		                                     args.linkCreate ? *args.linkCreate : 0)) {
			puts(error);
			return 5;
		}
#else
		puts("This build has no Link support.");
		return 5;
#endif
	}
#ifdef MILKY_CAMD
	AmigaMIDI midi;
	if (args.clockDiv && (*args.clockDiv<1 || *args.clockDiv>24)) {
		puts("CLOCKDIV must be 1 to 24.");
		return 5;
	}
	const char *input=args.midiIn ? args.midiIn : args.camd ? "MilkyTracker.in" : NULL;
	const char *output=args.midiOut ? args.midiOut : args.camd ? "MilkyTracker.out" : NULL;
	const char *error=midi.open(input,output,args.syncIn,
		args.clockDiv ? *args.clockDiv : args.syncOut ? 1 : 0);
	if (error) { puts(error); return 5; }
#else
	if (args.camd || args.midiIn || args.midiOut || args.syncIn || args.syncOut || args.clockDiv) {
		puts("This build has no CAMD support.");
		return 5;
	}
#endif

	app = new AmigaApplication();

	INFO("Reading boot configuration", NULL);
	loadBootConfig(app);
	if (args.small && args.interlaced) {
		puts("Choose SMALL or INTERLACED.");
		delete app;
		return 5;
	}
	if (args.planar || args.aga || args.small || args.interlaced) {
		app->setDisplayID(AmigaApplication::planarMode(args.aga,args.small?240:args.interlaced?480:256,false));
		args.setup = 0;
	}
	if(args.file) app->setLoadFile(args.file);
	if (args.paula) {
		app->setAudioDriver(AmigaApplication::Paula);
		app->setAudioMixer(AmigaApplication::ResampleHW);
	}
	if(args.ahi) app->setAudioDriver(AmigaApplication::AHI);
	if(args.hybrid) app->setAudioDriver(AmigaApplication::PaulaAHI);
	if (args.windowed && args.fullscreen) {
		puts("Choose WINDOWED or FULLSCREEN.");
		delete app;
		return 5;
	}
	if (args.dmaDelay || args.dmaLevel) {
		LONG delay=args.dmaDelay ? *args.dmaDelay : 40;
		LONG level=args.dmaLevel ? *args.dmaLevel : 50;
		if (delay<0 || delay>100 || delay%20 || level<0 || level>100) {
			printf("DMADELAY must be 0 to 100 ms in 20 ms steps and DMALEVEL 0 to 100 percent.\n");
			delete app;
			return 5;
		}
		app->setHybridTiming(delay/20,level);
	}

	app->setCpuType(cpuType);
	app->setHasFPU(hasFPU);
	app->setHasAMMX(hasAMMX);
	app->setUseSAGA(useSAGA);
	app->setIsV4Core(isV4Core);
	app->setUseP96(P96Base != NULL);
	app->setUseCGX(CyberGfxBase != NULL);

	// Get program path from WBStartup/argv
   	fromWorkbench = argc == 0;
	if(fromWorkbench) {
   		struct WBArg * workbenchArgs = ((struct WBStartup *) argv)->sm_ArgList;

		INFO("Started from Workbench", NULL);

		dirLock = workbenchArgs->wa_Lock;
        programDirLock = workbenchArgs->wa_Lock;
		strncpy(exePath, (char *) workbenchArgs->wa_Name, 255);
		oldDir = CurrentDir(dirLock);
	} else {
		INFO("Started from CLI", NULL);

        programDirLock = GetProgramDir();
		strncpy(exePath, argv[0], 255);
	}

	if(fromWorkbench) {
		CurrentDir(oldDir);
	}

#ifdef MILKY_MUI
#ifdef MILKY_MUI_DEFAULT
	args.mui = 1;
#endif
	MUIInterface::configure(args.mui,args.octamed,args.windowed,args.medkeys);
	if (args.mui || args.octamed) {
		ret=MUIInterface::enabled() ? setup(app) : -1;
		if (!ret) {
			app->resolveAudio();
			INFO("Starting native MUI with audio driver %ld",long(app->getAudioDriver()));
			ret=MUIInterface::run(args.file);
		}
		MUIInterface::dispose();
		delete app;
		return ret==1 ? 0 : ret;
	}
#endif
	// Show setup dialog
	ret = setup(app);
	if (args.aga && app->getBpp() != 8) ret = -4;
	if (app->isPlanar()) {
		app->setUseSAGA(false);
		app->setUseP96(false);
		app->setUseCGX(false);
	}
	if(ret < 0) {
		ERROR("Setup failed: %s", setupErrors[(-ret)-1]);
	} else if(ret == 0) {
		// @todo Add new splash screen
		app->setNoSplash(true);

		app->resolveAudio();
		// And start
		if((ret = app->start())) {
			ERROR("Starting tracker failed! (ret = %ld)", ret);
			app->stop();
		} else {
			do {
				app->loop();
			} while(app->stop() > 0);

			// Only save boot config if application ran successfully
			saveBootConfig(app);
		}
	}
	
	reallocDisplayModes(FALSE);

	delete app;

	return ret == -1 ? 0 : ret;
}

int main2(int argc, char * argv[])
{
	struct RDArgs * rd;
	int ret = 0;

	rd = argc ? ReadArgs("SETUP/S,AHI/S,HYBRID/S,PAULA/S,PLANAR/S,AGA/S,RTG/S,MUI/S,OCTAMED/S,MEDKEYS/S,WINDOWED/S,FULLSCREEN/S,INTERLACED/S,SMALL/S,DMADELAY/K/N,DMALEVEL/K/N,MIDIIN/K,MIDIOUT/K,SYNCIN/S,SYNCOUT/S,CLOCKDIV/K/N,CAMD/S,LINK/S,LINKSTART/S,LINKSEND/S,LINKPORT/K/N,LINKCREATE/K/N,FILE", (LONG *) &args, NULL) : NULL;
	if (argc && !rd) {
		PrintFault(IoErr(), "MilkyTracker");
		return 5;
	}

	INFO("Checking hardware", NULL);

	// Check hardware
	if(checkHardware()) {
		// Open libraries and boot application
		if(KeymapBase = OpenLibrary("keymap.library", 39)) {
			if(IntuitionBase = OpenLibrary("intuition.library", 39)) {
				if(IconBase = OpenLibrary("icon.library", 37)) {
					if(GfxBase = OpenLibrary("graphics.library", 39)) {
						P96Base = OpenLibrary(P96NAME, 2);
						CyberGfxBase = OpenLibrary("cybergraphics.library", 39);

						{
							BYTE err = OpenDevice("timer.device", 0, &timereq, 0);
							if(err == 0) {
								TimerBase = timereq.io_Device;
								GetSysTime(&startTime);

								if(hasAMMX) {
									INFO("AMMX detected, trying to load vampire.resource", NULL);

									if(!(VampireBase = (struct Library *) OpenResource(V_VAMPIRENAME))) {
										ERROR("Could not find vampire.resource!", NULL);
										ret = 2;
									} else if(VampireBase->lib_Version < 45) {
										ERROR("Vampire.resource version needs to be 45 or higher!", NULL);
										ret = 2;
									} else if(V_EnableAMMX(V_AMMX_V2) == VRES_ERROR) {
										ERROR("Cannot enable AMMX V2+!", NULL);
										ret = 2;
									}

									INFO("vampire.resource loaded", NULL);
								}

								if(!ret) {
									ret = boot(argc, argv);
#ifdef MILKY_LINK
									TrackerLink::close();
#endif
								}

								CloseDevice(&timereq);
							} else {
								ERROR("Could not open timer.device! (err = %ld)", NULL);
								ret = 1;
							}

							if(P96Base)
								CloseLibrary(P96Base);
							if(CyberGfxBase)
								CloseLibrary(CyberGfxBase);
						}
						CloseLibrary(GfxBase);
					} else {
						ERROR("Could not open graphics.library V39!", NULL);
						ret = 1;
					}
					CloseLibrary(IconBase);
				} else {
					ERROR("Could not open icon.library V37!", NULL);
					ret = 1;
				}
				CloseLibrary(IntuitionBase);
			}  else {
				ERROR("Could not open intuition.library V39!", NULL);
				ret = 1;
			}
			CloseLibrary(KeymapBase);
		} else {
			ERROR("Could not open keymap.library V39!", NULL);
			ret = 1;
		}
	} else {
		ERROR("Hardware does not fulfil requirements!", NULL);
		ret = 1;
	}

	if(rd) FreeArgs(rd);

	return ret;
}
