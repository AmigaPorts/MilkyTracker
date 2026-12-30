// The 68000 profile uses a single two-plane PAL display and native gadgets.
// No PPUI display, MUI classes, SDL, RTG or floating-point mixer.
#include "CompactTracker.h"
#include "CompactPaula.h"
#include "ControlIDs.h"
#include "MEDShortcuts.h"
#include "version.h"
#include "amigaversion.h"

#include <cstdio>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <proto/alib.h>
#include <intuition/intuitionbase.h>
#include <libraries/gadtools.h>
#include <devices/audio.h>
#include <graphics/modeid.h>

struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;
struct Library *GadToolsBase;

namespace {
using namespace TrackerActions;
using Byte=CompactMOD::Byte;
using Editor=CompactTracker;

class Paula
{
	// audio.device owns DMA and schedules loop reloads. Keep each request
	// and its sample data alive until the driver replies.
	struct WriteSlot {
		IOAudio io;
		bool pending;
		void finish()
		{
			if (!pending) return;
			if (!CheckIO(&io.ioa_Request)) AbortIO(&io.ioa_Request);
			WaitIO(&io.ioa_Request);
			pending=false;
		}
	};
	enum { Frames=312, Banks=3 };
	WriteSlot slots[4][Banks];
	CompactVoice voice[8];
	IOAudio device;
	MsgPort *port;
	bool opened;
	signed char *buffers;
	int banks[4];

	void write(int ch,int bank,Byte *data,unsigned length,unsigned period,unsigned volume,int cycles)
	{
		auto &slot=slots[ch][bank];
		slot.finish();
		auto &io=slot.io;
		io=device;
		io.ioa_Request.io_Unit=(Unit *)(1ul<<ch);
		io.ioa_Request.io_Command=CMD_WRITE;
		io.ioa_Request.io_Flags=ADIOF_PERVOL;
		io.ioa_Data=data;
		io.ioa_Length=length;
		io.ioa_Period=period;
		io.ioa_Volume=volume;
		io.ioa_Cycles=cycles;
		BeginIO(&io.ioa_Request);
		slot.pending=true;
	}

	void direct(int ch)
	{
		const auto &v=voice[ch];
		for (auto &slot:slots[ch]) slot.finish();
		if (!v.sample) return;
		const auto &s=*v.sample;
		const bool loop=s.repeat>1;
		const unsigned end=loop ? s.loop+s.repeat : s.words;
		write(ch,0,s.data,2*end,v.period,v.volume,1);
		if (loop) write(ch,1,s.data+2*s.loop,2*s.repeat,v.period,v.volume,0);
	}

public:
	bool start(int pairs)
	{
		if (!opened) {
			Byte mask=15;
			port=CreateMsgPort();
			if (!port) return false;
			device.ioa_Request.io_Message.mn_ReplyPort=port;
			device.ioa_Request.io_Message.mn_Length=sizeof(device);
			device.ioa_Request.io_Flags=ADIOF_NOWAIT;
			device.ioa_Data=&mask;
			device.ioa_Length=1;
			if (OpenDevice(AUDIONAME,0,&device.ioa_Request,0)) {
				DeleteMsgPort(port);
				return false;
			}
			device.ioa_Data=nullptr;
			opened=true;
		}
		if (pairs && !buffers)
			buffers=(signed char *)AllocMem(4*Banks*Frames,MEMF_CHIP);
		return !pairs || buffers;
	}

	void stop()
	{
		for (auto &channel:slots) for (auto &slot:channel) slot.finish();
		for (auto &v:voice) v=CompactVoice();
	}

	void close()
	{
		stop();
		if (opened) {
			CloseDevice(&device.ioa_Request);
			DeleteMsgPort(port);
		}
		if (buffers) FreeMem(buffers,4*Banks*Frames);
	}

	bool fill(const Editor &e)
	{
		bool queued=false;
		for (int ch=0;ch<e.song.channels-4;ch++) {
			int &bank=banks[ch];
			auto &slot=slots[ch][bank];
			if (slot.pending && !CheckIO(&slot.io.ioa_Request)) continue;
			slot.finish();
			auto *dst=buffers+(ch*Banks+bank)*Frames;
			std::memset(dst,0,Frames);
			for (int i=ch;i<8;i+=4) voice[i].add(dst,Frames,e.muted&(1<<i));
			write(ch,bank,(Byte *)dst,Frames,CompactVoice::mixPeriod(e.song.channels),64,1);
			bank=(bank+1)%Banks;
			queued=true;
		}
		return queued;
	}

	void volume(const Editor &e,int ch)
	{
		if (!opened || ch>=4 || ch<e.song.channels-4 || !voice[ch].period) return;
		auto change=device;
		change.ioa_Request.io_Unit=(Unit *)(1ul<<ch);
		change.ioa_Request.io_Command=ADCMD_PERVOL;
		change.ioa_Request.io_Flags=IOF_QUICK;
		change.ioa_Volume=(e.muted&(1<<ch)) ? 0 : voice[ch].volume;
		change.ioa_Period=voice[ch].period;
		DoIO(&change.ioa_Request);
	}

	void row(Editor &e)
	{
		for (int ch=0;ch<e.song.channels;ch++) {
			const auto cell=e.song.cell(e.order,e.row,ch);
			auto &v=voice[ch];
			if (cell.instrument()) {
				v.instrument=cell.instrument();
				v.volume=e.song.sample(v.instrument).volume;
			}
			const int value=cell.param();
			if (cell.effect()==12) v.volume=value>64 ? 64 : value;
			else e.effect(cell.effect(),value);
			if (cell.period()) v.trigger(e.song,cell.period());
			if (ch>=4 || ch<e.song.channels-4 || (e.muted&(1<<ch))) continue;
			if (cell.period()) direct(ch);
			else if (cell.effect()==12 || cell.instrument()) volume(e,ch);
		}
	}
};

class GadToolsUI : public TrackerUI, public TrackerUIUpdates
{
	struct Field { int id; Gadget *gadget; char text[80]; };
	Field fields[12];
	int count;
	Gadget *head,*tail,*tracks[8],*filename;
	APTR visual;
	Screen *screen;
	TextAttr font;
	int oldRow,oldOrder,oldColumn;
	RastPort cache;
	int cachedOrder,cachedPage,cachedRows;

	static void drawLine(RastPort *rp,const Editor &e,int position,int index,int y)
	{
		char s[81];
		e.format(index,s,position);
		Move(rp,0,y+rp->Font->tf_Baseline);
		Text(rp,s,80);
	}
	void mark(int row,int column)
	{
		auto *rp=window->RPort;
		const int y=Editor::PatternTop+(row%Editor::Rows)*8, x=Editor::Left+column*Editor::Column;
		SetDrMd(rp,COMPLEMENT);
		SetWriteMask(rp,1);
		RectFill(rp,0,y,Editor::Width-1,y+7);
		SetWriteMask(rp,2);
		RectFill(rp,x,y,x+63,y+7);
		SetWriteMask(rp,0xff);
		SetDrMd(rp,JAM2);
	}
public:
	Window *window;
	void create(const Item &item) override
	{
		if (!tail || (item.kind!=Button && item.kind!=Label && item.kind!=Entry)) return;
		NewGadget ng={};
		ng.ng_LeftEdge=item.x;
		ng.ng_TopEdge=item.y;
		ng.ng_Width=item.width;
		ng.ng_Height=item.height;
		ng.ng_TextAttr=&font;
		ng.ng_VisualInfo=visual;
		ng.ng_GadgetID=item.id;
		if (item.kind==Entry) {
			ng.ng_GadgetText=(STRPTR)item.text;
			ng.ng_Flags=PLACETEXT_LEFT;
			tail=filename=CreateGadget(STRING_KIND,tail,&ng,GTST_MaxChars,255,TAG_DONE);
		} else if (item.kind==Label) {
			auto &field=fields[count++];
			field.id=item.id;
			tail=field.gadget=CreateGadget(TEXT_KIND,tail,&ng,GTTX_Text,(ULONG)field.text,TAG_DONE);
		} else {
			ng.ng_GadgetText=(STRPTR)item.text;
			if (item.style&Toggle) {
				ng.ng_Flags=PLACETEXT_RIGHT;
				tail=tracks[item.id-Mute0]=CreateGadget(CHECKBOX_KIND,tail,&ng,GTCB_Checked,TRUE,TAG_DONE);
			} else tail=CreateGadget(BUTTON_KIND,tail,&ng,TAG_DONE);
		}
	}
	void endPanel() override {}
	const char *path() const { return ((StringInfo *)filename->SpecialInfo)->Buffer; }
	bool open()
	{
		font={(STRPTR)"topaz.font",8,FS_NORMAL,FPF_ROMFONT};
		screen=OpenScreenTags(nullptr,SA_DisplayID,HIRES_KEY,SA_Width,Editor::Width,
			SA_Height,Editor::Height,SA_Depth,2,SA_Type,CUSTOMSCREEN,SA_Font,(ULONG)&font,
			SA_Quiet,TRUE,SA_ShowTitle,FALSE,SA_Title,(ULONG)MILKYTRACKER_VERSION_STRING,TAG_DONE);
		if (!screen || !(visual=GetVisualInfo(screen,TAG_DONE))) return false;
		UWORD palette[]={0x99a,0x000,0xfff,0x557};
		LoadRGB4(&screen->ViewPort,palette,4);
		tail=CreateContext(&head);
		Editor::layout(*this);
		if (!tail) return false;
		window=OpenWindowTags(nullptr,WA_CustomScreen,(ULONG)screen,
			WA_Width,Editor::Width,WA_Height,Editor::Height,WA_Borderless,TRUE,
			WA_Backdrop,TRUE,WA_Activate,TRUE,WA_SimpleRefresh,TRUE,WA_Gadgets,(ULONG)head,
			WA_IDCMP,BUTTONIDCMP|CHECKBOXIDCMP|IDCMP_RAWKEY|IDCMP_MOUSEBUTTONS|IDCMP_REFRESHWINDOW,TAG_DONE);
		if (!window) return false;
		GT_RefreshWindow(window,nullptr);
		return true;
	}
	// Prepare the next page one row at a time between Paula writes.
	// The cache is optional and is released before loading another module.
	void preparePage(bool enable)
	{
		cachedRows=0;
		if (enable && !cache.BitMap) {
			InitRastPort(&cache);
			cache.BitMap=AllocBitMap(Editor::Width,Editor::Rows*8,2,0,nullptr);
			SetFont(&cache,window->RPort->Font);
			SetDrMd(&cache,JAM2);
			SetAPen(&cache,2);
			SetBPen(&cache,1);
		} else if (!enable && cache.BitMap) {
			WaitBlit();
			FreeBitMap(cache.BitMap);
			cache.BitMap=nullptr;
		}
	}
	bool prepareRow(const Editor &e)
	{
		if (!cache.BitMap) return false;
		const int page=(e.row/Editor::Rows+1)%(64/Editor::Rows);
		const int order=page || e.loop ? e.order : (e.order+1)%e.song.orders();
		if (order!=cachedOrder || page!=cachedPage) {
			cachedPage=page;
			cachedOrder=order;
			cachedRows=0;
		}
		if (cachedRows>=Editor::Rows) return false;
		drawLine(&cache,e,order,page*Editor::Rows+cachedRows,cachedRows*8);
		++cachedRows;
		return true;
	}
	void close()
	{
		preparePage(false);
		if (window) CloseWindow(window);
		if (head) FreeGadgets(head);
		if (visual) FreeVisualInfo(visual);
		if (screen) CloseScreen(screen);
	}
	void setEnabled(int id,bool on) override
	{
		if (id>=Mute0 && id<=Mute7)
			GT_SetGadgetAttrs(tracks[id-Mute0],window,nullptr,GA_Disabled,!on,TAG_DONE);
	}
	void select(int id,bool on) override
	{
		if (id>=Mute0 && id<=Mute7)
			GT_SetGadgetAttrs(tracks[id-Mute0],window,nullptr,GTCB_Checked,on,TAG_DONE);
	}
	void setValue(int,int,int) override {}
	void setLabel(int id,const char *s) override
	{
		for (int i=0;i<count;i++) {
			Field &f=fields[i];
			if (id!=f.id || !std::strcmp(s,f.text)) continue;
			std::strncpy(f.text,s,sizeof(f.text)-1);
			GT_SetGadgetAttrs(f.gadget,window,nullptr,GTTX_Text,(ULONG)f.text,TAG_DONE);
		}
	}
	void draw(const Editor &e,bool all)
	{
		const int page=e.row/Editor::Rows;
		const bool redraw=all || oldOrder!=e.order || oldRow/Editor::Rows!=page;
		if (!redraw && e.playing) {
			mark(oldRow,oldColumn);
			mark(e.row,e.channel);
			oldRow=e.row;
			oldColumn=e.channel;
			return;
		}
		if (all || oldOrder!=e.order) e.update(*this,MILKYTRACKER_VERSION_STRING,AvailMem(MEMF_CHIP));
		auto *rp=window->RPort;
		SetDrMd(rp,JAM2);
		int first=0;
		if (redraw && e.playing && cachedRows && cachedPage==page && cachedOrder==e.order) {
			first=cachedRows;
			BltBitMapRastPort(cache.BitMap,0,0,rp,0,Editor::PatternTop,Editor::Width,first*8,0xc0);
			cachedRows=0;
		}
		SetAPen(rp,2);
		SetBPen(rp,1);
		for (int i=first;i<Editor::Rows;i++) {
			int index=page*Editor::Rows+i;
			if (redraw || index==oldRow || index==e.row)
				drawLine(rp,e,e.order,index,Editor::PatternTop+i*8);
		}
		mark(e.row,e.channel);
		oldColumn=e.channel;
		oldOrder=e.order;
		oldRow=e.row;
		e.updatePosition(*this);
	}
};

static Editor editor;
static GadToolsUI ui;
static Paula audio;
static ULONG deadline;

static ULONG now()
{
	ULONG seconds,micros;
	CurrentTime(&seconds,&micros);
	return seconds*1000000+micros;
}

static void releaseSong()
{
	if (editor.song.bytes) FreeMem(editor.song.bytes,editor.song.size);
}

static bool load(const char *path)
{
	const unsigned empty=CompactMOD::Header+1024;
	BPTR file=path ? Open(path,MODE_OLDFILE) : 0;
	if (path && !file) return false;
	LONG length=empty;
	if (file) {
		Seek(file,0,OFFSET_END);
		length=Seek(file,0,OFFSET_BEGINNING);
	}
	Byte *data=length>=LONG(empty) ? (Byte *)AllocMem(length,MEMF_CHIP|MEMF_CLEAR) : nullptr;
	bool ok=data!=nullptr;
	if (ok && file) ok=Read(file,data,length)==length;
	if (file) Close(file);
	if (ok && !path) {
		data[950]=1;
		std::memcpy(data+1080,"M.K.",4);
		std::memcpy(data,"Untitled",8);
	}
	Editor replacement;
	if (ok && replacement.song.attach(data,length)) {
		releaseSong();
		editor=replacement;
		return true;
	}
	if (data) FreeMem(data,length);
	return false;
}

static bool confirm(const char *message)
{
	EasyStruct ask={sizeof(ask),0,(STRPTR)MILKYTRACKER_VERSION_STRING,(STRPTR)message,(STRPTR)"Discard|Cancel"};
	return EasyRequest(ui.window,&ask,nullptr)==1;
}

static const char *requestFile(bool save)
{
	const char *path=ui.path();
	if (!path[0]) {
		return "Enter a MOD path in the File field";
	}
	if (!save) return load(path) ? "Loaded" : "Cannot load MOD. Check format and RAM.";
	BPTR lock=Lock(path,ACCESS_READ);
	if (lock) {
		UnLock(lock);
		return "File exists. Use a new name.";
	}
	if (IoErr()!=ERROR_OBJECT_NOT_FOUND) return "Cannot check destination";
	BPTR file=Open(path,MODE_NEWFILE);
	if (!file) return "Cannot create file";
	bool ok=Write(file,editor.song.bytes,editor.song.size)==LONG(editor.song.size);
	if (!Close(file) || !ok) {
		DeleteFile(path);
		return "Write failed";
	}
	editor.dirty=false;
	return "Saved";
}

static void stopPlayback()
{
	audio.stop();
	editor.action(Stop);
	ui.preparePage(false);
}

static void playRow()
{
	const int bpm=editor.bpm,speed=editor.speed;
	audio.row(editor);
	if (!editor.playing) {
		stopPlayback();
		editor.updatePosition(ui);
		return;
	}
	deadline+=2500000ul*editor.speed/editor.bpm;
	if (editor.bpm!=bpm || editor.speed!=speed)
		editor.update(ui,MILKYTRACKER_VERSION_STRING,AvailMem(MEMF_CHIP));
}

static bool dispatch(Action a)
{
	auto &e=editor;
	if (a==Quit || a==TrackerActions::Open || a==Save || a==Stop) {
		stopPlayback();
		if (a!=Stop && (a==Save || !e.dirty || confirm("Discard unsaved pattern edits?"))) {
			if (a==Quit) return false;
			ui.setLabel(StatusPanel,requestFile(a==Save));
		}
		ui.draw(e,true);
		return true;
	}
	if (!e.action(a)) return true;
	if (a>=Mute0 && a<=Mute7) {
		audio.volume(e,a-Mute0);
	} else if (a==Play || a==PlayBlock || a==ContinueSong) {
		audio.stop();
		if (!audio.start(e.song.channels-4)) {
			stopPlayback();
			ui.setLabel(StatusPanel,"Paula channels or chip memory unavailable");
		} else ui.preparePage(true);
		ui.draw(e,true);
		if (e.playing) {
			deadline=now();
			playRow();
		}
	} else {
		if (!e.playing) ui.draw(e,false);
		else e.updatePosition(ui);
		if (a<CursorUp || a>CursorRight)
			e.update(ui,MILKYTRACKER_VERSION_STRING,AvailMem(MEMF_CHIP));
	}
	return true;
}

static bool key(unsigned code)
{
	if (code&128) return true;
	switch (code) {
	case 0x45: return dispatch(Quit);
	case 0x40: return dispatch(Stop);
	case 0x44: return dispatch(ContinueSong);
	case 0x4c: return dispatch(CursorUp);
	case 0x4d: return dispatch(CursorDown);
	case 0x4e: return dispatch(CursorRight);
	case 0x4f: return dispatch(CursorLeft);
	case 0x46: return dispatch(editor.editing ? DeleteCell : None);
	case 0x50: return dispatch(Octave12);
	case 0x51: return dispatch(Octave23);
	case 0x5f: return dispatch(ToggleEntry);
	default:
		if (editor.editing && !editor.playing && MEDKeys::noteOffset(code)>=0) {
			editor.input(MEDKeys::noteOffset(code));
			ui.draw(editor,false);
		}
		return true;
	}
}

static void run()
{
	ui.setLabel(StatusPanel,"Enter Play  Space Stop  F1/F2 Octave");
	ui.draw(editor,true);
	for (;;) {
		while (auto *msg=GT_GetIMsg(ui.window->UserPort)) {
			const auto type=msg->Class;
			const UWORD code=msg->Code;
			const int x=msg->MouseX,y=msg->MouseY;
			const int id=type==IDCMP_GADGETUP ? ((Gadget *)msg->IAddress)->GadgetID : 0;
			GT_ReplyIMsg(msg);
			if (type==IDCMP_RAWKEY && !key(code)) return;
			if (type==IDCMP_GADGETUP && id!=DiskName && !dispatch(Editor::command(id))) return;
			if (type==IDCMP_MOUSEBUTTONS && code==SELECTDOWN && editor.point(x,y)) ui.draw(editor,false);
			if (type==IDCMP_REFRESHWINDOW) {
				GT_BeginRefresh(ui.window);
				ui.draw(editor,true);
				GT_EndRefresh(ui.window,TRUE);
			}
		}
		if (editor.playing) {
			if (LONG(now()-deadline)>=0) {
				editor.advance();
				playRow();
				ui.draw(editor,false);
			}
			if (!editor.playing) continue;
			if (editor.song.channels>4 && audio.fill(editor)) continue;
			if (!ui.prepareRow(editor)) WaitTOF();
		} else WaitPort(ui.window->UserPort);
	}
}
}

int main(int argc,char **argv)
{
	IntuitionBase=(struct IntuitionBase *)OpenLibrary("intuition.library",39);
	GfxBase=(struct GfxBase *)OpenLibrary("graphics.library",39);
	GadToolsBase=OpenLibrary("gadtools.library",39);
	int result=20;
	if (IntuitionBase && GfxBase && GadToolsBase) {
		if (!load(argc>1 ? argv[1] : nullptr)) puts("Cannot load 4-8 channel MOD into chip memory");
		else if (!ui.open()) puts("Cannot open GadTools screen");
		else {
			run();
			result=0;
		}
		audio.close();
		ui.close();
		releaseSong();
	}
	if (GadToolsBase) CloseLibrary(GadToolsBase);
	if (GfxBase) CloseLibrary((Library *)GfxBase);
	if (IntuitionBase) CloseLibrary((Library *)IntuitionBase);
	return result;
}
