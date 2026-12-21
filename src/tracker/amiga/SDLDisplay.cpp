// SDL only owns video and input. Keep the 68k audio drivers and VBlank timer.
#include "AmigaApplication.h"
#include "DisplayDevice_Amiga.h"
#include "Graphics.h"
#include "Log.h"
#include "PPUI.h"
#include "Tracker.h"
#ifdef MILKY_MUI
#include "MUIInterface.h"
#endif
#include "PlayerMaster.h"
#include "../../milkyplay/drivers/amiga/AudioDriver_Amiga.h"
#include "SDL_KeyTranslation.h"
#ifdef MILKY_SDL2_LIBRARY
#include <proto/exec.h>
#include <sdl2.h>
struct Library *SDL2Base;
#define VIDEO(name) SDL2_##name
#else
#define VIDEO(name) SDL_##name
#endif

namespace {
SDL_Surface *surface, *canvas;
#if SDL_MAJOR_VERSION >= 2
SDL_Window *sdlWindow;
#endif
bool initialized;
}

DisplayDevice_Amiga::DisplayDevice_Amiga(AmigaApplication *owner)
	: app(owner), active(true), width(640), height(480)
{
	size = PPSize(width,height);
	currentGraphics = NULL;
}

bool DisplayDevice_Amiga::init()
{
#ifdef MILKY_SDL2_LIBRARY
	// libnix advertises zero in the resident tag until its init routine
	// fills in lib_Version. Check the actual version before calling SDL.
	SDL2Base = OpenLibrary("sdl2.library",0);
	if (!SDL2Base || SDL2Base->lib_Version < 33) {
		ERROR("Cannot open sdl2.library version %d",33);
		return false;
	}
#endif
	if (VIDEO(Init)(SDL_INIT_VIDEO) != 0) { ERROR("SDL video initialization failed: %s", VIDEO(GetError)()); return false; }
	initialized = true;
#if SDL_MAJOR_VERSION >= 2
	sdlWindow = VIDEO(CreateWindow)("MilkyTracker",SDL_WINDOWPOS_UNDEFINED,
	                               SDL_WINDOWPOS_UNDEFINED,width,height,SDL_WINDOW_FULLSCREEN);
	if (!sdlWindow) { ERROR("SDL video initialization failed: %s", VIDEO(GetError)()); return false; }
	surface = VIDEO(GetWindowSurface)(sdlWindow);
	VIDEO(StartTextInput)();
#else
	surface = SDL_SetVideoMode(width,height,16,SDL_SWSURFACE | SDL_FULLSCREEN);
	SDL_WM_SetCaption("MilkyTracker",NULL);
	SDL_EnableUNICODE(1);
	SDL_EnableKeyRepeat(SDL_DEFAULT_REPEAT_DELAY,SDL_DEFAULT_REPEAT_INTERVAL);
#endif
	if (!surface) { ERROR("SDL video initialization failed: %s", VIDEO(GetError)()); return false; }
	canvas = VIDEO(CreateRGBSurface)(0,width,height,16,0xf800,0x07e0,0x001f,0);
	if (!canvas) { ERROR("SDL video initialization failed: %s", VIDEO(GetError)()); return false; }
	currentGraphics = new PPGraphics_16BIT(width,height,canvas->pitch,(pp_uint8 *)canvas->pixels);
	currentGraphics->lock = true;
	return true;
}

DisplayDevice_Amiga::~DisplayDevice_Amiga()
{
	delete currentGraphics;
	if (canvas) VIDEO(FreeSurface)(canvas);
#if SDL_MAJOR_VERSION >= 2
	if (sdlWindow) VIDEO(DestroyWindow)(sdlWindow);
#endif
	if (initialized) VIDEO(Quit)();
#ifdef MILKY_SDL2_LIBRARY
	if (SDL2Base) CloseLibrary(SDL2Base);
	SDL2Base = NULL;
#endif
}

PPGraphicsAbstract *DisplayDevice_Amiga::open()
{
	if (!isEnabled() || !currentGraphics->lock) return NULL;
	currentGraphics->lock = false;
	return currentGraphics;
}
void DisplayDevice_Amiga::close() { currentGraphics->lock = true; }
void DisplayDevice_Amiga::update() { update(PPRect(0,0,width,height)); }
void DisplayDevice_Amiga::update(const PPRect &rect)
{
	if (!isUpdateAllowed() || !isEnabled()) return;
	if (drawCommands.empty()) drawCommands.push_back(rect);
	else {
		PPRect &r = drawCommands.front();
		if (rect.x1<r.x1) r.x1 = rect.x1;
		if (rect.y1<r.y1) r.y1 = rect.y1;
		if (rect.x2>r.x2) r.x2 = rect.x2;
		if (rect.y2>r.y2) r.y2 = rect.y2;
	}
}

void DisplayDevice_Amiga::flush()
{
	if (drawCommands.empty()) return;
	PPRect r = drawCommands.front();
	drawCommands.clear();
	SDL_Rect src;
	src.x = r.x1<0 ? 0 : r.x1;
	src.y = r.y1<0 ? 0 : r.y1;
	if (r.x2<=src.x || r.y2<=src.y) return;
	src.w = r.x2-src.x;
	src.h = r.y2-src.y;
	SDL_Rect dest = src;
	if (VIDEO(UpperBlit)(canvas,&src,surface,&dest)!=0) return;
#if SDL_MAJOR_VERSION >= 2
	VIDEO(UpdateWindowSurfaceRects)(sdlWindow,&dest,1);
#else
	SDL_UpdateRect(surface,dest.x,dest.y,dest.w,dest.h);
#endif
}
void DisplayDevice_Amiga::setSize(const PPSize &) {}
void DisplayDevice_Amiga::setPalette(PPColor *) {}
PPSize DisplayDevice_Amiga::getDisplayResolution() const { return size; }
void DisplayDevice_Amiga::setTitle(const PPSystemString &title)
{
#if SDL_MAJOR_VERSION >= 2
	VIDEO(SetWindowTitle)(sdlWindow,title);
#else
	SDL_WM_SetCaption(title,NULL);
#endif
}
void DisplayDevice_Amiga::setAlert(const PPSystemString &text) { setTitle(text); }
bool DisplayDevice_Amiga::goFullScreen(bool) { return false; }
void DisplayDevice_Amiga::shutDown() {}
void DisplayDevice_Amiga::signalWaitState(bool,const PPColor &) {}
void DisplayDevice_Amiga::setMouseCursor(MouseCursorTypes) {}

void AmigaApplication::loop()
{
	running = true;
	displayDevice->allowForUpdates(true);
	displayDevice->update();
	while (running) {
		if (Wait(vbMask | SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) break;
		auto *driver = static_cast<AudioDriverInterface_Amiga *>(const_cast<AudioDriverInterface *>(tracker->playerMaster->getCurrentDriver()));
		if (driver) driver->bufferAudio();
#ifdef MILKY_MUI
		if (MUIInterface::enabled()) tracker->processMUI();
#endif
		SDL_Event e;
		while (VIDEO(PollEvent)(&e)) {
			switch (e.type) {
			case SDL_QUIT: running = false; break;
			case SDL_KEYDOWN:
			case SDL_KEYUP: {
				const auto &key = e.key.keysym;
				keyQualifierShiftPressed = key.mod & KMOD_SHIFT;
				keyQualifierCtrlPressed = key.mod & KMOD_CTRL;
				keyQualifierAltPressed = key.mod & KMOD_ALT;
				pp_uint16 codes[3] = {toVK(key),toSC(key),0};
#if SDL_MAJOR_VERSION == 1
				codes[2] = key.unicode;
#endif
				PPEvent event(e.type == SDL_KEYDOWN ? eKeyDown : eKeyUp,codes,sizeof(codes));
				raiseEventSynchronized(&event);
#if SDL_MAJOR_VERSION == 1
				if (e.type==SDL_KEYDOWN && key.unicode>=32 && key.unicode<128) {
					pp_uint8 c = key.unicode;
					PPEvent text(eKeyChar,&c,1);
					raiseEventSynchronized(&text);
				}
#endif
				break;
			}
#if SDL_MAJOR_VERSION >= 2
			case SDL_TEXTINPUT: {
				PPEvent text(eKeyChar,e.text.text,1);
				raiseEventSynchronized(&text);
				break;
			}
			case SDL_MOUSEWHEEL: {
				TMouseWheelEventParams wheel;
				wheel.pos = mousePosition;
				wheel.deltaX = e.wheel.x;
				wheel.deltaY = e.wheel.y*3;
				PPEvent event(eMouseWheelMoved,&wheel,sizeof(wheel));
				raiseEventSynchronized(&event);
				break;
			}
			case SDL_WINDOWEVENT:
				if (e.window.event == SDL_WINDOWEVENT_EXPOSED) displayDevice->update();
				break;
#else
			case SDL_VIDEOEXPOSE: displayDevice->update(); break;
#endif
			case SDL_MOUSEMOTION: {
				mousePosition = PPPoint(e.motion.x,e.motion.y);
				PPEvent event(mouseLeftDown ? eLMouseDrag : mouseRightDown ? eRMouseDrag : eMouseMoved,
				              &mousePosition,sizeof(mousePosition));
				raiseEventSynchronized(&event);
				break;
			}
			case SDL_MOUSEBUTTONDOWN:
			case SDL_MOUSEBUTTONUP: {
				const bool down = e.type==SDL_MOUSEBUTTONDOWN;
				mousePosition = PPPoint(e.button.x,e.button.y);
				bool left = e.button.button==SDL_BUTTON_LEFT;
				if (!left && e.button.button!=SDL_BUTTON_RIGHT) break;
				(left ? mouseLeftDown : mouseRightDown) = down;
				pp_uint32 &last = left ? mouseLeftVBStart : mouseRightVBStart;
				if (down) {
					if (last && vbCount-last<20 && abs(mouseLastClickPos.x-mousePosition.x)<4 &&
					    abs(mouseLastClickPos.y-mousePosition.y)<4) {
						PPEvent dbl(left ? eLMouseDoubleClick : eRMouseDoubleClick,&mousePosition,sizeof(mousePosition));
						raiseEventSynchronized(&dbl);
					}
					last = vbCount;
					mouseLastClickPos = mousePosition;
				}
				PPEvent event(left ? (down ? eLMouseDown : eLMouseUp) : (down ? eRMouseDown : eRMouseUp),
				              &mousePosition,sizeof(mousePosition));
				raiseEventSynchronized(&event);
				break;
			}
			}
		}
		if (!(vbCount&1)) {
			PPEvent tick(eTimer);
			raiseEventSynchronized(&tick);
		}
		if ((mouseLeftDown && vbCount-mouseLeftVBStart>25) ||
		    (mouseRightDown && vbCount-mouseRightVBStart>25)) {
			PPEvent repeat(mouseLeftDown ? eLMouseRepeat : eRMouseRepeat,&mousePosition,sizeof(mousePosition));
			raiseEventSynchronized(&repeat);
		}
		displayDevice->flush();
	}
}
