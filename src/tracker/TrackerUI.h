// The tracker supplies geometry, semantic IDs and initial state. Backends own
// their widgets, fonts, event subscriptions and lifetime. No toolkit headers.
#ifndef TRACKER_UI_H
#define TRACKER_UI_H

// Shared section routing. A control chooses a section, never a toolkit
// window. Synth editing is an explicit action within the editors.
enum class TrackerSection { None, Configuration, Help, Instrument, Sample, Advanced, Transpose, Optimize, Midi, InstrumentMidi, Block, Library, Score, Volume, MEDTranspose, MEDEdit, MEDMisc, MEDPlay, MEDFiles, MEDSample, MEDTables };
TrackerSection trackerSectionFor(int control);

class TrackerUI
{
public:
	enum Kind { Panel, Button, Label, List, Peak, Scopes, Tabs, Pattern, Piano, Slider, Divider, Entry, Choice, Staff, Waveform };
	enum Style {
		Tiny=1, Flat=2, Toggle=4, Selected=8, Hidden=16, Caption=32,
		Accent=64, Vertical=128, Compact=256, Highlight=512,
		RaisedFrame=1024, InsetFrame=2048, Bold=4096, AlignRight=8192,
		First=16384, Up=32768, Down=49152, Last=65536, Left=81920, Right=98304,
		ArrowMask=114688, ClassicBevel=131072, ClassicCaption=262144, ClassicDigits=524288,
		AlignTop=1048576, MusicIcon=2097152, CenterText=4194304,
		Proportional=8388608, AdvanceIcon=16777216, Padded=33554432, LengthIcon=67108864,
		WideDigit=134217728, NarrowFigures=268435456, SpacedCaption=536870912,
		TransposeFont=1073741824
	};
	struct Range { int min,max,initial; };
	// Optional monochrome artwork for labels and buttons. Rows are packed
	// most significant bit first, padded to a byte. The layout owns the bits.
	struct Bitmap {
		int width,height;
		const unsigned char *bits;
		bool pixel(int x,int y) const { return bits[y*((width+7)/8)+x/8]&(128>>(x%8)); }
	};
	struct Item {
		Kind kind;
		int id, x, y, width, height;
		const char *text;
		unsigned style;
		const Range *range;
		const Bitmap *bitmap;
		Item()=default;
		constexpr Item(Kind k,int id,int x,int y,int w,int h,const char *label,unsigned flags,
		               const Range *values=nullptr,const Bitmap *art=nullptr)
			:kind(k),id(id),x(x),y(y),width(w),height(h),text(label),style(flags),range(values),bitmap(art) {}
	};
	virtual ~TrackerUI() {}
	// Each panel is followed by its children, in drawing order. Coordinates
	// are absolute so a backend can also implement the layout with gadgets.
	virtual void create(const Item &item)=0;
	virtual void endPanel()=0;
};

// Incremental updates are silent. Only user input generates commands.
class TrackerUIUpdates
{
public:
	virtual ~TrackerUIUpdates() {}
	virtual void setLabel(int id,const char *text)=0;
	virtual void setButtonText(int id,const char *text) { setLabel(id,text); }
	virtual void select(int id,bool on)=0;
	virtual void setEnabled(int,bool) {}
	virtual void setVisible(int,bool) {}
	virtual void setSwatch(int,unsigned short) {}
	virtual void setValue(int id,int value,int maximum)=0;
};

// Put the keyboard cursor into an existing editable field.
class TrackerUIEntries
{
public:
	virtual ~TrackerUIEntries() {}
	virtual void focusEntry(int id)=0;
};

// Silent operations on list controls. Scrolling must leave the selected
// row alone. A selection of -1 clears it without activating a command.
class TrackerUILists
{
public:
	virtual ~TrackerUILists() {}
	virtual int selectedRow(int id) const=0;
	virtual int firstRow(int id) const=0;
	virtual int visibleRows(int id) const=0;
	virtual void setFirstRow(int id,int row)=0;
	virtual void selectRow(int id,int row)=0;
	virtual void beginList(int id)=0;
	virtual void appendRow(int id,const char *label)=0;
	virtual void endList(int id)=0;
};

// Full-size native pattern view. The column boundaries also position
// the channel scopes and determine which track a click selects.
struct TrackerGrid {
	enum { Tracks=7, Rows=35, Left=3, Stride=11, Header=18, Scroll=16 };
	static int edge(int track) { return (Left+Stride*track)*8; }
	static TrackerUI::Item scroller(const TrackerUI::Item &grid,int id) {
		return {TrackerUI::List,id,grid.x,grid.y+grid.height-Scroll,grid.width,Scroll,"",0};
	}
};

inline int trackerScopeHeight(int height)
{
	// Keep the pattern aligned to eight-pixel text rows on PAL high-res.
	return height==256 ? 24 : 48*height/480;
}

void buildTrackerLayout(TrackerUI &ui, int width, int height, bool classic, int scopeHeight);

// Resolve alternate toolbar positions from the original layout each time.
struct TrackerPanelState {
	enum { HeaderHeight=118 };
	bool extendedOrders=false, flippedSpeed=false, samples=false;
	TrackerUI::Item resolve(int panel,TrackerUI::Item item) const;
	// Toolkits without retained layout descriptors can replay a single panel.
	static void describe(TrackerUI &ui,int panel,int width,bool classic);
};
#endif
