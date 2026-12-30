// The 68000 profile uses a single two-plane PAL display and native gadgets.
// No PPUI display, MUI classes, SDL, RTG or floating-point mixer.
#include "CompactTracker.h"
#include "CompactPlayback.h"
#include "drivers/amiga/AudioDriver_Paula.h"
#include "ControlIDs.h"
#include "ClassicGrid.h"
#include "ClassicMeters.h"
#include <initializer_list>
#include "ClassicGlyphs.h"
#include "MEDShortcuts.h"
#include "version.h"
#include "amigaversion.h"

#include <cstdio>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <proto/timer.h>
#include <proto/alib.h>
#include <intuition/intuitionbase.h>
#include <libraries/gadtools.h>

#include <graphics/modeid.h>

struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;
struct Library *GadToolsBase;
struct Device *TimerBase;

// The GadTools build selects the same standalone driver as AmigaApplication.
AudioDriverInterface *CreateAudioDriver() { return new AudioDriver_Paula_Split; }
SamplePool::Target sampleTarget() { return SamplePool::Paula; }
bool ForceLogPeriod() { return true; }

namespace {
using namespace TrackerActions;
using Byte=CompactMOD::Byte;
using Editor=CompactTracker;

static ULONG now();
static ULONG started;

#include "NativeFonts.inc"
#include "NativeWide.inc"
#include "NativeSpectrum.inc"
#include "NativeSamplePlot.inc"

static Editor editor;
static CompactPlayback audio;

// GadTools keeps pointers to list labels and gadget text until FreeGadgets.
struct NativeList {
	struct List list;
	struct Row { Node node; char text[36]; };
	Row *rows;
	int size;
	bool init(int n) {
		NewList(&list);
		size=n;
		rows=(Row *)AllocMem(n*sizeof(Row),MEMF_CLEAR);
		return rows!=nullptr;
	}
	void append(int i) {
		rows[i].node.ln_Name=rows[i].text;
		AddTail(&list,&rows[i].node);
	}
	void clear() {
		if (rows) FreeMem(rows,size*sizeof(Row));
		rows=nullptr;
	}
};

class GadToolsUI : public TrackerUI, public TrackerUIUpdates
{
	struct Field {
		Gadget *g;
		Kind kind;
		char text[48];
		int value;
	};
	enum { MaxFields=180 };
	Field fields[MaxFields];
	Item graph;
	BitMap *wave;
	MEDSampleStroke stroke;
	int count,depth,panels[10];
	NativeList lists[3];
	char directory[256];
	int files;
	Gadget *head,*tail,*scroll;
	APTR visual;
	Screen *screen;
	TextAttr font,small;
	TextFont tiny,wide;
	bool registered,med;
	Item grid,scopes;
	int top,rows,origin,stride,tracks,first,oldRow,oldOrder,oldColumn;
	ClassicMeters previous;
	unsigned scopeState[TrackerGrid::Tracks];
	unsigned seconds;
	// During split playback, keep DMA ahead by moving the highlight
	// instead of scrolling two planes on every note. Rasterize the next
	// page a line at a time between UI events.
	RastPort cache;
	int cachedOrder,cachedPage,cachedRows,oldHighlight;
	bool paging() const { return editor.playing && editor.channels()>4; }
	Field *find(int id) {
		for (int i=0;i<count;++i) if (fields[i].g->GadgetID==id) return fields+i;
		return nullptr;
	}
	static const char *caption(const Item &item)
	{
		switch (item.style&ArrowMask) {
		case First: return "|^";
		case Up: return "^";
		case Down: return "v";
		case Last: return "v|";
		case Left: return "<";
		case Right: return ">";
		}
		return item.style&Vertical ? "F" : item.text;
	}
	void bevel(int x,int y,int w,int h,bool inset=false)
	{
		DrawBevelBox(window->RPort,x,y,w,h,GT_VisualInfo,(ULONG)visual,GTBB_Recessed,inset,TAG_DONE);
	}
	void makeList(NewGadget &ng,int id)
	{
		if (id==SelectEntry || id==SelectVolume) {
			auto &data=lists[id==SelectEntry ? 0 : 1];
			if (!data.init(id==SelectEntry ? 128 : 3)) { tail=nullptr; return; }
			if (id==SelectVolume) {
				const char *roots[]={"SYS:","RAM:","PROGDIR:"};
				for (int i=0;i<3;i++) {
					std::strcpy(data.rows[i].text,roots[i]);
					data.append(i);
				}
			} else {
				files=0;
				if (!directory[0]) GetCurrentDirName(directory,sizeof(directory));
				BPTR dir=Lock(directory,ACCESS_READ);
				// ExNext requires longword alignment.
				alignas(4) FileInfoBlock info;
				if (dir && Examine(dir,&info)) {
					while (files<data.size && ExNext(dir,&info)) {
						auto *name=info.fib_FileName;
						if (std::strlen(name)>30) continue;
						std::sprintf(data.rows[files].text,"%c %s",info.fib_DirEntryType>0?'/':' ',name);
						data.append(files++);
					}
				}
				if (dir) UnLock(dir);
			}
			ng.ng_Width+=20; // LISTVIEW_KIND owns the adjacent scrollbar
			tail=CreateGadget(LISTVIEW_KIND,tail,&ng,GTLV_Labels,(ULONG)&data.list,
				GTLV_ScrollWidth,20,GTLV_ShowSelected,0,TAG_DONE);
			return;
		}
		const auto &song=editor;
		bool order=id==LISTBOX_ORDERLIST;
		auto &data=lists[order?0:id==LISTBOX_INSTRUMENTS?1:2];
		if (!data.init(order?song.orders():song.instruments())) { tail=nullptr; return; }
		for (int i=0;i<data.size;++i) {
			auto *text=data.rows[i].text;
			if (order) std::sprintf(text,"%02X %02X",i,song.block(i));
			else std::sprintf(text,"%02X %.22s",i+1,song.instrumentName(i+1));
			data.append(i);
		}
		ng.ng_TextAttr=&small;
		tail=CreateGadget(LISTVIEW_KIND,tail,&ng,GTLV_Labels,(ULONG)&data.list,
			GTLV_ScrollWidth,12,GTLV_ShowSelected,0,TAG_DONE);
	}
	void clear()
	{
		if (head) {
			RemoveGList(window,head,-1);
			FreeGadgets(head);
			head=nullptr;
		}
		for (auto &list:lists) list.clear();
		count=depth=0;
		grid=scopes=graph=Item{};
		stroke.active=false;
		if (wave) {
			WaitBlit();
			FreeBitMap(wave);
			wave=nullptr;
		}
	}
public:
	Window *window;
	void create(const Item &raw) override
	{
		if (!tail) return;
		const int parent=depth ? panels[depth-1] : -1;
		const Item item=med ? raw : editor.panels.resolve(parent,raw);
		const int id=item.id;
		if (item.kind==Panel) {
			if (depth==10) { tail=nullptr; return; }
			panels[depth++]=id;
			if (!(item.style&Flat) && (med ? (item.style&(InsetFrame|RaisedFrame)) : id!=CONTAINER_OPENREMOVETABS))
				bevel(item.x,item.y,item.width,item.height,item.style&InsetFrame);
			if (med && (id==SaveFormatGroup || id==FileToolGroup || id==PitchGroup || id==FineGroup || id==ChordPanel))
				buildMEDPageLayout(*this,Action(id));
			return;
		}
		if (item.style&Hidden) return;
		if (!med && (parent==CONTAINER_OPENREMOVETABS || id==STATICTEXT_ABOUT_TIME ||
		             id==BUTTON_ABOUT_ESTIMATESONGLENGTH)) return;
		if (item.kind==Label && item.bitmap) {
			const auto &art=*item.bitmap;
			auto *rp=window->RPort;
			SetAPen(rp,1);
			for (int y=0;y<art.height && y<item.height;++y) {
				for (int x=0;x<art.width && x<item.width;) {
					if (!art.pixel(x,y)) { ++x; continue; }
					const int left=x++;
					while (x<art.width && x<item.width && art.pixel(x,y)) ++x;
					RectFill(rp,item.x+left,item.y+y,item.x+x-1,item.y+y);
				}
			}
			return;
		}
		if (item.kind==Waveform) {
			graph=item;
			wave=AllocBitMap(graph.width,graph.height,2,0,nullptr);
			return;
		}
		if (item.kind==Scopes) { scopes=item; return; }
		if (item.kind==Pattern) {
			grid=item;
			if (!med) {
				const Item bar=TrackerGrid::scroller(grid,SetFirstTrack);
				NewGadget ng={};
				ng.ng_LeftEdge=bar.x;
				ng.ng_TopEdge=bar.y;
				ng.ng_Width=bar.width;
				ng.ng_Height=bar.height;
				ng.ng_GadgetID=bar.id;
				ng.ng_VisualInfo=visual;
				ng.ng_TextAttr=&font;
				int shown=TrackerGrid::Tracks;
				int total=editor.channels();
				tail=scroll=CreateGadget(SCROLLER_KIND,tail,&ng,GTSC_Top,0,GTSC_Total,total>shown?total:shown,
					GTSC_Visible,shown,GTSC_Arrows,16,PGA_Freedom,FREEHORIZ,TAG_DONE);
			}
			return;
		}
		if (item.kind!=Label && item.kind!=Button && item.kind!=List && item.kind!=Entry &&
		    item.kind!=Slider) return;
		if (count==MaxFields) { tail=nullptr; return; }
		auto &f=fields[count];
		f.kind=item.kind;
		f.value=-1;
		const char *label=caption(item);
		std::snprintf(f.text,sizeof(f.text),"%s",label ? label : "");
		NewGadget ng={};
		ng.ng_LeftEdge=item.x;
		ng.ng_TopEdge=item.y;
		ng.ng_Width=item.width;
		ng.ng_Height=item.height;
		const int pad=item.kind==Button?2:0;
		ng.ng_TextAttr=(item.style&Tiny) || item.height<8+pad ||
			int(std::strlen(f.text))*8+pad>item.width ? &small : &font;
		ng.ng_VisualInfo=visual;
		ng.ng_GadgetID=id;
		if (item.kind==Button) {
			if (med && id>=OrderAbove2 && id<=OrderBelow2) {
				int index=editor.order+id-OrderCenter;
				if (index>=0 && unsigned(index)<editor.orders())
					std::sprintf(f.text,"%02d",editor.block(index));
				else std::strcpy(f.text,"  ");
			}
			ng.ng_GadgetText=f.text;
			tail=CreateGadget(BUTTON_KIND,tail,&ng,TAG_DONE);
			// The Intuition disabled stipple obscures a six-pixel font.
			// Use a subdued native text pen and explain the limitation
			// in the status area if a user tries an unavailable tool.
			if (tail && tail->GadgetText && !editor.supports(id)) tail->GadgetText->FrontPen=3;
		} else if (item.kind==Label) {
			bool inverse=med && (item.style&Accent);
			tail=CreateGadget(TEXT_KIND,tail,&ng,GTTX_Text,(ULONG)f.text,GTTX_Clipped,TRUE,
				GTTX_FrontPen,inverse?2:1,GTTX_BackPen,inverse?1:0,
				GTTX_Justification,(item.style&CenterText)?GTJ_CENTER:GTJ_LEFT,TAG_DONE);
		} else if (item.kind==Entry || id==LISTBOX_SONGTITLE) {
			f.kind=Entry;
			int size=255;
			if (id==LISTBOX_SONGTITLE) size=20;
			else if (id==SetAnnotation) size=MEDTransposeView::AnnotationLength;
			else if (id==EchoDistance) size=3;
			else if (id==SetTrackVolume || id==SetMasterVolume || id==EchoMinimum) size=2;
			else if (id==InstrumentName) size=MEDInstrumentView::NameLength;
			else if (id>=PCMLength && id<=PCMPhase) size=MEDNumberField(item).digits;
			else if (editor.pages.active==InstrumentPage) size=MEDInstrumentView::NumericLength;
			tail=CreateGadget(STRING_KIND,tail,&ng,GTST_MaxChars,size,GA_Disabled,!editor.supports(id),TAG_DONE);
		} else if (item.kind==Slider) {
			if (!item.range) return;
			// MOD Fxx uses 01..1F for ticks and 20..FF for BPM.
			const int minimum=id==SetBPM ? 32 : item.range->min;
			const int maximum=id==SetBPM ? 255 : id==SetTicks ? 31 : item.range->max;
			f.value=item.range->initial;
			tail=CreateGadget(SLIDER_KIND,tail,&ng,GTSL_Min,minimum,GTSL_Max,maximum,
				GTSL_Level,item.range->initial,GA_RelVerify,TRUE,TAG_DONE);
		} else makeList(ng,id);
		if (tail) { f.g=tail; ++count; }
	}
	void endPanel() override { if (depth) --depth; }
	bool open()
	{
		font={(STRPTR)"topaz.font",8,FS_NORMAL,FPF_ROMFONT};
		static UWORD pens[]={1,0,1,2,1,3,2,0,2,1,0,1,0xffff};
		screen=OpenScreenTags(nullptr,SA_Pens,(ULONG)pens,SA_DisplayID,HIRES_KEY,SA_Width,Editor::Width,
			SA_Height,Editor::Height,SA_Depth,2,SA_Type,CUSTOMSCREEN,SA_Font,(ULONG)&font,
			SA_Quiet,TRUE,SA_ShowTitle,FALSE,SA_Title,(ULONG)MILKYTRACKER_VERSION_STRING,TAG_DONE);
		if (!screen || !(visual=GetVisualInfo(screen,TAG_DONE))) return false;
		UWORD palette[]={0x99a,0x000,0xfff,0x557};
		LoadRGB4(&screen->ViewPort,palette,4);
		window=OpenWindowTags(nullptr,WA_CustomScreen,(ULONG)screen,
			WA_Width,Editor::Width,WA_Height,Editor::Height,WA_Borderless,TRUE,
			WA_Backdrop,TRUE,WA_Activate,TRUE,WA_SimpleRefresh,TRUE,
			WA_IDCMP,BUTTONIDCMP|SCROLLERIDCMP|SLIDERIDCMP|LISTVIEWIDCMP|STRINGIDCMP|IDCMP_RAWKEY|
				IDCMP_MOUSEBUTTONS|IDCMP_REFRESHWINDOW|IDCMP_INACTIVEWINDOW,TAG_DONE);
		if (!window) return false;
		prepareTinyFont(tiny,window->RPort->Font);
		prepareWideFont(wide,window->RPort->Font,nullptr,nullptr);
		small={(STRPTR)"MilkyTiny.font",6,FS_NORMAL,FPF_DESIGNED};
		tiny.tf_Message={};
		tiny.tf_Message.mn_Node.ln_Name=small.ta_Name;
		tiny.tf_Flags=FPF_DESIGNED;
		tiny.tf_Accessors=1;
		AddFont(&tiny);
		registered=true;
		return rebuild();
	}
	bool rebuild()
	{
		clear();
		med=editor.palPage();
		auto *rp=window->RPort;
		SetRast(rp,0);
		tail=CreateContext(&head);
		editor.build(*this,MILKYTRACKER_VERSION_STRING);
		if (!tail) {
			if (head) FreeGadgets(head);
			head=nullptr;
			// A second native page may not fit beside a large MOD. Keep
			// the song and fall back to the pattern instead of exiting.
			if (editor.showingSample()) {
				editor.pages.navigate(PatternPage);
				if (!rebuild()) return false;
				message("No RAM for SMPED");
				return true;
			}
			return false;
		}
		AddGList(window,head,-1,-1,nullptr);
		RefreshGList(head,window,nullptr,-1);
		GT_RefreshWindow(window,nullptr);
		ClassicGrid geometry(editor.channels(),true);
		tracks=med?geometry.columns:TrackerGrid::Tracks;
		origin=med?geometry.origin:TrackerGrid::edge(0);
		stride=med?geometry.stride:TrackerGrid::Stride*8;
		top=grid.y+(med?0:TrackerGrid::Header);
		rows=med?geometry.rows:(grid.height-TrackerGrid::Header-TrackerGrid::Scroll)/8;
		first=0;
		if (editor.pages.active==FilePage) {
			setLabel(Directory,directory);
			setLabel(DiskName,files==128?"First 128 entries. Type any name below.":"Select a module or enter its name");
		}
		draw(true);
		return true;
	}
	bool browse(Action a,int index) {
		if (a==SelectEntry) {
			if (index<0 || index>=files) return true;
			auto *text=lists[0].rows[index].text;
			if (*text!='/') {
				setLabel(AcceptFile,text+2);
				return true;
			}
			if (!AddPart(directory,text+2,sizeof(directory))) return true;
		} else if (a==SelectVolume) {
			if (index<0 || index>=3) return true;
			std::strcpy(directory,lists[1].rows[index].text);
		} else {
			std::snprintf(directory,sizeof(directory),"%s",entry(Directory));
			if (a==Parent) *PathPart(directory)=0;
		}
		return rebuild();
	}
	void close()
	{
		releaseCache();
		clear();
		if (window) CloseWindow(window);
		if (registered) RemFont(&tiny);
		if (visual) FreeVisualInfo(visual);
		if (screen) CloseScreen(screen);
	}
	void setEnabled(int id,bool on) override
	{
		if (auto *f=find(id)) {
			bool disabled=!on || (f->kind==Entry && !editor.supports(id));
			if (bool(f->g->Flags&GFLG_DISABLED)!=disabled)
				GT_SetGadgetAttrs(f->g,window,nullptr,GA_Disabled,disabled,TAG_DONE);
		}
	}
	void select(int id,bool on) override
	{
		auto *f=find(id);
		if (!f || f->kind!=Button || f->value==int(on)) return;
		f->value=on;
		if (on) f->g->Flags|=GFLG_SELECTED;
		else f->g->Flags&=~GFLG_SELECTED;
		RefreshGList(f->g,window,nullptr,1);
	}
	void setValue(int id,int n,int) override
	{
		auto *f=find(id);
		if (!f) return;
		if (f->kind==Entry) {
			char text[16];
			std::sprintf(text,"%02d",n);
			setLabel(id,text);
			return;
		}
		if (f->value==n) return;
		f->value=n;
		if (f->kind==List)
			GT_SetGadgetAttrs(f->g,window,nullptr,GTLV_Selected,n,GTLV_MakeVisible,n,TAG_DONE);
		else if (f->kind==Slider)
			GT_SetGadgetAttrs(f->g,window,nullptr,GTSL_Level,n,TAG_DONE);
	}
	const char *entry(int id) {
		auto *f=find(id);
		return f && f->kind==Entry ? ((StringInfo *)f->g->SpecialInfo)->Buffer : "";
	}
	void setLabel(int id,const char *s) override
	{
		auto *f=find(id);
		if (!f || !std::strcmp(s,f->kind==Entry ? entry(id) : f->text)) return;
		std::snprintf(f->text,sizeof(f->text),"%s",s);
		Gadget *g=f->g;
		if (f->kind==Label)
			GT_SetGadgetAttrs(g,window,nullptr,GTTX_Text,(ULONG)f->text,TAG_DONE);
		else if (f->kind==Entry)
			GT_SetGadgetAttrs(g,window,nullptr,GTST_String,(ULONG)s,TAG_DONE);
		else if (f->kind==Button) {
			// GadTools V39 can render the caption in the button image.
			// ng_GadgetText points to our persistent field buffer.
			if (auto *t=g->GadgetText) {
				t->IText=f->text;
				t->LeftEdge=(g->Width-IntuiTextLength(t))/2;
			}
			RefreshGList(g,window,nullptr,1);
		}
	}
private:
	void mark(int column,int row)
	{
		auto *rp=window->RPort;
		int y=top+row*8;
		SetDrMd(rp,COMPLEMENT);
		SetWriteMask(rp,1);
		RectFill(rp,0,y,grid.width-1,y+7);
		if (column>=first && column<first+tracks) {
			int x=origin+(column-first)*stride;
			SetWriteMask(rp,2);
			RectFill(rp,x,y,x+stride-2,y+7);
		}
		SetWriteMask(rp,0xff);
		SetDrMd(rp,JAM2);
	}
	void line(RastPort *rp,int y,int index,int order)
	{
		char text[81];
		editor.format(index,text,first,order);
		SetAPen(rp,2);
		SetBPen(rp,1);
		Move(rp,0,y+rp->Font->tf_Baseline);
		const int length=grid.width/rp->Font->tf_XSize;
		if (editor.highlighted(order,index)) {
			const int count=med ? length : TrackerGrid::Left;
			SetDrMd(rp,JAM2|INVERSVID);
			Text(rp,text,count);
			SetDrMd(rp,JAM2);
			if (count<length) Text(rp,text+count,length-count);
		} else Text(rp,text,length);
		const unsigned selected=editor.range.visibleMask(first,tracks,index);
		if (selected) {
			SetDrMd(rp,COMPLEMENT);
			for (int c=0;c<tracks;++c) if (selected&(1u<<c)) {
				const int x=origin+c*stride;
				RectFill(rp,x,y,x+stride-2,y+7);
			}
			SetDrMd(rp,JAM2);
		}
		SetAPen(rp,3);
	}
	void dividers()
	{
		auto *rp=window->RPort;
		SetAPen(rp,3);
		for (int c=1;c<tracks;++c) {
			int x=origin+stride*c-1;
			RectFill(rp,x,top,x,top+rows*8-1);
		}
	}
	void spectrum(bool all)
	{
		auto *rp=window->RPort;
		const int y=scopes.y;
		if (all) {
			SetAPen(rp,0);
			RectFill(rp,0,y,scopes.width-1,y+scopes.height-1);
			SetAPen(rp,1);
			drawSpectrumScale(*rp,scopes.x,y);
		}
		auto bank=[&](int left,int count,const Byte *levels,Byte *last) {
			for (int i=0;i<count;++i) {
				int before=all?0:last[i], after=levels[i];
				if (before==after) continue;
				int x=left+i*8, base=y+40;
				SetAPen(rp,after>before?3:0);
				RectFill(rp,x,base-(after>before?after:before),x+7,base-(after>before?before:after)-1);
				last[i]=after;
			}
		};
		bank(16,ClassicMeters::Instruments,audio.meters.instruments,previous.instruments);
		bank(280,ClassicMeters::Pitches,audio.meters.pitches,previous.pitches);
	}
	void drawScopes(bool all)
	{
		if (med) { spectrum(all); return; }
		auto *rp=window->RPort;
		const int y=scopes.y,h=scopes.height;
		for (int c=0;c<tracks;++c) {
			int x=origin+c*stride, ch=c+first;
			if (all) {
				bevel(x,y,stride,h,true);
				if (ch<editor.channels()) {
					char label[4];
					std::snprintf(label,sizeof(label),"%d",ch+1);
					SetAPen(rp,1);
					SetBPen(rp,0);
					Move(rp,x+5,y+9);
					Text(rp,label,std::strlen(label));
				}
			}
			if (ch>=editor.channels()) continue;
			TPlayerChannelInfo voice={};
			const auto *sample=audio.scope(ch,voice);
			bool muted=ch<16 && (editor.muted&(1u<<ch));
			bool active=editor.playing && sample && sample->sample && sample->samplen && !muted;
			unsigned state=muted ? 1 : active ? (voice.instrument<<8)|voice.volume : 0;
			if (!all && state==scopeState[c]) continue;
			scopeState[c]=state;
			int left=x+(ch<9?14:22), base=y+h/2;
			SetAPen(rp,0);
			RectFill(rp,left,y+2,x+stride-3,y+h-3);
			SetAPen(rp,muted?3:1);
			if (!active) RectFill(rp,left,base,x+stride-4,base);
			else {
				const bool wide=sample->type&16;
				Move(rp,left,base);
				for (int k=0;k<32;++k) {
					const int i=k%sample->samplen;
					const int value=wide ? reinterpret_cast<const short *>(sample->sample)[i]>>8 : sample->sample[i];
					Draw(rp,left+2*k,base+value*int(voice.volume)*(h/2-2)/32768);
				}
			}
		}
	}
public:
	void releaseCache()
	{
		if (cache.BitMap) {
			WaitBlit();
			FreeBitMap(cache.BitMap);
			cache.BitMap=nullptr;
		}
		cachedRows=0;
	}
	void allocateCache()
	{
		if (!grid.width || !paging() || cache.BitMap) return;
		InitRastPort(&cache);
		cache.BitMap=AllocBitMap(grid.width,rows*8,2,0,nullptr);
		SetFont(&cache,window->RPort->Font);
		SetDrMd(&cache,JAM2);
	}
	bool prepareRow()
	{
		if (!cache.BitMap || !paging()) return false;
		int page=(editor.row/rows+1)*rows;
		int order=editor.order;
		if (page>=editor.rows(order)) {
			page=0;
			if (!editor.loop && ++order>=int(editor.orders())) order=0;
		}
		if (page!=cachedPage || order!=cachedOrder) {
			cachedPage=page;
			cachedOrder=order;
			cachedRows=0;
		}
		if (cachedRows>=rows) return false;
		line(&cache,8*cachedRows,page+cachedRows,order);
		++cachedRows;
		return true;
	}
	void message(const char *text)
	{
		if (med) { setLabel(StatusText,text); return; }
		auto *rp=window->RPort;
		SetDrMd(rp,JAM2);
		SetAPen(rp,1);
		RectFill(rp,0,grid.y,grid.width-1,top-1);
		SetAPen(rp,2);
		SetBPen(rp,1);
		Move(rp,32,top-4);
		Text(rp,text,std::strlen(text));
	}
	void time(unsigned elapsed)
	{
		if (!med || seconds==elapsed) return;
		seconds=elapsed;
		char timer[16];
		std::sprintf(timer,"%02u:%02u",elapsed/60,elapsed%60);
		setLabel(TimerValue,timer);
	}
	void drawWave()
	{
		if (!wave) { message("No RAM for waveform"); return; }
		RastPort rp;
		InitRastPort(&rp);
		rp.BitMap=wave;
		const auto &view=stroke.active?stroke.preview:editor.sample.graph();
		bool partial=stroke.active && view.freehand;
		int left=partial?stroke.left:0,right=partial?stroke.right:graph.width;
		SetAPen(&rp,1);
		RectFill(&rp,left,0,right-1,graph.height-1);
		NativeSamplePlot plot={&rp,left,right,0,3,2};
		view.plot(plot);
		BltBitMapRastPort(wave,left,0,window->RPort,graph.x+left,graph.y,right-left,graph.height,0xc0);
	}
	bool dragging() const { return stroke.active; }
	void moveStroke(int x,int y)
	{
		if (!(window->Flags&WFLG_WINDOWACTIVE)) {
			stroke.active=false;
			drawWave();
		} else if (stroke.move(x-graph.x,y-graph.y)) drawWave();
	}
	void sampleCommand(Action key,int value)
	{
		const char *error=editor.sample.command(editor.song,key,value,editor.dirty,&stroke);
		message(error?error:"");
		editor.sample.update(*this);
		if (key==PCMLoop || key==PCMLoopRange || (key>=PCMLoopDec && key<=PCMNextZero))
			editor.update(*this,AvailMem(MEMF_CHIP));
		drawWave();
	}
	void endStroke(int x,int y)
	{
		if (stroke.finish(x-graph.x,y-graph.y)) sampleCommand(PCMGraph,0);
	}
	Action hit(int x,int y,unsigned qualifier)
	{
		if (wave && !editor.playing && stroke.begin(editor.sample.graph(),x-graph.x,y-graph.y)) {
			audio.stop();
			drawWave();
			return None;
		}
		if (grid.width && x>=origin && y>=top && y<top+8*rows && (x-origin)/stride<tracks) {
			const bool extend=qualifier&(IEQUALIFIER_LSHIFT|IEQUALIFIER_RSHIFT);
			if (editor.point(first+(x-origin)/stride,editor.row+(y-top)/8-rows/2,extend)) draw(extend);
		} else if (!med && y>=scopes.y && y<scopes.y+scopes.height && x>=origin) {
			int c=(x-origin)/stride;
			if (c<tracks && first+c<16 && first+c<editor.channels()) return Action(Mute0+first+c);
		}
		return None;
	}
	void scrollTo(int track)
	{
		if (track<0 || track+tracks>editor.channels() || first==track) return;
		editor.channel=track>first ? track+tracks-1 : track;
		draw(false);
	}
	void draw(bool all)
	{
		const auto &e=editor;
		auto *rp=window->RPort;
		if (all || e.order!=oldOrder) e.update(*this,AvailMem(MEMF_CHIP));
		SetDrMd(rp,JAM2);
		if (!grid.width) {
			if (graph.width && (all || !e.playing)) drawWave();
			if (med) spectrum(all);
			return;
		}
		int offset=first;
		if (e.channel>=first+tracks) first=e.channel-tracks+1;
		if (e.channel<first) first=e.channel;
		if (offset!=first) all=true;
		if (!med && all) {
			GT_SetGadgetAttrs(scroll,window,nullptr,GTSC_Top,first,TAG_DONE);
			message(e.editing?"EDIT  /  HELP TO STOP EDITING":"NOTE  /  HELP TO RECORD");
		}
		TextFont *saved=rp->Font;
		if (med && tracks==4) SetFont(rp,&wide);
		int delta=e.row-oldRow;
		int highlight=paging()?e.row%rows:rows/2;
		int base=e.row-highlight;
		bool samePage=paging() && oldRow-oldHighlight==base;
		if (all || oldOrder!=e.order || (!samePage && (paging() || delta>1 || delta< -1))) {
			int rendered=0;
			if (paging() && cache.BitMap && cachedRows && cachedPage==base && cachedOrder==e.order) {
				rendered=cachedRows;
				BltBitMapRastPort(cache.BitMap,0,0,rp,0,top,grid.width,rendered*8,0xc0);
			}
			for (int i=rendered;i<rows;++i) {
				line(rp,top+8*i,base+i,e.order);
			}
			cachedRows=0;
			dividers();
		} else {
			mark(oldColumn,oldHighlight);
			if (!samePage) {
				if (delta) {
					ClipBlit(rp,0,top+(delta>0?8:0),rp,0,top+(delta<0?8:0),grid.width,8*(rows-1),0xc0);
					int i=delta>0?rows-1:0;
					line(rp,top+i*8,base+i,e.order);
				}
				if (!e.playing) line(rp,top+highlight*8,e.row,e.order);
				dividers();
			}
		}
		mark(e.channel,highlight);
		oldHighlight=highlight;
		SetFont(rp,saved);
		drawScopes(all);
		oldRow=e.row;
		oldColumn=e.channel;
		oldOrder=e.order;
	}
};

static GadToolsUI ui;
static ULONG now()
{
	// Intuition's CurrentTime can still reflect the Play input event
	// after the initial redraw. Read the device at the actual row start.
	timeval t;
	GetSysTime(&t);
	return ULONG(t.tv_secs)*1000000ul+t.tv_micro;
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
	Byte *data=length>=LONG(empty) ? (Byte *)AllocMem(length,MEMF_CLEAR) : nullptr;
	bool ok=data!=nullptr;
	if (ok && file) ok=Read(file,data,length)==length;
	if (file) Close(file);
	if (ok && !path) {
		data[950]=1;
		std::memcpy(data+1080,"M.K.",4);
		std::memcpy(data,"Untitled",8);
	}
	Editor replacement;
	replacement.layout=editor.layout;
	if (ok && replacement.song.attach(data,length)) {
		releaseSong();
		editor=std::move(replacement);
		return true;
	}
	if (data) FreeMem(data,length);
	if (!path) return false;
	replacement.imported.reset(new XModule);
	if (replacement.imported->loadModule(path)!=MP_OK) return false;
	const auto &h=replacement.imported->header;
	if (!h.ordnum || h.ordnum>256 || !h.channum || h.channum>64) return false;
	for (unsigned i=0;i<h.ordnum;++i)
		if (h.ord[i]>=h.patnum || !replacement.rows(i)) return false;
	replacement.bpm=h.speed;
	replacement.speed=h.tempo;
	replacement.volume.master=XModule::vol255to64(h.mainvol);
	for (int c=0;c<16;++c) replacement.volume.levels[c]=h.trackVolume(c);
	releaseSong();
	editor=std::move(replacement);
	return true;
}

static bool confirm(const char *message)
{
	EasyStruct ask={sizeof(ask),0,(STRPTR)MILKYTRACKER_VERSION_STRING,(STRPTR)message,(STRPTR)"Discard|Cancel"};
	return EasyRequest(ui.window,&ask,nullptr)==1;
}

static const char *requestFile(bool save,const char *path)
{
	if (!path[0]) {
		return "Enter a module path in the File field";
	}
	if (save && editor.imported) return "Read-only module";
	if (!save) return load(path) ? "Loaded" : "Cannot load module. Check format and RAM.";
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
	ui.releaseCache();
	editor.action(Stop);
}

static int request(const char *text,const char *buttons="OK")
{
	EasyStruct ask={sizeof(ask),0,(STRPTR)MILKYTRACKER_VERSION_STRING,(STRPTR)text,(STRPTR)buttons};
	return EasyRequest(ui.window,&ask,nullptr);
}

static bool acceptFile()
{
	const bool save=editor.files.saving();
	const char *name=ui.entry(AcceptFile);
	if (!*name) { ui.setLabel(StatusText,"Enter a filename"); return true; }
	char path[512];
	std::snprintf(path,sizeof(path),"%s",ui.entry(Directory));
	if (!AddPart(path,(STRPTR)name,sizeof(path))) return true;
	if (!save && editor.dirty && !confirm("Discard unsaved edits?")) return true;
	const char *result=requestFile(save,path);
	if (std::strcmp(result,"Loaded") && std::strcmp(result,"Saved")) {
		ui.setLabel(StatusText,result);
		return true;
	}
	editor.pages=MEDNavigation();
	return ui.rebuild();
}

static bool dispatch(Action a,int input=0)
{
	auto &e=editor;
	if (a==None) return true;
	if (!e.allows(a)) { ui.message("Read-only module. Editing requires MOD."); return true; }
	if (a==TrackerActions::Open || a==Save || a==FilePage) {
		stopPlayback();
		e.files.format=FormatMOD;
		e.files.choose(a==FilePage ? TrackerActions::Open : a);
		if (e.pages.active==FilePage) {
			e.files.update(ui);
			if (a!=FilePage && *ui.entry(AcceptFile)) return acceptFile();
			return true;
		}
		e.navigate(FilePage);
		return ui.rebuild();
	}
	if (a==AcceptFile) return acceptFile();
	if (a==SelectEntry || a==SelectVolume || a==Directory || a==Parent || a==Rescan)
		return ui.browse(a,input);
	if (a==Quit || a==Stop || a==ClearSong) {
		stopPlayback();
		if (a!=Stop && (!e.dirty || confirm("Discard unsaved edits?"))) {
			if (a==Quit) return false;
			load(nullptr);
			return ui.rebuild();
		}
		ui.draw(true);
		return true;
	}
	if (a==Settings || a==OpenSection || a==About) {
		stopPlayback();
		auto section=TrackerSection(input);
		if (a==Settings || section==TrackerSection::Configuration) {
			int result=request("Editor layout","Standard|Classic UX|OctaMED|Cancel");
			if (result) {
				e.layout=Editor::Layout(result-1);
				e.transpose.picking=0;
				e.pages=MEDNavigation();
				return ui.rebuild();
			}
		} else request("MilkyTracker 68000   MOD editor\nReturn  Play    Space  Stop    Help  Edit\nF1/F2  Octave   Del  Clear    Esc  Quit");
		ui.draw(true);
		return true;
	}
	if (a==LoopStart || a==LoopLength) {
		const bool ok=e.changeLoop(ui.entry(LoopStart),ui.entry(LoopLength));
		ui.setLabel(StatusText,ok?"":"Check loop bounds/alignment");
		e.update(ui,AvailMem(MEMF_CHIP));
		if (ok && e.showingSample()) ui.drawWave();
		return true;
	}
	if (a==InstrumentName) {
		e.renameInstrument(ui.entry(InstrumentName));
		e.update(ui,AvailMem(MEMF_CHIP));
		return true;
	}
	if (a==SetTitle) {
		std::strncpy((char *)e.song.bytes,ui.entry(LISTBOX_SONGTITLE),20);
		e.dirty=true;
		return true;
	}
	if (a==PlayPage || a==RangePage || a==TransposePage || a==BlockPage || a==VolumePage ||
	    a==PatternPage || a==InstrumentPage || a==SamplePage) {
		if (e.pages.shows(a)) return true;
		stopPlayback();
		e.navigate(a);
		return ui.rebuild();
	}
	if (a>=PCMGraph && a<=PCMFromLoop && e.showingSample()) {
		const bool playing=e.playing;
		stopPlayback();
		if (playing) ui.draw(true);
		if (a==PCMPlayRange || a==PCMPlayDisplay) {
			ui.message(audio.audition(e,a==PCMPlayRange) ? "" : "Cannot play selection");
			return true;
		}
		if (a>=PCMLength && a<=PCMPhase && !MEDSampleEditor::number(ui.entry(a),input)) {
			e.sample.update(ui);
			ui.message("Enter a number");
			return true;
		}
		ui.sampleCommand(a,input);
		return true;
	}
	if (a>=AffectSong && a<=CancelNotePick) {
		const auto before=e.transposeView();
		const auto confirmSong=[]() { return request("Change all MOD patterns?","Change|Cancel")==1; };
		const char *error=e.editTranspose(a,input,a==SetAnnotation ? ui.entry(a) : nullptr,confirmSong);
		if (!error && MEDTransposeDialog::editsPattern(a)) ui.draw(true);
		else e.transposeView().update(ui,&before,a);
		if (error) ui.message(error);
		else if (a==SetAnnotation || (a>=PlayTransposeDown && a<=PlayTransposeUp))
			ui.message("Session only in MOD");
		else ui.message(e.transpose.picking ? "Play a note or Esc" : "");
		return true;
	}
	if (Editor::rangeCommand(a)) {
		const bool entry=a==EchoDistance || a==EchoMinimum;
		const auto before=e.range;
		const char *error=entry && !MEDSampleEditor::number(ui.entry(a),input)
			? "Enter a number" : e.editRange(a,input);
		if (entry) {
			ui.setValue(a,a==EchoDistance ? e.range.distance : e.range.minimum,MEDRangeView::echoLimit(a));
		} else if (!error && !e.playing && a>=RangeSelectTrack && a<=RangeEcho) {
			ui.draw(true);
		} else {
			e.range.update(ui,&before);
			if (before.chord!=e.range.chord) ui.select(ToggleChord,e.range.chord);
		}
		if (error || (a>=RangeSelectTrack && a<=RangeEcho) || entry)
			ui.message(error ? error : a==RangeCopy ? "Copied" : "");
		return true;
	}
	if (a>=VolumeTrack0 && a<=MasterUp10) {
		const auto before=e.volume;
		const bool entry=a==SetTrackVolume || a==SetMasterVolume;
		if (!entry || MEDVolumeView::parse(ui.entry(a),input)) e.action(a,input);
		const int track=e.volume.selected;
		if (e.playing) {
			for (int i=0;i<e.channels() && i<16;++i)
				if (before.master!=e.volume.master || before.levels[i]!=e.volume.levels[i])
					audio.volume(e,i);
		}
		e.volume.update(ui,&before);
		if (entry) ui.setValue(a,a==SetTrackVolume ? e.volume.levels[track] : e.volume.master,64);
		return true;
	}
	if (Editor::blockCommand(a)) {
		const bool copy=a==CopyTrack || a==CopyBlock;
		if (!e.action(a)) {
			if (e.playing && !copy) ui.message("Stop playback to edit");
			else if (a>=Mark1 && a<=MarkRow) ui.message("No RAM for marks");
			else ui.message(copy || a==CutTrack || a==CutBlock ? "No RAM for buffer" : "Buffer empty");
		} else {
			if (!copy && a!=FreeBuffer) ui.draw(true);
			ui.message(a==FreeBuffer ? "Buffer freed" : copy ? "Copied" : "");
		}
		return true;
	}
	const int oldInstrument=e.instrument;
	if (!e.action(a,input)) {
		ui.message(e.playing?"Stop playback to edit":"Outside MOD limits");
		return true;
	}
	if (a==SetBPM || a==SetTicks || a==Slower || a==Faster || a==FewerTicks || a==MoreTicks)
		audio.tempo(e);
	if (a>=Mute0 && a<=Mute15) audio.mute(e,a-Mute0);
	else if (a==Play || a==PlayBlock || a==ContinueSong || a==ContinueBlock) {
		audio.stop();
		ui.allocateCache();
		ui.draw(true);
		if (!audio.start(e)) {
			stopPlayback();
			ui.draw(true);
			request("MilkyPlay could not start Paula playback");
		} else {
			started=now();
			ui.time(0);
		}
		return true;
	}
	if (!e.playing && e.layout!=Editor::Octamed && (a==DuplicateOrder || a==InsertOrder || a==InsertAdvance || a==DeleteOrder ||
		a==Longer || a==Shorter || a==IncBlock || a==DecBlock)) return ui.rebuild();
	if (a<CursorUp || a>CursorRight) e.update(ui,AvailMem(MEMF_CHIP));
	if (!e.playing || (a>=Mute0 && a<=Mute15)) ui.draw(a==ToggleEntry);
	else if (e.showingSample() && oldInstrument!=e.instrument) ui.drawWave();
	return true;
}

static bool gadget(int id,int input,unsigned qualifier)
{
	// GadTools delivers the signed slider level in the unsigned IDCMP code.
	if (id==SetPlayTranspose && editor.palPage()) input=WORD(input);
	if (!editor.palPage()) {
		if (id==SetFirstTrack) {
			ui.scrollTo(input);
			return true;
		}
		if (id==BUTTON_ORDERLIST_EXTENT || id==BUTTON_SPEEDCONTAINERFLIP) {
			if (editor.playing) { ui.message("Stop playback to change panel layout"); return true; }
			auto &p=editor.panels;
			if (id==BUTTON_ORDERLIST_EXTENT) p.extendedOrders=!p.extendedOrders;
			else p.flippedSpeed=!p.flippedSpeed;
			return ui.rebuild();
		}
	}
	if (!editor.supports(id)) {
		ui.message("Unavailable in the 68000 editor");
		return true;
	}
	if (editor.palPage() && id>=History && id<=FromRow) {
		editor.command(id,input);
		ui.select(id,editor.options.effects[id-History]);
		if (id==History) {
			audio.meters=ClassicMeters();
			ui.draw(false);
		}
		return true;
	}
	Action a=editor.command(id,input,qualifier&(IEQUALIFIER_LSHIFT|IEQUALIFIER_RSHIFT));
	return dispatch(a,input);
}

static bool key(unsigned code,unsigned qualifier)
{
	if (code&128) {
		if (editor.release(code&127)) ui.draw(true);
		return true;
	}
	const auto shortcut=MEDKeys::lookup(code,qualifier,true);
	if (shortcut==BlockPage || shortcut==VolumePage || shortcut==RangePage || shortcut==TransposePage || shortcut==PlayPage)
		return dispatch(shortcut);
	if (shortcut==MarkRow && !editor.showingSample() &&
	    (editor.pages.active==PlayPage || editor.pages.active==BlockPage)) return dispatch(shortcut);
	const bool trans=editor.pages.active==TransposePage;
	if (trans && editor.transpose.picking) {
		if (code==0x45) return dispatch(CancelNotePick);
		if (editor.pickTransposeNote(MEDKeys::noteOffset(code))) {
			editor.transposeView().update(ui);
			ui.message("");
			return true;
		}
	}
	const bool gridPage=editor.pages.active==RangePage || trans;
	if (editor.showingSample() || (editor.pages.active!=PlayPage && (!gridPage || code==0x45))) {
		if (code==0x40) return dispatch(Stop);
		if (!editor.showingSample() && (editor.pages.active==BlockPage || editor.pages.active==VolumePage)) {
			if (code==0x44) return dispatch(ContinueSong);
			if (code==0x4e || code==0x4f) return dispatch(code==0x4e ? CursorRight : CursorLeft);
		}
		if (code!=0x45) return true;
		stopPlayback();
		editor.cancelChord();
		editor.transpose.picking=0;
		editor.pages=MEDNavigation();
		return ui.rebuild();
	}
	if (shortcut>=RangeSlide1 && shortcut<=RangeSlideVolume) return dispatch(shortcut);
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
			if (editor.range.chord && (qualifier&IEQUALIFIER_REPEAT)) return true;
			editor.input(MEDKeys::noteOffset(code),code);
			ui.draw(true);
		}
		return true;
	}
}

static void run()
{
	for (;;) {
		while (auto *msg=GT_GetIMsg(ui.window->UserPort)) {
			const auto type=msg->Class;
			const UWORD code=msg->Code,qualifier=msg->Qualifier;
			const int x=msg->MouseX,y=msg->MouseY;
			const int id=type==IDCMP_GADGETUP ? ((Gadget *)msg->IAddress)->GadgetID : 0;
			GT_ReplyIMsg(msg);
			if (type==IDCMP_INACTIVEWINDOW) editor.cancelChord();
			if (type==IDCMP_RAWKEY && !key(code,qualifier)) return;
			if (type==IDCMP_GADGETUP && !gadget(id,code,qualifier)) return;
			if (type==IDCMP_MOUSEBUTTONS && code==SELECTDOWN) dispatch(ui.hit(x,y,qualifier));
			if (type==IDCMP_MOUSEBUTTONS && code==SELECTUP && ui.dragging()) ui.endStroke(x,y);
			if (type==IDCMP_REFRESHWINDOW) {
				GT_BeginRefresh(ui.window);
				ui.draw(true);
				GT_EndRefresh(ui.window,TRUE);
			}
		}
		if (ui.dragging()) {
			ui.moveStroke(ui.window->MouseX,ui.window->MouseY);
			WaitTOF();
		} else if (editor.playing) {
			const unsigned elapsed=(now()-started)/1000;
			const int bpm=editor.bpm,speed=editor.speed;
			if (audio.update(editor,elapsed)) {
				if (!editor.playing) stopPlayback();
				if (editor.bpm!=bpm || editor.speed!=speed) editor.updateTempo(ui,bpm,speed);
				if (editor.layout==Editor::Octamed) ui.time(elapsed/1000);
				ui.draw(false);
			}
			if (!ui.prepareRow()) WaitTOF();
		} else WaitPort(ui.window->UserPort);
	}
}
}

int main2(int argc,char **argv)
{
	IntuitionBase=(struct IntuitionBase *)OpenLibrary("intuition.library",39);
	GfxBase=(struct GfxBase *)OpenLibrary("graphics.library",39);
	GadToolsBase=OpenLibrary("gadtools.library",39);
	timerequest timer={};
	timer.tr_node.io_Message.mn_ReplyPort=CreateMsgPort();
	timer.tr_node.io_Message.mn_Length=sizeof(timer);
	if (timer.tr_node.io_Message.mn_ReplyPort && !OpenDevice(TIMERNAME,UNIT_MICROHZ,&timer.tr_node,0))
		TimerBase=timer.tr_node.io_Device;
	int result=20;
	if (IntuitionBase && GfxBase && GadToolsBase && TimerBase) {
		const char *path=nullptr;
		for (int i=1;i<argc;++i) {
			if (!stricmp(argv[i],"CLASSIC")) editor.layout=Editor::Classic;
			else if (!stricmp(argv[i],"OCTAMED")) editor.layout=Editor::Octamed;
			else path=argv[i];
		}
		// The no-exceptions build cannot recover from a failed new in
		// XModule's constructor. Check the fixed tables before loading
		// a module or starting an empty editor that could never play.
		const ULONG samples=sizeof(TXMSample)*MP_MAXSAMPLES;
		const ULONG instruments=sizeof(TXMInstrument)*256;
		const ULONG fixed=sizeof(XModule)+sizeof(TXMPattern)*256+instruments+samples;
		if (AvailMem(MEMF_PUBLIC)<fixed || AvailMem(MEMF_PUBLIC|MEMF_LARGEST)<std::max(samples,instruments))
			puts("Insufficient RAM for MilkyPlay's instrument and sample tables");
		else if (!load(path)) puts("Cannot open module with MilkyPlay");
		else if (!ui.open()) puts("Cannot open GadTools screen");
		else {
			run();
			result=0;
		}
		audio.stop();
		ui.close();
		releaseSong();
	}
	if (TimerBase) CloseDevice(&timer.tr_node);
	if (timer.tr_node.io_Message.mn_ReplyPort) DeleteMsgPort(timer.tr_node.io_Message.mn_ReplyPort);
	if (GadToolsBase) CloseLibrary(GadToolsBase);
	if (GfxBase) CloseLibrary((Library *)GfxBase);
	if (IntuitionBase) CloseLibrary((Library *)IntuitionBase);
	return result;
}
