/*
 *  tracker/cocoa/AppDelegate.mm
 *
 *  Copyright 2014 Dale Whinham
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

// -------- Cocoa/OS X --------
#import <Cocoa/Cocoa.h>
#import <dispatch/dispatch.h>

// ---------- Tracker ---------
#import "DisplayDevice_COCOA.h"
#import "MidiReceiver_CoreMIDI.h"
#import "PPMutex.h"
#import "Screen.h"
#import "Tracker.h"
#import "CLIParser.h"
#include <cstdlib>

static NSMenu *addMenu(NSMenu *parent, NSString *title)
{
	NSMenuItem *item = [parent addItemWithTitle:title action:NULL keyEquivalent:@""];
	NSMenu *menu = [[NSMenu alloc] initWithTitle:title];
	[item setSubmenu:menu];
	return menu;
}

static void installMainMenu()
{
	NSMenu *bar = [[NSMenu alloc] initWithTitle:@"Main Menu"];
	NSMenu *app = addMenu(bar, @"MilkyTracker");
	[app addItemWithTitle:@"About MilkyTracker" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
	[app addItem:[NSMenuItem separatorItem]];
	[app addItemWithTitle:@"Preferences…" action:NULL keyEquivalent:@","];
	[app addItem:[NSMenuItem separatorItem]];
	[NSApp setServicesMenu:addMenu(app, @"Services")];
	[app addItem:[NSMenuItem separatorItem]];
	[app addItemWithTitle:@"Hide MilkyTracker" action:@selector(hide:) keyEquivalent:@"h"];
	NSMenuItem *hideOthers = [app addItemWithTitle:@"Hide Others" action:@selector(hideOtherApplications:) keyEquivalent:@"h"];
	[hideOthers setKeyEquivalentModifierMask:NSEventModifierFlagOption | NSEventModifierFlagCommand];
	[app addItemWithTitle:@"Show All" action:@selector(unhideAllApplications:) keyEquivalent:@""];
	[app addItem:[NSMenuItem separatorItem]];
	[app addItemWithTitle:@"Quit MilkyTracker" action:@selector(terminate:) keyEquivalent:@"q"];

	NSMenu *view = addMenu(bar, @"View");
	NSMenuItem *fullScreen = [view addItemWithTitle:@"Enter Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
	[fullScreen setKeyEquivalentModifierMask:NSEventModifierFlagControl | NSEventModifierFlagCommand];

	NSMenu *window = addMenu(bar, @"Window");
	[window addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
	[window addItemWithTitle:@"Zoom" action:@selector(performZoom:) keyEquivalent:@""];
	[window addItem:[NSMenuItem separatorItem]];
	[window addItemWithTitle:@"Bring All to Front" action:@selector(arrangeInFront:) keyEquivalent:@""];

	NSMenu *help = addMenu(bar, @"Help");
	[help addItemWithTitle:@"MilkyTracker Help" action:@selector(showHelp:) keyEquivalent:@"?"];
	[NSApp setMainMenu:bar];
	[NSApp setWindowsMenu:window];
	[NSApp setHelpMenu:help];
}

@implementation AppDelegate

// Static CLI parser instance
static CLIParser* sharedCLIParser = nullptr;

+ (void)setSharedCLIParser:(CLIParser*)parser {
	sharedCLIParser = parser;
}

+ (CLIParser*)sharedCLIParser {
	return sharedCLIParser;
}

// ---------- Display ---------
@synthesize myWindow;
@synthesize myTrackerView;
@synthesize myProgressWindow;
@synthesize myProgressIndicator;

// ------ Tracker Globals -----
static PPScreen*			myTrackerScreen;
static Tracker*				myTracker;
static PPDisplayDevice*		myDisplayDevice;
static MidiReceiver*		myMidiReceiver;

static PPMutex*				globalMutex;

static BOOL					startupComplete;
static NSMutableArray*		filesToLoad;

static CVDisplayLinkRef		displayLink;
static NSTimer*				displayTimer;

// TODO: Crash handler

void RaiseEventSynchronized(PPEvent* event)
{
	if (myTrackerScreen && globalMutex->tryLock())
	{
		myTrackerScreen->raiseEvent(event);
		globalMutex->unlock();
	}
}

static CVReturn DisplayLinkCallback(CVDisplayLinkRef displayLink, const CVTimeStamp* now,
									const CVTimeStamp* outputTime, CVOptionFlags flagsIn,
									CVOptionFlags* flagsOut, void* displayLinkContext)
{
	// Raise the event on the main thread
	dispatch_async(dispatch_get_main_queue(), ^
	{
		if (!myTrackerScreen)
			return;

		PPEvent e = PPEvent(eTimer);
		RaiseEventSynchronized(&e);
	});

	return kCVReturnSuccess;
}

- (void)applicationWillFinishLaunching:(NSNotification *)notification
{
	installMainMenu();

	NSRect frame = NSMakeRect(0, 0, 640, 480);
	myWindow = [[NSWindow alloc] initWithContentRect:frame
		styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
		          NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
		backing:NSBackingStoreBuffered defer:NO];
	[myWindow setReleasedWhenClosed:NO];
	[myWindow setRestorable:NO];
	[myWindow setCollectionBehavior:NSWindowCollectionBehaviorFullScreenPrimary];
	[myWindow setDelegate:self];
	[myWindow center];
	[myWindow setFrameAutosaveName:@"MilkyTracker"];
	myTrackerView = [[MTTrackerView alloc] initWithFrame:frame];
	if (myTrackerView) [myWindow setContentView:myTrackerView];
}

- (void)createProgressPanel
{
	myProgressWindow = [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, 320, 83)
		styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskUtilityWindow
		backing:NSBackingStoreBuffered defer:NO];
	[myProgressWindow setReleasedWhenClosed:NO];
	[myProgressWindow center];

	NSTextField *label = [[NSTextField alloc] initWithFrame:NSMakeRect(18, 46, 284, 17)];
	[label setEditable:NO];
	[label setSelectable:NO];
	[label setBordered:NO];
	[label setDrawsBackground:NO];
	[label setStringValue:@"Please wait..."];
	[[myProgressWindow contentView] addSubview:label];

	myProgressIndicator = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(20, 19, 280, 20)];
	[myProgressIndicator setIndeterminate:YES];
	[[myProgressWindow contentView] addSubview:myProgressIndicator];
}

- (void)initTracker
{
	[myWindow setTitle:@"Loading MilkyTracker..."];
	[myWindow display];
	
	// Instantiate the tracker
	myTracker = new Tracker();
	
	// Retrieve and apply display settings
	PPSize windowSize = myTracker->getWindowSizeFromDatabase();
	pp_int32 scaleFactor = myTracker->getScreenScaleFactorFromDatabase();
	
	// Bring up display device
	myDisplayDevice = new PPDisplayDevice(myWindow,
										  myTrackerView,
										  windowSize.width,
										  windowSize.height,
										  scaleFactor,
										  32);
	
	// Attach display to tracker
	myTrackerScreen = new PPScreen(myDisplayDevice, myTracker);
	myTracker->setScreen(myTrackerScreen);
}

- (void)trackerStartUp
{
	// Force immediate screen updates during splash screen because Cocoa loop is blocked
	myDisplayDevice->setImmediateUpdates(true);
	
	// Perform startup
	myTracker->startUp();
	
	// Allow Cocoa to handle refresh again (keeps event processing smooth and responsive)
	myDisplayDevice->setImmediateUpdates(false);

	// CoreMIDI can deliver a note immediately after connecting a source.
	// Do not expose the tracker to those callbacks before its editor exists.
	myMidiReceiver = new MidiReceiver(*myTracker, *globalMutex);
	myMidiReceiver->init();
	
	// CVDisplayLink gives us a callback synchronised with vertical blanking
	if (CVDisplayLinkCreateWithActiveCGDisplays(&displayLink) != kCVReturnSuccess ||
		!displayLink ||
		CVDisplayLinkSetOutputCallback(displayLink, &DisplayLinkCallback, NULL) != kCVReturnSuccess ||
		CVDisplayLinkStart(displayLink) != kCVReturnSuccess)
	{
		NSLog(@"MilkyTracker could not start the display link. Using a timer.");
		if (displayLink) CVDisplayLinkRelease(displayLink);
		displayLink = nullptr;
		displayTimer = [NSTimer scheduledTimerWithTimeInterval:1.0/60 target:self
			selector:@selector(timerCallback:) userInfo:nil repeats:YES];
	}

	// Signal startup complete
	startupComplete = YES;
	NSLog(@"MilkyTracker editor ready");
	
	// First try to load file from CLI if specified
	if (CLIParser* parser = [AppDelegate sharedCLIParser]) {
		if (const char* inputFile = parser->getPositionalArg(0)) {			
			NSString* filename = [NSString stringWithUTF8String:inputFile];
			[self application:NSApp openFile:filename];
		}
	}
	
	// Then handle any files that were queued during startup
	for (NSString* filename in filesToLoad) {
		[self application:NSApp openFile:filename];
	}
	[filesToLoad removeAllObjects];
	filesToLoad = nil;
}

- (void)timerCallback:(NSTimer*)theTimer
{
	if (!myTrackerScreen)
		return;
	
	PPEvent e = PPEvent(eTimer);
	RaiseEventSynchronized(&e);
}

- (BOOL)startupComplete
{
	return startupComplete;
}

- (void)applicationDidFinishLaunching:(NSNotification *)aNotification
{
	if (!myWindow || !myTrackerView) {
		NSAlert *alert = [[NSAlert alloc] init];
		NSString *reason = myWindow ? @"MilkyTracker could not create an OpenGL 3.2 view."
		                            : @"MilkyTracker could not create its main window.";
		NSLog(@"%@", reason);
		[alert setMessageText:reason];
		[alert runModal];
		std::exit(EXIT_FAILURE);
	}

	// Initialisation
	globalMutex = new PPMutex();
	[self initTracker];

	// startUp applies the saved fullscreen setting after creating the
	// editor. A window animation must never gate tracker initialization.
	[self trackerStartUp];
}

#pragma mark Progress window
- (void)showProgress:(BOOL)yes
{
	if (yes)
	{
		if (!myProgressWindow) [self createProgressPanel];
		[myProgressWindow makeKeyAndOrderFront:nil];
		[myProgressIndicator startAnimation:nil];
	}
	else
	{
		[myProgressIndicator stopAnimation:nil];
		[myProgressWindow orderOut:nil];
	}
}

#pragma mark Application events
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender
{
	if (!startupComplete) {
		NSLog(@"MilkyTracker received a quit request before startup completed");
		return NSTerminateNow;
	}
	return myTracker->shutDown() ? NSTerminateNow : NSTerminateCancel;
}

- (void)applicationWillTerminate:(NSNotification *)aNotification
{
	[displayTimer invalidate];
	if (myMidiReceiver) myMidiReceiver->close();
	delete myMidiReceiver;

	if (displayLink) {
		CVDisplayLinkStop(displayLink);
		CVDisplayLinkRelease(displayLink);
	}

	delete myTracker;
	delete myTrackerScreen;
	delete myDisplayDevice;
	delete globalMutex;
}

#pragma mark File open events
- (BOOL)application:(NSApplication *)theApplication openFile:(NSString *)filename
{
	// Startup not complete; hold onto the file path and load it later
	if (!startupComplete)
	{
		if (!filesToLoad)
			filesToLoad = [[NSMutableArray alloc] initWithObjects:filename, nil];
		else
			[filesToLoad addObject:filename];
	}
	else
	{
		// Temp buffer for file path
		char filePath[PATH_MAX + 1];
		
		// Convert to C string
		[filename getCString:filePath maxLength:PATH_MAX encoding:NSUTF8StringEncoding];
		
		// Create system string from C string
		PPSystemString sysString(filePath);
		PPSystemString* sysStrPtr = &sysString;
		
		// Raise file drop event
		PPEvent event(eFileDragDropped, &sysStrPtr, sizeof(PPSystemString*));
		RaiseEventSynchronized(&event);
	}
	
	return YES;
}

- (void)application:(NSApplication *)theApplication openFiles:(NSArray *)filenames
{
	// Call the single openFile delegate method when multiple files are opened
	for (NSString* filename in filenames)
		[[NSApp delegate] application:NSApp openFile:filename];
}

#pragma mark Window events
- (BOOL)windowShouldClose:(id)sender
{
	[NSApp terminate:self];
	return NO;
}

- (void)windowDidResignKey:(NSNotification *)notification
{
	// Clear modifier keys if window loses focus
	clearKeyModifier(KeyModifierCTRL);
	clearKeyModifier(KeyModifierALT);
	clearKeyModifier(KeyModifierSHIFT);
}

- (void)syncFullScreenState
{
	if (!startupComplete || !myDisplayDevice) return;
	bool actual = (myWindow.styleMask & NSWindowStyleMaskFullScreen) != 0;
	if (myDisplayDevice->isFullScreen() == actual) return;
	PPEvent event(eFullScreen);
	RaiseEventSynchronized(&event);
}

- (void)windowDidExitFullScreen:(NSNotification *)notification
{
	[self syncFullScreenState];
}

- (void)windowDidEnterFullScreen:(NSNotification *)notification
{
	[self syncFullScreenState];
}

- (void)windowDidFailToEnterFullScreen:(NSWindow *)window
{
	NSLog(@"MilkyTracker could not enter fullscreen. Continuing in a window.");
	[window makeKeyAndOrderFront:nil];
	// A synchronous refusal can occur while startUp is applying settings.
	dispatch_async(dispatch_get_main_queue(), ^{ [self syncFullScreenState]; });
}

- (void)windowDidFailToExitFullScreen:(NSWindow *)window
{
	[self syncFullScreenState];
}
@end
