/*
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
#ifndef __DISPLAYDEVICE_AMIGA_H__
#define __DISPLAYDEVICE_AMIGA_H__

#include "BasicTypes.h"
#include "DisplayDeviceBase.h"

#include <vector>

extern "C" void CopyRect_68080(register unsigned char * iptr __asm("a0"), register unsigned char * optr __asm("a1"),
	register unsigned int istride __asm("d2"), register unsigned int ostride __asm("d3"),
	register unsigned int w __asm("d0"), register unsigned int h __asm("d1"));

class AmigaApplication;
class PPMutex;

class DisplayDevice_Amiga : public PPDisplayDeviceBase
{
	enum ScreenMode
	{
		INVALID = 0,
		PLANAR,
		RTG_WINDOWED_8,
		RTG_WINDOWED_16,
		RTG_FULLSCREEN_8,
		RTG_FULLSCREEN_16,
		SAGA_PIP_8,
		SAGA_PIP_16,
		SAGA_DIRECT_8,
		SAGA_DIRECT_16
	};

	enum RTGDriver
	{
		NONE = 0,
		P96,
		CGX
	};
private:
	AmigaApplication * 	app;

	bool				active;

	bool                useRTGWindowed;
	bool                useRTGFullscreen;
	bool                useRTGMode;

	bool				useSAGAPiP;
	bool                useSAGADirectFB;
	bool                useSAGAMode;

	pp_int32            width;
	pp_int32            height;
	pp_int32            pitch;
	pp_uint32           bpp;
	pp_uint32           dbPage;
	ScreenMode          screenMode;
	RTGDriver           rtgDriver;

	PPMutex *           drawMutex;
	std::vector<PPRect> drawCommands;

	pp_uint32			palette[1 + (256 * 3) + 1];
	pp_uint32           paletteStore[1 + (256 * 3) + 1];
	bool                paletteStored;
	struct BitMap *lineBitmap = NULL;
	pp_uint8 desktopPens[256] = {};
	bool allocatedPens[256] = {};
	int offsetX=0,offsetY=0;
	void releasePens();
	struct Screen * 	screen;
	struct Window *     window;
	struct RastPort * 	rastPort;

	void *              unalignedOffScreenBuffer;
	void *              alignedOffScreenBuffer;

	void *              unalignedScreenBuffer[2];
	void *              alignedScreenBuffer[2];

	void * 				allocMemAligned(pp_uint32 size, void ** aligned);

	void				storePalette();
	void				restorePalette();
public:
	void                flush();
	int viewX() const { return offsetX; }
	int viewY() const { return offsetY; }
	void panWindow(unsigned key);

	void                setActive(bool active);

	DisplayDevice_Amiga(AmigaApplication * app);
	virtual ~DisplayDevice_Amiga();

	// --- PPDisplayDeviceBase ------------------------------------------------
public:
	virtual	PPGraphicsAbstract*	open();
	virtual	void 	close();

	virtual	void 	update();
	virtual	void	update(const PPRect&r);

	virtual	void	setSize(const PPSize& size);

	virtual	bool 	supportsScaling() const { return false; }
	virtual void    setPalette(PPColor * pppal);

	virtual PPSize	getDisplayResolution() const;

	// --- ex. PPWindow -------------------------------------------------------
public:
	virtual bool 	init();

	virtual	void	setTitle(const PPSystemString& title);
	virtual	void	setAlert(const PPSystemString& title);

	virtual	bool	goFullScreen(bool b);

	virtual	void	shutDown();
	virtual	void	signalWaitState(bool b, const PPColor& color);

	virtual	void	setMouseCursor(MouseCursorTypes type);
};

#endif // __DISPLAYDEVICE_AMIGA_H__
