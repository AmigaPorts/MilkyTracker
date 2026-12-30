#ifndef TRACKER_MED_PLAY_LAYOUT_H
#define TRACKER_MED_PLAY_LAYOUT_H

#include "TrackerActions.h"
#include "TrackerUI.h"
#include "TempoReadout.h"

// Shared control rectangles for the v4 page selector and track switches.
TrackerUI::Item medToolbarPanel();
TrackerUI::Item medPageKey(int index);
TrackerUI::Item medMuteKey(int channel);

// FILES keeps the pending operation separate from the two format choices.
// Both Return in FILE and a confirmed list entry use this operation.
struct MEDFileView {
	using Action=TrackerActions::Action;
	enum { DirectorySize=512, FileSize=256 };
	static void describeEntry(char (&line)[100],const char *name,long long size,bool directory);
	static void describeDisk(char (&line)[100],long long blocks,long long used,long long freeBytes);
	Action command=TrackerActions::Open,format=TrackerActions::FormatMED,sample=TrackerActions::SampleWAV;
	static bool operation(Action a);
	bool choose(Action a);
	bool saving() const;
	const char *extension() const;
	void update(TrackerUIUpdates &ui) const;
	void updateFormats(TrackerUIUpdates &ui) const;
};

// Standard layouts choose an operation here, then use their own file requester.
struct MEDFileDialog : MEDFileView {
	enum { Width=308, Height=138, RowCount=5, MaxItems=5 };
	static void build(TrackerUI &ui);
	void refresh(TrackerUIUpdates &ui,const TrackerActions::ClassicOptions &options) const;
	Action handle(Action key,TrackerActions::ClassicOptions &options);
};

struct MEDTableDialog {
	enum { Width=308, Height=236, RowCount=12, MaxItems=8 };
	enum Part { Common, Tables, Wave, Bank };
	static void build(TrackerUI &ui,Part part);
	static bool entry(int id)
	{
		using namespace TrackerActions;
		return id==WaveIndex || id==WaveLength || id==WaveStretch || id==WaveVolume;
	}
	// These commands can replace buffers borrowed by the mixer and DMA.
	static bool changesBank(TrackerActions::Action action)
	{
		using namespace TrackerActions;
		return (action>=WaveLength && action<=WaveReset) || action==SynthSetLength;
	}
	static TrackerActions::Action field(int id)
	{
		using namespace TrackerActions;
		switch (id) {
		case SynthSelectWave: return WaveIndex;
		case SynthSetLength: return WaveLength;
		case SynthSetStretch: return WaveStretch;
		case SynthSetVolume: return WaveVolume;
		default: return entry(id) ? TrackerActions::Action(id) : None;
		}
	}
};

// Standard sample tools share the SMPED command IDs and inclusive range.
struct MEDSampleDialog {
	enum { Width=308, Height=238, RowCount=12, MaxItems=7, GraphWidth=288 };
	enum Part { Common, Effects, Wave };
	static void build(TrackerUI &ui,Part part);
	static bool entry(int id) { return id>=TrackerActions::PCMLength && id<=TrackerActions::PCMPhase; }
	static int digits(int id)
	{
		using namespace TrackerActions;
		if (id==PCMLength || id==PCMStart || id==PCMEnd) return 7;
		if (id==PCMDelay) return 5;
		if (id==PCMPitch || id==PCMDestination || id==PCMEchoCount || id==PCMDecay) return 3;
		return 4;
	}
	static bool includes(int id)
	{
		using namespace TrackerActions;
		return entry(id) || id==PCMResize || id==PCMWavePage || id==PCMGraph ||
		       (id>=PCMPickPitch && id<=PCMRecord) ||
#ifdef SYNTH
		       id==PCMToSynth ||
#endif
		       id==PCMDiscard || (id>=PCMChangeRate && id<=PCMFromLoop);
	}
	static bool inputCommand(int id)
	{
		return id>=TrackerActions::PCMStartTake && id<=TrackerActions::PCMInputError;
	}
};

// MISC snapshots the eight RGB4 words on entry, independently of
// the display's available pens or the desktop's 24-bit user theme.
class ModuleEditor;

struct MEDMiscView {
	unsigned short colors[8]={},original[8]={};
	int selected=0;
	bool embedded=false,attached=false;
	TrackerActions::Action armed=TrackerActions::None;

	void begin(const unsigned short *rgb,bool hasPalette);
	bool change(TrackerActions::Action action,int value);
	bool store(ModuleEditor &doc) const;
	void updateColors(TrackerUIUpdates &ui) const;
	void updateChoices(TrackerUIUpdates &ui) const;
	static void updateOptions(TrackerUIUpdates &ui,const TrackerActions::ClassicOptions &options,
	                          const TrackerActions::ClassicOptions *old=nullptr);
	const char *warning() const { return armed==TrackerActions::None ? "" : "Changes will be lost!"; }
};

struct MEDMiscDialog : MEDMiscView {
	enum { Width=308, Height=230, RowCount=10, MaxItems=8 };
	enum Target { ScrollableGrid, NativeScreen };
	explicit MEDMiscDialog(Target target=ScrollableGrid) : target(target) {}
	void build(TrackerUI &ui) const;
	void update(TrackerUIUpdates &ui,const TrackerActions::ClassicOptions &options) const;
	TrackerActions::Action handle(TrackerActions::Action action,int value,TrackerActions::ClassicOptions &options);
private:
	Target target;
};

struct MEDRangeView {
	int bank,firstTrack,lastTrack,firstRow,lastRow;
	unsigned selected;
	bool chord,reset;
	int distance,minimum;
	unsigned visibleMask(int left,int columns,int row) const
	{
		if (firstTrack<0 || row<firstRow || row>lastRow || lastTrack<left || firstTrack>=left+columns) return 0;
		const int start=firstTrack<left ? 0 : firstTrack-left;
		if (start>=32) return 0;
		const int end=lastTrack>=left+columns ? columns : lastTrack-left+1;
		return end>=32 ? ~0u<<start : (1u<<end)-(1u<<start);
	}
	static int echoLimit(int id) { return id==TrackerActions::EchoDistance ? 999 : 64; }
	static int echoValue(int id,int n)
	{
		return n<1 ? 1 : n>echoLimit(id) ? echoLimit(id) : n;
	}
	void update(TrackerUIUpdates &ui,const MEDRangeView *previous=nullptr) const;
};

// Single-command version of BLOCK and RANGE for the standard layout. The same
// command IDs feed the classic page and the compact dialog.
struct MEDBlockMenu {
	static unsigned interval(TrackerActions::Action a) {
		static const unsigned steps[]={1,2,3,4,8,16,0};
		return steps[a-TrackerActions::Mark1];
	}
	using Action=TrackerActions::Action;
	enum { Width=308, Height=238, RangeHeight=221, RowCount=11, RangeRows=9, MaxItems=8 };
	bool rangeMode=false;
	MEDRangeView range={};
	char summary[40]={},trackNumbers[16][4]={};
	int block,rows,tracks,factor;
	Action action;
	int value;
	char rowText[12],factorText[12];

	MEDBlockMenu(int index=0,int length=0,int width=0,int scale=2)
		:block(index),rows(length),tracks(width),factor(scale),action(TrackerActions::None),value(0),
		 rowText{},factorText{} {}
	void build(TrackerUI &ui);
	const char *choose(Action key,const char *lines,const char *scale);
	static bool opensDialog(Action key)
	{
		using namespace TrackerActions;
		return key==FilePage || key==PlayPage || key==EditPage || key==FocusInstrumentName || key==MiscPage || key==RangePage ||
		       key==VolumePage || key==TransposePage || key==LiveSynthPage;
	}
	static int fieldDigits(int id) { return id==TrackerActions::BlockRowsValue ? 4 : id==TrackerActions::EchoDistance ? 3 : 2; }
	static int switchIndex(int id);
	bool selected(int id) const;
	static bool firstField(int id) { return id==TrackerActions::BlockRowsValue || id==TrackerActions::EchoDistance; }
	static Action entryAction(int id)
	{
		if (id==TrackerActions::EchoDistance || id==TrackerActions::EchoMinimum) return TrackerActions::SetRangeOptions;
		return id==TrackerActions::BlockRowsValue ? TrackerActions::SetBlockRows : TrackerActions::SetFactor;
	}
};

struct MEDInstrumentView {
	enum { NameLength=22, NumericLength=10, FieldCount=8 };
	// The seven original string IDs are consecutive. Level is a slider
	// on the classic page and a decimal field in the standard dialog.
	static int fieldIndex(int id) { return id==TrackerActions::SampleLevel ? FieldCount-1 : id-TrackerActions::InstrumentName; }
	struct Fields {
		const char *text[FieldCount]={};
		const char *&operator[](int id) { return text[fieldIndex(id)]; }
		const char *operator[](int id) const { return text[fieldIndex(id)]; }
	};
	int number;
	const char *name;
	TrackerActions::InstrumentView details;
	void update(TrackerUIUpdates &ui,const MEDInstrumentView *old=nullptr) const;
	bool hasLoopFields() const { return details.length && details.kind!=TrackerActions::InstrumentView::Synth; }
	bool hasGateFields() const { return details.length && number>=1 && number<=63; }
	struct FieldLayout {
		struct Row { int id; const char *label; };
		Row rows[FieldCount];
		int count=0;
		void build(TrackerUI &ui) const;
		int height() const { return 51+17*count; }
	};
	FieldLayout fieldLayout() const;
	const char *validate(const Fields &fields,TrackerActions::InstrumentView &result) const;
	bool focusField(TrackerUIEntries &ui,TrackerActions::Action key) const;
	const char *validateLoop(const char *newStart,const char *newLength,int &offset,int &count) const;
	static bool repeats(int action);
	static int pitchStep(bool shift) { return shift ? 12 : 1; }
};

// The v4 numeric fields sit inside the frame. Their text baseline and
// capacity are independent of the platform's preferred control height.
struct MEDNumberField {
	int left,top,width,digits;
	explicit MEDNumberField(const TrackerUI::Item &item)
	{
		left=item.style&TrackerUI::Padded ? 4 : 2;
		top=item.height-9;
		width=item.width-2*left;
		digits=item.id>=TrackerActions::PCMLength && item.id<=TrackerActions::PCMPhase ? width/8 :
		       item.id>=TrackerActions::LoopStart && item.id<=TrackerActions::SampleDecay ? int(MEDInstrumentView::NumericLength) :
		       item.id==TrackerActions::SetBlockRows ? 4 :
		       (item.id>=TrackerActions::ScoreTranspose && item.id<=TrackerActions::ScoreEnd) ? 3 :
		       item.id==TrackerActions::EchoDistance || item.id==TrackerActions::EchoMinimum ? 3 : 2;
	}
};

struct MEDPlayView {
	TempoReadout link;
	unsigned char orders[256];
	int order,orderCount,soundMode,bpm,ticks;
	bool filter,stSlides,splitHQ,spd,playing,patternPlay,decimal;
};

struct MEDPlayDialog {
	enum { Width=308, Height=178, RowCount=7, MaxItems=7 };
	static void build(TrackerUI &ui);
	static void update(TrackerUIUpdates &ui,const MEDPlayView &view,bool beatMode,bool external,bool invalid);
	static bool arrow(int id) { return id>=TrackerActions::Slower && id<=TrackerActions::MoreTicks; }
	static TrackerActions::Action command(TrackerActions::Action key,bool shift);
};

struct MEDStatusView : MEDPlayView {
	int block,blockCount,ins,octave,step;
	unsigned songNumber,songCount;
	bool entry,chord;
	char instrument[24];
};

void buildMEDStatusLayout(TrackerUI &ui);
void updateMEDStatusLayout(TrackerUIUpdates &ui,const MEDStatusView &view,const MEDStatusView *previous);

struct MEDTransposeView : TrackerActions::TransposeView {
	enum { AnnotationLength=70, MaxShift=12 };
	int amount;
	char notes[2][4],annotation[AnnotationLength+1];
	void update(TrackerUIUpdates &ui,const MEDTransposeView *previous=nullptr,
	            TrackerActions::Action released=TrackerActions::None) const;
};

struct MEDTransposeDialog {
	enum { Width=308, Height=204, RowCount=9, MaxItems=8 };
	static void build(TrackerUI &ui);
	static bool editsPattern(TrackerActions::Action action);
};

struct MEDVolumeView {
	int bank,selected,master;
	unsigned char levels[16];
	static int adjusted(int current,int id,int input) {
		const int delta=step(id);
		return clamp(delta ? current+delta : input);
	}
	static bool parse(const char *text,int &value) {
		value=0;
		if (!text) return false;
		for (const char *p=text;*p;++p) {
			if (*p<'0' || *p>'9' || p-text>=2) return false;
			value=value*10+(*p-'0');
		}
		return true;
	}
	// The MED mixer stores 64 track gains, including unused tracks.
	bool hasLevels() const { return bank<64; }
	static int arrow(int id);
	static int step(int id);
	static int clamp(int n) { return n<1 ? 1 : n>64 ? 64 : n; }
	void update(TrackerUIUpdates &ui,const MEDVolumeView *previous=nullptr) const;
};

// Standard layout counterpart of the v4 VOL page. Rows are native
// groups in MUI and use the declared bounds inside the PPUI dialog.
struct MEDVolumeDialog {
	enum { Width=308, Height=130, RowCount=5, MaxItems=8 };
	static void build(TrackerUI &ui);
};

struct MEDPlayOptions {
	bool effects[4];
	TrackerActions::Action resolve(TrackerActions::Action action,int &input,const MEDPlayView &view);
};

void buildMEDWelcomeLayout(TrackerUI &ui);
void buildMEDSynthEmpty(TrackerUI &ui);
void buildMEDSampleLayout(TrackerUI &ui);
void buildMEDSynthLayout(TrackerUI &ui);
struct MEDScoreDialog {
	enum { Width=308, WideWidth=636, Height=232, RowCount=11, MaxItems=17 };
	static void build(TrackerUI &ui,bool compact);
};

struct MEDLibraryDialog {
	enum { Width=308, Height=206, RowCount=4, MaxItems=5 };
	static void build(TrackerUI &ui,bool amigaPaths);
};

void buildMEDLibraryLayout(TrackerUI &ui,bool scrollGadgets,bool amigaPaths);
void buildMEDBrowserLayout(TrackerUI &ui,int x,int y,int width,int height);
void buildMEDPageLayout(TrackerUI &ui,TrackerActions::Action page);
// The PAL toolbar ends where the pattern or lower editor begins.
struct MEDPALScreen {
	enum { Head, Toolbar, Body, Info, Meters, Count };
	static TrackerUI::Item region(int index);
	static TrackerUI::Item header(int index,const char *title);
	static TrackerUI::Item footer(int index);
	static void buildFooter(TrackerUI &ui);
	static void build(TrackerUI &ui,const char *title,TrackerActions::Action page,
	                  TrackerActions::Action lower=TrackerActions::PatternPage);
};
void buildMEDToolbarLayout(TrackerUI &ui,TrackerActions::Action page);
void buildMEDEditorLayout(TrackerUI &ui,int width,const char *title);
void showMEDEditorTools(TrackerUIUpdates &ui,bool tools);
void buildMEDPlayLayout(TrackerUI &ui);
void updateMEDPlayLayout(TrackerUIUpdates &ui,const MEDPlayOptions &options,
                         const MEDPlayView &view,const MEDPlayView *previous);

#endif
