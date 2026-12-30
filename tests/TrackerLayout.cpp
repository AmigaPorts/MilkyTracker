// The shared layout must be usable without linking either UI toolkit.
#include "TrackerUI.h"
#include "InstrumentRotation.h"
#include "TrackerPiano.h"
#include "SIPButtons.h"
#include "MEDPlayLayout.h"
#include "MEDEditView.h"
#include "MEDPalette.h"
#include "MEDNavigation.h"
#include "ControlIDs.h"
#include "ClassicGrid.h"
#include <cstdio>
#include <cstring>
#include <vector>

class LayoutRecorder : public TrackerUI
{
	std::vector<Item> items;
	bool panel=false;
public:
	bool valid=true;
	void create(const Item &item) override
	{
		if (item.kind==Panel) {
			if (panel) valid=false;
			panel=true;
		}
		if (item.width<=0 || item.height<=0 || item.x<0 || item.y<0 ||
		    item.x+item.width>640 || item.y+item.height>480) valid=false;
		if (!(item.style&Hidden) || item.id==BUTTON_INSTRUMENT_MAGIC) items.push_back(item);
	}
	void endPanel() override
	{
		if (!panel) valid=false;
		panel=false;
	}
	const Item *find(int id,Kind kind) const
	{
		for (const Item &item:items)
			if (item.id==id && item.kind==kind) return &item;
		return nullptr;
	}
	bool checkPanelReplay(int width,bool classic) const
	{
		for (int id:{CONTAINER_ORDERLIST,CONTAINER_SPEED,CONTAINER_INSTRUMENTLIST}) {
			if (id==CONTAINER_INSTRUMENTLIST && width!=320) continue;
			LayoutRecorder replay;
			TrackerPanelState::describe(replay,id,width,classic);
			auto *original=find(id,Panel);
			if (!original || !replay.valid || replay.panel || replay.items.empty()) return false;
			const auto *end=items.data()+items.size();
			for (const auto &item:replay.items) {
				if (original==end || item.id!=original->id || item.kind!=original->kind ||
				    item.x!=original->x || item.y!=original->y || item.width!=original->width ||
				    item.height!=original->height || item.style!=original->style) return false;
				++original;
			}
			if (original!=end && original->kind!=Panel) return false;
		}
		return true;
	}
	bool checkInstrumentPanel() const
	{
		auto *panel=find(CONTAINER_INSTRUMENTLIST,Panel);
		const auto *end=items.data()+items.size();
		if (!panel || !find(BUTTON_INSTRUMENTS_ROUNDROBIN,Button)) return false;
		for (auto *a=panel+1;a!=end && a->kind!=Panel;++a) {
			if (a->kind!=Button) continue;
			if (a->x<panel->x || a->x+a->width>panel->x+panel->width || a->width<1) return false;
			for (auto *b=a+1;b!=end && b->kind!=Panel;++b)
				if (b->kind==Button && a->x<b->x+b->width && b->x<a->x+a->width &&
				    a->y<b->y+b->height && b->y<a->y+a->height) return false;
		}
		return true;
	}
	bool checkSmall() const
	{
		if (!valid || panel || find(TABHEADER_CONTROL,Tabs) || !checkInstrumentPanel()) return false;
		TrackerPanelState flipped;
		flipped.samples=true;
		for (int id:{BUTTON_INSTRUMENT,BUTTON_INSTRUMENTS_ROUNDROBIN,BUTTON_INSTRUMENTS_PLUS,BUTTON_INSTRUMENTS_MINUS}) {
			const auto *button=find(id,Button);
			if (!button || !(flipped.resolve(CONTAINER_INSTRUMENTLIST,*button).style&Hidden)) return false;
		}
		for (const auto &i:items)
			if (i.x+i.width>320 || i.y+i.height>240) return false;
		for (int i=0;i<5;++i) {
			auto page=find(BUTTON_0+i,Button);
			if (!page || page->y!=225) return false;
		}
		auto grid=find(PATTERN_EDITOR,Pattern);
		auto keyboard=find(CONTAINER_INPUTDEFAULT,Panel);
		auto scopes=find(SCOPES_CONTROL,Scopes);
		auto menu=find(CONTAINER_MENU,Panel);
		int pianos=0;
		for (const auto &i:items) if (i.kind==Piano) {
			if (i.id!=PIANO_CONTROL) return false;
			if (i.width==316 && i.y==108 && i.height==87) pianos|=1;
			if (i.width==149 && i.y==109 && i.height==37) pianos|=4;
			if (i.width==182 && i.y==122 && i.height==37) pianos|=2;
		}
		for (int k=0;k<16;++k) if (!find(INPUT_BUTTON_0+k,Button)) return false;
		if (pianos!=7 || !find(BUTTON_JAMMENU_TOGGLEPIANOSIZE,Button) ||
		    !find(INPUT_BUTTON_EXPAND,Button) || !find(MAINMENU_HELP,Button) ||
		    !find(INPUT_BUTTON_SHRINK,Button)) return false;
		auto full=find(CONTAINER_INPUTEXTENDED,Panel);
		if (!full || full->y!=108 || full->height!=52) return false;
		int letters=0;
		for (auto a=full+1;a!=items.data()+items.size();++a) {
			if (a->x<full->x || a->y<full->y || a->x+a->width>320 || a->y+a->height>160) return false;
			for (auto b=full+1;b!=a;++b) {
				if (a->id==b->id) return false;
				if (a->x<b->x+b->width && b->x<a->x+a->width &&
				    a->y<b->y+b->height && b->y<a->y+a->height) return false;
			}
			if (auto key=TrackerInputKeys::find(a->id)) {
				if (a->kind!=Button || std::strcmp(a->text,key->plain)) return false;
				++letters;
			}
		}
		if (letters!=48) return false;
		return checkPanels() && grid && keyboard && scopes && menu && grid->y==0 && grid->width==320 &&
		       grid->height==keyboard->y && keyboard->y+keyboard->height==menu->y &&
		       menu->y==160 && scopes->y==menu->y && find(PIANO_CONTROL,Piano) &&
		       find(MAINMENU_ADVEDIT,Button) && find(MAINMENU_TRANSPOSE,Button) && find(MAINMENU_OPTIMIZE,Button) &&
		       find(MAINMENU_CONFIG,Button) && find(MAINMENU_INSEDIT,Button) && find(MAINMENU_SMPEDIT,Button);
	}
	bool checkPanels() const
	{
		if (!find(BUTTON_SAMPLE_LIST,Button) || !find(BUTTON_MIDI_PAGE,Button)) return false;
		const auto *chord=find(BUTTON_PATTERN_CHORD,Button);
		const auto *score=find(BUTTON_PATTERN_SCORE,Button);
		const auto *expand=find(BUTTON_PATTERN_EXPAND,Button);
		const auto *shrink=find(BUTTON_PATTERN_SHRINK,Button);
		if (!find(BUTTON_PATTERN_TOOLS,Button) || !chord || !(chord->style&Toggle) || !expand || !shrink ||
		    !score || chord->x+chord->width>score->x || score->x+score->width>expand->x || expand->x+expand->width>shrink->x) return false;
		const auto *orders=find(LISTBOX_ORDERLIST,List);
		const auto *repeat=find(BUTTON_ORDERLIST_REPEAT_PLUS,Button);
		const auto *speed=find(BUTTON_BPM_PLUS,Button);
		const auto *step=find(BUTTON_ADD_PLUS,Button);
		if (!orders || !repeat || !speed || !step || !find(BUTTON_ORDERLIST_EXTENT,Button) ||
		    !find(BUTTON_SPEEDCONTAINERFLIP,Button) || !find(BUTTON_ABOUT_ESTIMATESONGLENGTH,Button) ||
		    !find(PEAKLEVEL_CONTROL,Peak)) return false;
		TrackerPanelState alternate;
		alternate.extendedOrders=alternate.flippedSpeed=true;
		return orders->height==36 &&
		       alternate.resolve(CONTAINER_ORDERLIST,*orders).height==60 &&
		       (alternate.resolve(CONTAINER_ORDERLIST,*repeat).style&Hidden) &&
		       (alternate.resolve(CONTAINER_SPEED,*speed).style&Hidden) &&
		       alternate.resolve(CONTAINER_SPEED,*step).y==step->y-12 &&
		       TrackerPanelState().resolve(CONTAINER_SPEED,*step).y==step->y;
	}
	bool check(bool classic,int scopeHeight) const
	{
		if (!valid || panel || !checkInstrumentPanel() || (classic && !checkPanels())) return false;
		for (int id:{MAINMENU_PLAY_SONG,MAINMENU_PLAY_PATTERN,MAINMENU_STOP,MAINMENU_EDIT,
		             MAINMENU_LOAD,MAINMENU_CONFIG,MAINMENU_INSEDIT,MAINMENU_SMPEDIT,BUTTON_PATTERN_CHORD,
		             BUTTON_SAMPLE_LOAD,BUTTON_SAMPLE_SAVE,BUTTON_SAMPLE_EDIT_CLEAR,BUTTON_SAMPLE_LIST,BUTTON_MIDI_PAGE})
			if (!find(id,Button)) return false;
		if (!classic && !find(MAINMENU_HELP,Button)) return false;
		for (int id:{LISTBOX_ORDERLIST,LISTBOX_SONGTITLE,LISTBOX_INSTRUMENTS,LISTBOX_SAMPLES})
			if (!find(id,List)) return false;
		const Item *menu=find(CONTAINER_MENU,Panel);
		const Item *orders=find(CONTAINER_ORDERLIST,Panel);
		const Item *scopes=find(SCOPES_CONTROL,Scopes);
		const Item *pattern=find(PATTERN_EDITOR,Pattern);
		return menu && menu->y==(classic?64:88) && orders && orders->y==(classic?0:24) &&
		       (scopeHeight ? scopes && scopes->height==scopeHeight : !scopes) &&
		       pattern && pattern->y==118+scopeHeight && pattern->y+pattern->height==480;
	}
};

static bool checkClassicGrid()
{
	using TrackerActions::ClassicGrid;
	if (ClassicGrid::Top+ClassicGrid::Height!=197 ||
	    ClassicGrid::Top+ClassicGrid::CursorTop!=131 ||
	    ClassicGrid::Top+ClassicGrid::CursorBottom!=141) return false;
	for (int tracks : {12,16,24,32}) {
		ClassicGrid grid(tracks,true);
		if (grid.columns!=8 || grid.bank(7)!=0 || grid.bank(8)!=8 ||
		    grid.bank(tracks-1)!=(tracks-1)/8*8) return false;
		const int remaining=tracks-grid.bank(tracks-1);
		if (grid.hit(grid.left(remaining-1),0,remaining)!=remaining-1 ||
		    grid.hit(grid.left(remaining),0,remaining)!=-1) return false;
	}
	for (int tracks : {4,8,12,16}) {
		ClassicGrid grid(tracks);
		const int origin=tracks==4 ? 64 : tracks==8 ? 32 : 16;
		const int stride=tracks==4 ? 144 : tracks==8 ? 72 : 36;
		if (grid.hit(origin-1,0,tracks)!=-1 || grid.hit(origin,120,tracks)!=-1 ||
		    grid.hit(origin+stride*tracks,0,tracks)!=-1) return false;
		for (int c=0;c<tracks;++c) {
			if (grid.left(c)!=origin+c*stride ||
			    grid.label(c)!=2*origin-8+c*stride ||
			    grid.meter(c)!=(tracks==4 ? 150 : tracks==8 ? 67 : 33)+c*stride ||
			    grid.divider(c)!=origin+c*stride-1) return false;
			for (int r=0;r<15;++r) {
				int index=r*grid.columns+c;
				int input=-1;
				if (grid.click(grid.left(c),r*8,tracks,false,true,input)!=TrackerActions::GridSelect || input!=index ||
				    grid.click(grid.left(c),r*8,tracks,false,false,input)!=TrackerActions::MuteVisible || input!=c ||
				    grid.click(grid.left(c),r*8,tracks,true,false,input)!=TrackerActions::SelectRange || input!=index) return false;
				if (grid.hit(grid.left(c),r*8,tracks)!=index ||
				    grid.hit(grid.left(c)+stride-1,r*8+7,tracks)!=index) return false;
			}
		}
	}
	return ClassicGrid::instrumentDigit(31)=='V' && ClassicGrid::instrumentDigit(32)=='0';
}

// A backend with no toolkit must be able to consume the same hierarchy.
static bool checkPlayLayout()
{
	using namespace TrackerActions;
	struct Page : TrackerUI {
		std::vector<Item> stack;
		bool seen[ActionCount]={};
		bool valid=true;
		int panels=0,sliders=0;
		void create(const Item &item) override
		{
			if (item.id<0 || item.id>=ActionCount || (item.id && seen[item.id])) {
				valid=false;
				return;
			}
			seen[item.id]=true;
			if (!stack.empty()) {
				const Item &parent=stack.back();
				if (item.x<parent.x || item.y<parent.y ||
				    item.x+item.width>parent.x+parent.width ||
				    item.y+item.height>parent.y+parent.height) valid=false;
			} else if (item.id!=PlayPanel) valid=false;
			if (item.kind==Panel) {
				stack.push_back(item);
				++panels;
			}
			if (item.kind==Slider) {
				++sliders;
				if (!item.range || item.range->min!=1 ||
				    item.range->max!=(item.id==SetBPM?240:32)) valid=false;
			}
			if (item.id==Stop && (item.width!=48 || item.height!=18 || !(item.style&Bold))) valid=false;
		}
		void endPanel() override
		{
			if (stack.empty()) valid=false;
			else stack.pop_back();
		}
	} page;
	buildMEDPlayLayout(page);
	return page.valid && page.stack.empty() && page.panels==3 && page.sliders==2 &&
	       page.seen[Stop] && page.seen[Play] && page.seen[ContinueBlock] && page.seen[OrderBelow2];
}

static bool checkMEDSamplePage()
{
	using namespace TrackerActions;
	struct Layout : TrackerUI {
		bool seen[ActionCount]={};
		bool valid=true;
		void endPanel() override {}
		void create(const Item &item) override
		{
			if (item.x<0 || item.y<77 || item.x+item.width>640 || item.y+item.height>197) valid=false;
			if (item.id==None) return;
			if (item.id<PCMGraph || item.id>PCMFromLoop || seen[item.id]) { valid=false; return; }
			seen[item.id]=true;
			if (item.id==PCMLength && (item.x!=74 || item.y!=143 || item.width!=60 || item.height!=10)) valid=false;
			if (item.id==PCMMonitor && (item.x!=380 || item.y!=142 || item.width!=70 || item.height!=11)) valid=false;
			if (item.id==PCMRecord && (item.x!=450 || item.y!=142 || item.width!=70 || item.height!=11)) valid=false;
			if (item.id==PCMNoise && (item.x!=198 || item.y!=186 || item.width!=54 || item.height!=11)) valid=false;
			if (item.id==PCMNoiseLevel && (item.x!=252 || item.y!=187 || item.width!=36 || item.height!=10)) valid=false;
			if (item.id==PCMToSynth && (item.x!=380 || item.y!=153 || item.width!=37 || item.height!=11)) valid=false;
			if (item.id==PCMGraph) {
				if (item.kind!=Waveform || item.width!=640 || item.height!=64) valid=false;
			} else if (item.y<141) valid=false;
			else if (item.id>=PCMLength && item.id<=PCMPhase) {
				const int digits=item.id==PCMLength || item.id==PCMStart || item.id==PCMEnd ? 7 :
				                 item.id==PCMDelay || item.id==PCMPitch || item.id==PCMDestination ? 5 :
				                 item.id==PCMEchoCount ? 3 : 4;
				if (item.kind!=Entry || MEDNumberField(item).digits!=digits) valid=false;
			} else if (item.kind!=Button) valid=false;
		}
	} layout;
	buildMEDSampleLayout(layout);
	for (int i=PCMGraph;i<=PCMFromLoop;++i) if (!layout.seen[i]) return false;
	return layout.valid && medPageKey(11).id==SamplePage;
}

// Compare classic panels with their standard dialogs without linking either toolkit.
template<class Layout>
struct DialogControls : TrackerUI {
	bool seen[TrackerActions::ActionCount]={};
	bool valid=true;
	int bottom=0,right=0,rows=0,count=0;
	int width=Layout::Width,footer=30;
	bool classicPanel=false,blockEntries=false;
	void create(const Item &item) override
	{
		using namespace TrackerActions;
		if (item.kind==Panel) {
			if (classicPanel) { buildMEDPageLayout(*this,Action(item.id)); return; }
			if (item.y<bottom || item.y+item.height>Layout::Height-footer) valid=false;
			bottom=item.y+item.height;
			++rows;
			right=count=0;
			return;
		}
		if (rows) {
			if (++count>Layout::MaxItems || item.x<right ||
			    item.x+item.width>width || item.y+item.height>bottom) valid=false;
			right=item.x+item.width;
		}
		if (item.kind!=List && item.kind!=Button && item.kind!=Entry && item.kind!=Staff && item.kind!=Waveform &&
		    !(item.kind==Slider && (item.id==SetBPM || item.id==SetTicks || item.id==SetPlayTranspose || (item.id>=RedLevel && item.id<=BlueLevel)))) return;
		// In the compact BLOCK dialog a field and its Set button share a command.
		const int id=item.kind==Entry && blockEntries ? int(MEDBlockMenu::entryAction(item.id)) : item.id;
		if (id<=None || id>=ActionCount) { valid=false; return; }
		seen[id]=true;
	}
	void endPanel() override {}
};

static bool checkMEDScoreDialog()
{
	using namespace TrackerActions;
	DialogControls<MEDScoreDialog> classic;
	classic.classicPanel=true;
	buildMEDPageLayout(classic,NotationPage);
	for (bool small:{true,false}) {
		DialogControls<MEDScoreDialog> standard;
		if (!small) standard.width=MEDScoreDialog::WideWidth;
		standard.footer=19;
		MEDScoreDialog::build(standard,small);
		if (!classic.valid || !standard.valid || standard.rows!=MEDScoreDialog::RowCount ||
		    !standard.seen[ScoreEdit] || !standard.seen[ScoreBack] || !standard.seen[ScoreForward]) return false;
		for (int i=StaffClick;i<=ScoreLast;++i)
			if (!classic.seen[i] || !standard.seen[i]) return false;
	}
	return true;
}

static bool checkMEDLibraryDialog()
{
	using namespace TrackerActions;
	for (bool amiga:{true,false}) {
		DialogControls<MEDLibraryDialog> classic,standard;
		buildMEDLibraryLayout(classic,amiga,amiga);
		MEDLibraryDialog::build(standard,amiga);
		if (!classic.valid || !standard.valid || standard.rows!=MEDLibraryDialog::RowCount ||
		    !standard.seen[SelectName] || !standard.seen[SelectDir] || !standard.seen[ArmDelete]) return false;
		for (int i=0;i<ActionCount;++i) if (classic.seen[i]!=standard.seen[i]) return false;
	}
	return true;
}

static bool checkMEDMiscDialog()
{
	using namespace TrackerActions;
	DialogControls<MEDMiscDialog> layout;
	MEDMiscDialog page,native(MEDMiscDialog::NativeScreen);
	DialogControls<MEDMiscDialog> mui;
	page.build(layout);
	native.build(mui);
	if (!layout.valid || layout.rows!=MEDMiscDialog::RowCount ||
	    !mui.valid || mui.rows!=MEDMiscDialog::RowCount) return false;
	if (!layout.seen[MouseCursor] || !mui.seen[MouseCursor] ||
	    !layout.seen[EightColumns] || mui.seen[EightColumns]) return false;
	for (auto key:{WorkbenchClose,WorkbenchOpen,DepthTwo})
		if (layout.seen[key] || !mui.seen[key]) return false;
	for (int i=RedLevel;i<=Color7;++i) if (!layout.seen[i]) return false;
	struct Updates : TrackerUIUpdates {
		int levels[3]={},swatches[8]={};
		bool info=false,add=false,strip=false,pt=false,noteB=true;
		bool mouse=false,eight=false,depth=false;
		bool confirm=true,choices[3]={};
		void setEnabled(int id,bool on) override { if (id==ConfirmMisc) confirm=on; }
		void setLabel(int,const char *) override {}
		void select(int id,bool on) override {
			if (id==FileInfo) info=on;
			if (id==AddPaths) add=on;
			if (id==RemovePaths) strip=on;
			if (id==PTKeys) pt=on;
			if (id==NoteB) noteB=on;
			if (id==MouseCursor) mouse=on;
			if (id==EightColumns) eight=on;
			if (id==DepthTwo) depth=on;
			if (id>=ArmAll && id<=ArmQuit) choices[id-ArmAll]=on;
		}
		void setValue(int id,int n,int maximum) override {
			if (maximum==15 && id>=RedLevel && id<=BlueLevel) levels[id-RedLevel]=n;
		}
		void setSwatch(int id,unsigned short rgb) override {
			if (id>=Color0 && id<=Color7) swatches[id-Color0]=rgb;
		}
	} updates;
	ClassicOptions options;
	native.begin(MEDPalette::standardDefaults,false);
	native.update(updates,options);
	if (!updates.mouse || updates.depth || updates.eight) return false;
	for (auto key:{WorkbenchClose,WorkbenchOpen})
		if (page.handle(key,0,options)!=None || native.handle(key,0,options)!=key) return false;
	page.handle(DepthTwo,0,options);
	native.handle(EightColumns,0,options);
	if (options.depthTwo || options.eightColumns) return false;
	if (patternClick(false,options.mouseCursor)!=GridSelect || patternClick(true,options.mouseCursor)!=SelectRange) return false;
	native.handle(DepthTwo,0,options);
	native.handle(MouseCursor,0,options);
	native.update(updates,options);
	if (updates.mouse || !updates.depth || updates.eight ||
	    patternClick(false,options.mouseCursor)!=MuteVisible || patternClick(true,options.mouseCursor)!=SelectRange) return false;
	page.handle(MouseCursor,0,options);
	page.handle(EightColumns,0,options);
	updates.depth=false;
	page.update(updates,options);
	if (!updates.mouse || !updates.eight || updates.depth) return false;
	page.begin(MEDPalette::standardDefaults,false);
	for (int i=0;i<8;++i) {
		if (page.handle(Action(Color0+i),0,options)!=None || page.attached) return false;
		page.update(updates,options);
		const int rgb=MEDPalette::standardDefaults[i];
		if (updates.swatches[i]!=rgb || updates.levels[0]!=rgb>>8 ||
		    updates.levels[1]!=((rgb>>4)&15) || updates.levels[2]!=(rgb&15)) return false;
	}
	for (auto key:{SaveClassicPrefs,Optimize})
		if (!layout.seen[key] || page.handle(key,0,options)!=key) return false;
	if (updates.confirm || !layout.seen[ConfirmMisc] || page.handle(ConfirmMisc,0,options)!=None) return false;
	for (auto key:{ArmAll,ArmSong,ArmQuit}) {
		if (!layout.seen[key] || page.handle(key,0,options)!=None) return false;
		page.update(updates,options);
		if (!updates.confirm || !updates.choices[key-ArmAll]) return false;
		if (page.handle(key,0,options)!=None || page.handle(ConfirmMisc,0,options)!=None) return false;
		if (page.handle(key==ArmQuit ? ArmSong : ArmQuit,0,options)!=None ||
		    page.handle(key,0,options)!=None) return false;
		page.update(updates,options);
		for (int i=0;i<3;++i) if (updates.choices[i]!=(i==key-ArmAll)) return false;
		const auto command=key==ArmAll ? ClearAllConfirmed : key==ArmSong ? ClearSequence : Quit;
		if (page.handle(ConfirmMisc,0,options)!=command || page.handle(ConfirmMisc,0,options)!=None) return false;
		page.update(updates,options);
		if (updates.confirm || page.attached) return false;
	}
	page.handle(ArmAll,0,options);
	page.begin(MEDPalette::standardDefaults,false);
	if (page.handle(ConfirmMisc,0,options)!=None) return false;
	for (auto key:{FileInfo,AddPaths,RemovePaths,PTKeys,NoteB})
		if (!layout.seen[key] || page.handle(key,0,options)!=None) return false;
	page.update(updates,options);
	if (!updates.pt || updates.noteB || updates.info || !updates.add || !updates.strip || page.attached ||
	    page.change(RedLevel,16) || page.change(GreenLevel,-1)) return false;
	if (page.handle(ResetColors,0,options)!=PaletteChanged || !page.attached || page.colors[7]!=0xfcc ||
	    page.handle(UndoColors,0,options)!=PaletteChanged || page.attached || page.colors[7]!=0xeee) return false;
	page.begin(MEDPalette::defaults,true);
	page.change(Color1,0);
	page.change(RedLevel,11);
	page.change(GreenLevel,3);
	page.change(BlueLevel,0);
	page.update(updates,options);
	return updates.swatches[1]==0xb30 && page.change(UndoColors,0) && page.attached && page.colors[1]==0xccc;
}

static bool checkMEDEditDialog()
{
	using namespace TrackerActions;
	const int characters[]={0,4,5,7,8,9};
	const int editorColumns[]={0,1,2,5,6,7};
	for (int i=0;i<MEDStandardFields::Count;++i)
		if (MEDStandardFields::offset(i)!=characters[i] || MEDStandardFields::at(characters[i])!=i ||
		    MEDStandardFields::inner(i)!=editorColumns[i]) return false;
	if (MEDStandardFields::at(3) || MEDStandardFields::at(6)) return false;

	struct EditUpdates : TrackerUIUpdates {
		bool on[ActionCount]={},enabled[ActionCount]={};
		bool bank=false,left=false;
		int step=0;
		void setLabel(int id,const char *label) override {
			if (id==TrackBank) bank=!std::strcmp(label,"16 - 31");
			if (id==NumberProgram) left=!std::strcmp(label,"L");
		}
		void select(int id,bool value) override { on[id]=value; }
		void setEnabled(int id,bool value) override { enabled[id]=value; }
		void setValue(int id,int value,int maximum) override {
			if (id==SetSpacing && maximum==16) step=value;
		}
	} updates;
	bool mute[18]={};
	mute[16]=true;
	MEDEditView view={};
	view.readTracks(mute,17,18);
	view.spacing=3;
	view.program=10;
	view.update(updates,nullptr,true);
	if (!updates.bank || !updates.left || updates.step!=3 || !updates.on[LeftProgram] ||
	    !updates.enabled[Mute0] || updates.on[Mute0] || !updates.on[Mute0+1] ||
	    updates.enabled[Mute0+2] || updates.on[Mute0+2]) return false;
	const MEDEditView previous=view;
	view.readTracks(mute,15,18);
	view.program=1;
	view.update(updates,&previous,true);
	if (updates.bank || updates.left || updates.on[LeftProgram] || !updates.on[Mute0] ||
	    !updates.enabled[Mute0+15] || !updates.on[Mute0+15]) return false;

	DialogControls<MEDEditDialog> classic,standard;
	buildMEDPageLayout(classic,EditPage);
	MEDEditDialog::build(standard);
	if (!classic.valid || !standard.valid || standard.rows!=MEDEditDialog::RowCount) return false;
	for (int i=0;i<ActionCount;++i)
		if (standard.seen[i]!=(classic.seen[i] && i!=EditOctave9)) return false;
	return standard.seen[SetSpacing] && standard.seen[AdvanceFieldLeft] && standard.seen[PickBuffer];
}

static bool checkMEDTransposeDialog()
{
	using namespace TrackerActions;
	DialogControls<MEDTransposeDialog> classic,standard;
	buildMEDPageLayout(classic,TransposePage);
	MEDTransposeDialog::build(standard);
	if (!classic.valid || !standard.valid || standard.rows!=MEDTransposeDialog::RowCount) return false;
	for (int i=0;i<ActionCount;++i) {
		const bool step=i>=PrevSourceInstrument && i<=NextTargetInstrument;
		if (standard.seen[i]!=(classic.seen[i] || step)) return false;
	}
	return standard.seen[SetPlayTranspose] && standard.seen[SetAnnotation];
}

static bool checkMEDVolumeDialog()
{
	using namespace TrackerActions;
	DialogControls<MEDVolumeDialog> classic,standard;
	buildMEDPageLayout(classic,VolumePage);
	standard.footer=24;
	MEDVolumeDialog::build(standard);
	if (!classic.valid || !standard.valid || standard.rows!=MEDVolumeDialog::RowCount) return false;
	for (int i=0;i<ActionCount;++i) {
		const bool expected=i>=VolumeTrack0 && i<=MasterUp10;
		if (classic.seen[i]!=expected || standard.seen[i]!=expected) return false;
	}
	return true;
}

static bool checkMEDFileDialog()
{
	using namespace TrackerActions;
	DialogControls<MEDFileDialog> layout;
	MEDFileDialog::build(layout);
	if (!layout.valid || layout.rows!=MEDFileDialog::RowCount || !layout.seen[FileInfo] ||
	    !MEDBlockMenu::opensDialog(FilePage)) return false;
	struct Updates : TrackerUIUpdates {
		bool selected[ActionCount]={};
		void setLabel(int,const char *) override {}
		void select(int id,bool on) override { selected[id]=on; }
		void setValue(int,int,int) override {}
	} ui;
	MEDFileDialog files;
	ClassicOptions options;
	files.refresh(ui,options);
	if (!ui.selected[FormatMED] || !ui.selected[SampleWAV] || !ui.selected[FileInfo]) return false;
	if (files.handle(FileInfo,options)!=None || options.includeInfo) return false;
	const char *extensions[]={".med",".xm",".tmm",".mod"};
	for (auto sample:{SampleIFF,SampleWAV}) {
		if (!layout.seen[sample] || files.handle(sample,options)!=None) return false;
		for (int format=FormatMED;format<=FormatMOD;++format) {
			if (!layout.seen[format] || files.handle(Action(format),options)!=None) return false;
			files.refresh(ui,options);
			if (ui.selected[FileInfo]) return false;
			for (int id=SampleWAV;id<=FormatMOD;++id)
				if (ui.selected[id]!=(id==format || id==sample)) return false;
			for (auto key:{Open,Save,LoadInstrument,SaveInstrument,LoadSample,SaveSample}) {
				if (!layout.seen[key] || files.handle(key,options)!=AcceptFile || files.command!=key) return false;
				const char *suffix=key==Save ? extensions[format-FormatMED] : key==SaveInstrument ? ".xi" :
					key==SaveSample ? (sample==SampleIFF ? ".iff" : ".wav") : nullptr;
				if (files.saving()!=bool(suffix) || (suffix && std::strcmp(files.extension(),suffix))) return false;
			}
		}
	}
	return files.handle(MessageEditor,options)==MessageEditor && layout.seen[SampleTools] &&
	       files.handle(SampleTools,options)==SampleTools;
}

static bool checkMEDSampleDialog()
{
	using namespace TrackerActions;
	DialogControls<MEDSampleDialog> layout;
	MEDSampleDialog::build(layout,MEDSampleDialog::Common);
#ifdef SYNTH
	if (!layout.seen[PCMToSynth]) return false;
#endif
	auto wave=layout;
	MEDSampleDialog::build(layout,MEDSampleDialog::Effects);
	MEDSampleDialog::build(wave,MEDSampleDialog::Wave);
	if (!layout.valid || layout.rows!=MEDSampleDialog::RowCount || !wave.valid ||
	    !wave.seen[PCMWavePage] || !wave.seen[PCMGraph] || !wave.seen[PCMFreehand] ||
	    wave.seen[PCMNoise] || layout.seen[PCMGraph]) return false;
	for (int i=0;i<ActionCount;++i)
		if ((layout.seen[i] || wave.seen[i])!=MEDSampleDialog::includes(i)) return false;
	for (auto key:{PCMLength,PCMResize,PCMStart,PCMEnd,PCMRangeAll,PCMPlayRange,PCMUndo,PCMRedo,PCMFilter,PCMVolume,PCMNoise,
	               PCMPickPitch,PCMPickDestination,PCMChangeRate,PCMOctaveUp,PCMOctaveDown,PCMLoop,PCMLoopRange,PCMFromLoop,PCMMonitor,PCMRecord})
		if (!layout.seen[key]) return false;
	return true;
}

static bool checkMEDPlayDialog()
{
	using namespace TrackerActions;
	DialogControls<MEDPlayDialog> layout;
	MEDPlayDialog::build(layout);
	if (!layout.valid || layout.rows!=MEDPlayDialog::RowCount) return false;
	for (auto key:{Play,Stop,ContinueSong,PlayBlock,ContinueBlock,SetBPM,SetTicks,Slower,Faster,
	               FewerTicks,MoreTicks,ToggleTempoMode,Hex,Decimal,SampleFilter,ToggleSTSlides,SplitHQ})
		if (!layout.seen[key]) return false;
	for (int i=Channels4;i<=Channels8;++i) if (!layout.seen[i]) return false;
	struct Updates : TrackerUIUpdates {
		bool selected[ActionCount]={},disabled[ActionCount]={};
		int length=0,maximum=0;
		char rate[12]={},ticks[12]={};
		void setLabel(int id,const char *label) override {
			if (id==TempoValue) std::snprintf(rate,sizeof(rate),"%s",label);
			if (id==LengthValue) std::snprintf(ticks,sizeof(ticks),"%s",label);
		}
		void select(int id,bool on) override { selected[id]=on; }
		void setEnabled(int id,bool on) override { disabled[id]=!on; }
		void setValue(int id,int n,int max) override {
			if (id==SetTicks) length=n;
			if (id==SetBPM) maximum=max;
		}
	} ui;
	MEDPlayView v={};
	v.bpm=33; v.spd=true; v.ticks=12; v.soundMode=6; v.splitHQ=true;
	MEDPlayDialog::update(ui,v,false,false,false);
	if (std::strcmp(ui.rate,"033") || std::strcmp(ui.ticks,"0C") || ui.length!=12 || ui.maximum!=240 ||
	    !ui.selected[Channels6] || !ui.selected[SplitHQ] || ui.disabled[Channels6]) return false;
	v.playing=v.patternPlay=true;
	v.bpm=320; v.spd=false;
	MEDPlayDialog::update(ui,v,true,false,false);
	if (std::strcmp(ui.ticks,"12") || ui.maximum!=624 || !ui.selected[PlayBlock] || ui.selected[Play] ||
	    !ui.disabled[Channels6] || !ui.disabled[SplitHQ] || ui.disabled[SetBPM]) return false;
	MEDPlayDialog::update(ui,v,true,true,false);
	return ui.disabled[SetBPM] && ui.disabled[ToggleTempoMode] && !ui.disabled[SetTicks] &&
	       MEDPlayDialog::command(Play,true)==RecordSong && MEDPlayDialog::command(PlayBlock,true)==RecordBlock &&
	       MEDPlayDialog::command(SampleFilter,true)==WriteFilter && MEDPlayDialog::command(Stop,false)==Stop;
}

static bool checkMEDBlockMenu()
{
	using namespace TrackerActions;
	DialogControls<MEDTableDialog> tables;
	MEDTableDialog::build(tables,MEDTableDialog::Common);
	MEDTableDialog::build(tables,MEDTableDialog::Tables);
	if (!tables.valid || tables.rows!=MEDTableDialog::RowCount || !tables.seen[ToggleEntry] ||
	    !tables.seen[SynthTransition] || !tables.seen[SynthCommand]) return false;
	for (int i=SynthCell;i<=SynthCellLast;++i) if (!tables.seen[i]) return false;
	for (int i=SynthDigit;i<=SynthDigitLast;++i) if (!tables.seen[i]) return false;
	if (!MEDTableDialog::changesBank(WaveLength) || !MEDTableDialog::changesBank(SynthSetLength) ||
	    !MEDTableDialog::changesBank(WaveAppend) || !MEDTableDialog::changesBank(WaveReset) ||
	    MEDTableDialog::changesBank(WaveNext) || MEDTableDialog::changesBank(WaveDraw)) return false;
	DialogControls<MEDTableDialog> wave,bank;
	MEDTableDialog::build(wave,MEDTableDialog::Common);
	MEDTableDialog::build(wave,MEDTableDialog::Wave);
	MEDTableDialog::build(bank,MEDTableDialog::Common);
	MEDTableDialog::build(bank,MEDTableDialog::Bank);
	if (!wave.valid || !bank.valid || !wave.seen[SynthWaveGraph] || !wave.seen[SynthBankPage] ||
	    !bank.seen[SynthWavePage] || !tables.seen[SynthWavePage]) return false;
	for (int i=WaveIndex;i<=WaveReset;++i)
		if (!wave.seen[i] && !bank.seen[i]) return false;
	DialogControls<MEDBlockMenu> classic,standard;
	buildMEDPageLayout(classic,BlockPage);
	standard.blockEntries=true;
	MEDBlockMenu menu(0,64,4,2);
	menu.build(standard);
	if (!classic.valid || !standard.valid || standard.rows!=MEDBlockMenu::RowCount ||
	    !standard.seen[SetBlockRows] || !standard.seen[SetFactor] || !standard.seen[Mark16]) return false;
	for (int i=0;i<ActionCount;++i) {
		if ((classic.seen[i] || i==FilePage || i==PlayPage || i==EditPage || i==FocusInstrumentName || i==MiscPage || i==RangePage || i==VolumePage || i==TransposePage || i==LiveSynthPage)!=standard.seen[i]) return false;
		const bool accepted=!menu.choose(Action(i),"64","2");
		if (accepted!=standard.seen[i]) return false;
	}
	return !menu.choose(SetBlockRows,"256","") && menu.value==256 &&
	       menu.choose(SetBlockRows,"257","2") && menu.action==None &&
	       menu.choose(SetBlockRows,"-1","2") && menu.choose(SetBlockRows,"","2") &&
	       !menu.choose(Expand,"","4") && menu.value==4 && menu.choose(Expand,"","5") &&
	       menu.choose(Shrink,"","3") && !menu.choose(Shrink,"","2") &&
	       menu.choose(SetFactor,"","1") && !menu.choose(SetFactor,"","99") &&
	       !menu.choose(CopyBlock,"","") && menu.action==CopyBlock;
}

static bool checkMEDRangeMenu()
{
	using namespace TrackerActions;
	DialogControls<MEDBlockMenu> classic,standard;
	buildMEDPageLayout(classic,RangePage);
	MEDBlockMenu menu(0,64,32,2);
	menu.rangeMode=true;
	auto &v=menu.range;
	v.bank=16;
	v.firstRow=1; v.lastRow=10;
	v.firstTrack=14; v.lastTrack=18;
	v.minimum=1; v.distance=4;
	menu.build(standard);
	if (!standard.valid || standard.rows!=MEDBlockMenu::RangeRows || !standard.seen[SetRangeOptions]) return false;
	for (int i=RangeTrack0;i<=ChordReset;++i) {
		// Classic CHRD and RST are in their own nested panel.
		if (!standard.seen[i] || (i<ChordMode && !classic.seen[i])) return false;
		if (i!=EchoDistance && i!=EchoMinimum && menu.choose(Action(i),"4","1")) return false;
	}
	if (v.visibleMask(16,7,10)!=7 || v.visibleMask(11,5,1)!=24 || v.visibleMask(14,7,0) ||
	    v.visibleMask(19,5,3) || v.visibleMask(8,5,1) || v.visibleMask(15,5,11)) return false;
	v.firstTrack=0; v.lastTrack=31;
	if (v.visibleMask(0,32,1)!=0xffffffffu) return false;
	return !menu.choose(RangeSet,"","") && menu.action==None && v.selected==0xffff &&
	       !menu.choose(RangeTrack15,"","") && !menu.selected(RangeTrack15) && v.selected==0x7fff &&
	       !menu.choose(RangeClearTracks,"","") && !v.selected &&
	       menu.choose(RangeEcho,"0","1") && menu.choose(RangeEcho,"1000","1") &&
	       menu.choose(RangeEcho,"2","-1") && menu.choose(RangeEcho,"1","65") &&
	       !menu.choose(RangeEcho,"999","64") && menu.action==RangeEcho && v.distance==999 && v.minimum==64 &&
	       !menu.choose(SetRangeOptions,"4","1") && menu.action==SetRangeOptions;
}

static bool checkMEDNavigation()
{
	using namespace TrackerActions;
	struct Entries : TrackerUIEntries {
		int focused=None;
		void focusEntry(int id) override { focused=id; }
	} entries;
	for (auto kind:{InstrumentView::Sample,InstrumentView::Hybrid,InstrumentView::Synth}) {
		MEDInstrumentView view={1,"Test",{}};
		view.details.kind=kind;
		view.details.length=128;
		LayoutRecorder layout;
		view.fieldLayout().build(layout);
		const bool loops=kind!=InstrumentView::Synth;
		if (!layout.valid || !layout.find(InstrumentName,TrackerUI::Entry) ||
		    view.fieldLayout().count!=(loops ? 8 : 6) ||
		    bool(layout.find(LoopStart,TrackerUI::Entry))!=loops ||
		    bool(layout.find(LoopLength,TrackerUI::Entry))!=loops) return false;
		for (int id:{SamplePitch,SampleFine,SampleHold,SampleDecay,SampleLevel})
			if (!layout.find(id,TrackerUI::Entry)) return false;
		MEDInstrumentView::Fields values;
		if (loops) {
			values[LoopStart]="32";
			values[LoopLength]="96";
		}
		values[SamplePitch]="-48";
		values[SampleFine]="-8";
		values[SampleHold]="127";
		values[SampleDecay]="0";
		values[SampleLevel]="64";
		InstrumentView result;
		if (view.validate(values,result) || result.pitch!=-48 || result.fine!=-8 ||
		    result.hold!=127 || result.decay || result.level!=64 ||
		    result.start!=(loops?32u:0u) || result.repeat!=(loops?96u:0u)) return false;
		auto rejected=[&](Action id,const char *invalid) {
			auto bad=values;
			bad[id]=invalid;
			return view.validate(bad,result)!=nullptr;
		};
		if (!rejected(SamplePitch,"72") || !rejected(SamplePitch,"-49") ||
		    !rejected(SamplePitch,"-") || !rejected(SampleFine,"--1") ||
		    !rejected(SampleFine,"8") || !rejected(SampleFine,"-9") ||
		    !rejected(SampleHold,"128") || !rejected(SampleDecay,"-1") ||
		    !rejected(SampleLevel,"65") || !rejected(SampleLevel,"3x") ||
		    !rejected(SampleLevel,"9999999999")) return false;
		view.details.pitch=80;
		values[SamplePitch]="80";
		if (view.validate(values,result) || result.pitch!=80) return false;
		if (!view.focusField(entries,FocusInstrumentName) || entries.focused!=InstrumentName ||
		    view.focusField(entries,FocusLoopStart)!=loops ||
		    entries.focused!=(loops ? LoopStart : InstrumentName)) return false;
		int offset,count;
		if (view.validateLoop("32","96",offset,count) || offset!=32 || count!=96 ||
		    view.validateLoop("127","0",offset,count) || !view.validateLoop("32","97",offset,count) ||
		    !view.validateLoop("128","0",offset,count) || !view.validateLoop("","1",offset,count) ||
		    !view.validateLoop("0","-1",offset,count) || !view.validateLoop("0","9999999999",offset,count))
			return false;
		view.number=64;
		LayoutRecorder extended;
		view.fieldLayout().build(extended);
		if (extended.find(SampleHold,TrackerUI::Entry) || extended.find(SampleDecay,TrackerUI::Entry) ||
		    !extended.find(SampleLevel,TrackerUI::Entry)) return false;
		view.details.length=0;
		if (view.hasLoopFields() || view.fieldLayout().count!=1) return false;
	}
	const Action bodies[]={PatternPage,NotationPage,SampleList,LiveSynthPage,SamplePage};
	for (int top=PlayPage;top<=RangePage;++top) {
		const auto panel=Action(top);
		if (panel==FilePage) continue;
		for (auto body:bodies) {
			MEDNavigation pages;
			pages.navigate(panel);
			pages.navigate(body);
			if (!pages.shows(panel) || !pages.shows(body) || pages.navigate(panel) ||
			    pages.navigate(body) || pages.navigate(LoadInstrument)) return false;
			for (auto key:{FocusInstrumentName,ClearInstrumentName,FocusLoopStart}) {
				auto test=pages;
				if (key==FocusLoopStart && panel!=InstrumentPage) {
					if (test.requestInstrumentEntry(key)) return false;
					continue;
				}
				if (!test.requestInstrumentEntry(key)) return false;
				test.navigate(InstrumentPage);
				test.focusInstrumentEntry(entries);
				if (!test.shows(body) || entries.focused!=(key==FocusLoopStart ? LoopStart : InstrumentName)) return false;
				entries.focused=None;
				test.focusInstrumentEntry(entries);
				if (entries.focused!=None) return false;
			}
			if (!pages.navigate(FilePage) || !pages.shows(FilePage) || pages.shows(panel) ||
			    pages.shows(body) || pages.navigate(FilePage)) return false;
			for (auto next:bodies) {
				auto test=pages;
				if (!test.navigate(next) || !test.shows(next) || !test.shows(panel) ||
				    test.shows(FilePage)) return false;
			}
			for (int i=PlayPage;i<=RangePage;++i) {
				auto test=pages;
				if (i!=FilePage && (!test.navigate(Action(i)) || !test.shows(Action(i)) ||
				    !test.shows(body) || test.shows(FilePage))) return false;
			}
			if (!pages.navigate(About) || !pages.shows(About) || pages.shows(PlayPage) ||
			    pages.shows(PatternPage) || !pages.navigate(FilePage) || !pages.navigate(body) ||
			    !pages.shows(PlayPage) || !pages.shows(body)) return false;
		}
	}
	return true;
}

int main()
{
	for (bool classic : {false,true}) {
		LayoutRecorder pal;
		buildTrackerLayout(pal,640,256,classic,trackerScopeHeight(256));
		const auto *scope=pal.find(SCOPES_CONTROL,TrackerUI::Scopes);
		const auto *grid=pal.find(PATTERN_EDITOR,TrackerUI::Pattern);
		if (!pal.valid || !scope || !grid || scope->height!=24 ||
		    scope->y+scope->height!=grid->y || grid->y+grid->height!=256 ||
		    (grid->height-18-16)/8!=10) return 1;
	}
	{
		using namespace TrackerActions;
		int input=7;
		if (playButtonAction(MAINMENU_PLAY_SONG,true)!=RecordSong ||
		    playButtonAction(MAINMENU_PLAY_SONG,false)!=Play ||
		    playButtonAction(MAINMENU_PLAY_PATTERN,true)!=RecordBlock ||
		    playButtonAction(MAINMENU_PLAY_PATTERN,false)!=PlayBlock ||
		    playButtonAction(MAINMENU_STOP,true)!=None ||
		    recordingAction(Play,true,input)!=RecordSong ||
		    recordingAction(Play,false,input)!=Play ||
		    recordingAction(ContinueSong,true,input)!=ContinueSong ||
		    recordingAction(PlayBlock,true,input)!=RecordBlock ||
		    recordingAction(PlayBlock,false,input)!=PlayBlock ||
		    recordingAction(MuteVisible,true,input)!=ArmTrack || input!=7 ||
		    recordingAction(Mute15,false,input)!=Mute15 || input!=7 ||
		    recordingAction(Mute15,true,input)!=ArmTrack || input!=15 ||
		    recordingAction(Mute0,true,input)!=ArmTrack || input!=0 ||
		    recordingAction(SelectRange,true,input)!=SelectRange) return 1;
	}
	if (!checkMEDSamplePage()) return 1;
	if (!checkMEDScoreDialog()) {
		std::fprintf(stderr,"Invalid shared score controls\n");
		return 1;
	}
	if (!checkMEDLibraryDialog()) {
		std::fprintf(stderr,"SLIST layouts have different commands or invalid geometry\n");
		return 1;
	}
	if (!checkMEDRangeMenu()) {
		std::fprintf(stderr,"Invalid RANGE controls, selection or echo values\n");
		return 1;
	}
	if (!checkMEDMiscDialog()) {
		std::fprintf(stderr,"Invalid MISC controls or palette state.\n");
		return 1;
	}
	if (!checkMEDEditDialog()) {
		std::fprintf(stderr,"Invalid EDIT controls or standard dialog geometry.\n");
		return 1;
	}
	if (!checkMEDTransposeDialog()) {
		std::fprintf(stderr,"Invalid MED transpose dialog\n");
		return 1;
	}
	if (!checkMEDVolumeDialog()) {
		std::fprintf(stderr,"Invalid volume controls or missing VOL commands\n");
		return 1;
	}
	if (!checkMEDFileDialog()) {
		std::fprintf(stderr,"Invalid standard FILES controls\n");
		return 1;
	}
	if (!checkMEDSampleDialog()) {
		std::fprintf(stderr,"Invalid standard sample tools\n");
		return 1;
	}
	if (!checkMEDPlayDialog()) {
		std::fprintf(stderr,"Invalid standard PLAY controls\n");
		return 1;
	}
	if (!checkMEDBlockMenu()) {
		std::fprintf(stderr,"BLOCK layouts have different commands or invalid geometry or input\n");
		return 1;
	}
	if (!checkMEDNavigation()) {
		std::fprintf(stderr,"Invalid OctaMED page transition\n");
		return 1;
	}
	if (!checkPlayLayout() || !checkClassicGrid()) {
		std::fprintf(stderr,"Invalid classic grid geometry or hit testing\n");
		return 1;
	}
	{
		using namespace TrackerActions;
		if (editorAction(BUTTON_INSTRUMENT)!=ToggleInstrument ||
		    editorAction(BUTTON_INSTRUMENTS_ROUNDROBIN)!=ToggleRotation ||
		    editorAction(BUTTON_INSTRUMENTS_PLUS)!=AddInstrument ||
		    editorAction(BUTTON_INSTRUMENTS_MINUS)!=RemoveInstrument ||
		    editorAction(BUTTON_JAMMENU_NEXTINSTRUMENT)!=NextInstrument ||
		    editorAction(BUTTON_JAMMENU_PREVINSTRUMENT)!=PrevInstrument ||
		    editorAction(BUTTON_JAMMENU_NEXTORDERLIST)!=NextOrder ||
		    editorAction(BUTTON_JAMMENU_PREVORDERLIST)!=PrevOrder ||
		    editorAction(BUTTON_MENU_ITEM_ADDCHANNELS)!=MoreChannels ||
		    editorAction(BUTTON_MENU_ITEM_SUBCHANNELS)!=FewerChannels) return 1;
		if (channelCount(4,MoreChannels,32)!=6 || channelCount(6,FewerChannels,32)!=4 ||
		    channelCount(31,MoreChannels,32)!=32 || channelCount(2,FewerChannels,32)!=2) return 1;
		InstrumentRotation rotation;
		for (int start:{1,3}) {
			rotation.toggle(start);
			if (!rotation.choosing() || rotation.active() || rotation.next(5)!=5) return 1;
			rotation.select(4-start);
			if (!rotation.active() || rotation.start()!=1 || rotation.end()!=3 ||
			    !rotation.contains(2) || rotation.contains(4)) return 1;
			for (int expected:{1,2,3,1,2}) {
				if (rotation.next(0)!=0 || rotation.next(start)!=expected ||
				    rotation.current(start)!=expected || rotation.current(0)!=0) return 1;
			}
			rotation.limit(2);
			if (rotation.active() || rotation.current(4)!=4) return 1;
		}
		rotation.toggle(2);
		rotation.toggle(2);
		if (rotation.active() || rotation.choosing()) return 1;
		rotation.toggle(1);
		rotation.select(3);
		rotation.next(3);
		rotation.select(2);
		if (rotation.active() || rotation.next(2)!=2) return 1;
		if (adjustOctave(7,NextOctave)!=7 || adjustOctave(0,PrevOctave)!=0 ||
		    adjustOctave(4,PrevOctave)!=3 || adjustOctave(4,NextOctave)!=5 ||
		    adjustStep(16,MoreStep)!=0 || adjustStep(0,LessStep)!=16 ||
		    adjustStep(1,LessStep)!=0 || adjustStep(15,MoreStep)!=16) return 1;
		if (editorAction(BUTTON_ORDERLIST_INSERT)!=DuplicateOrder || editorAction(BUTTON_ORDERLIST_DELETE)!=DeleteOrder ||
		    editorAction(BUTTON_ORDERLIST_SEQENTRY)!=SeqOrder || editorAction(BUTTON_ORDERLIST_CLNENTRY)!=CloneOrder ||
		    editorAction(BUTTON_ORDERLIST_NEXT)!=IncBlock || editorAction(BUTTON_ORDERLIST_PREVIOUS)!=DecBlock ||
		    editorAction(BUTTON_ORDERLIST_SONGLENGTH_PLUS)!=Longer || editorAction(BUTTON_ORDERLIST_SONGLENGTH_MINUS)!=Shorter ||
		    editorAction(BUTTON_ORDERLIST_REPEAT_PLUS)!=IncRepeat || editorAction(BUTTON_ORDERLIST_REPEAT_MINUS)!=DecRepeat ||
		    editorAction(BUTTON_BPM_PLUS)!=Faster || editorAction(BUTTON_BPM_MINUS)!=Slower ||
		    editorAction(BUTTON_SPEED_PLUS)!=MoreTicks || editorAction(BUTTON_SPEED_MINUS)!=FewerTicks ||
		    editorAction(BUTTON_OCTAVE_PLUS)!=NextOctave || editorAction(BUTTON_OCTAVE_MINUS)!=PrevOctave ||
		    editorAction(BUTTON_ADD_PLUS)!=MoreStep || editorAction(BUTTON_ADD_MINUS)!=LessStep) return 1;
		if (editorAction(BUTTON_PATTERN_PLUS)!=NextBlock || editorAction(BUTTON_PATTERN_MINUS)!=PrevBlock ||
		    editorAction(BUTTON_PATTERN_SIZE_PLUS)!=MoreRows || editorAction(BUTTON_PATTERN_SIZE_MINUS)!=FewerRows ||
		    editorAction(BUTTON_PATTERN_CHORD)!=ToggleChord || editorAction(BUTTON_PATTERN_EXPAND)!=Expand ||
		    editorAction(BUTTON_PATTERN_SHRINK)!=Shrink || editorAction(MAINMENU_CONFIG)!=None) return 1;
	}
	if (trackerSectionFor(MAINMENU_CONFIG)!=TrackerSection::Configuration ||
	    trackerSectionFor(MAINMENU_HELP)!=TrackerSection::Help ||
	    trackerSectionFor(MAINMENU_INSEDIT)!=TrackerSection::Instrument ||
	    trackerSectionFor(MAINMENU_SMPEDIT)!=TrackerSection::Sample ||
	    trackerSectionFor(BUTTON_PATTERN_TOOLS)!=TrackerSection::Block ||
	    trackerSectionFor(BUTTON_PATTERN_SCORE)!=TrackerSection::Score ||
	    trackerSectionFor(BUTTON_SAMPLE_LIST)!=TrackerSection::Library ||
	    trackerSectionFor(MAINMENU_ADVEDIT)!=TrackerSection::Advanced ||
	    trackerSectionFor(MAINMENU_TRANSPOSE)!=TrackerSection::Transpose ||
	    trackerSectionFor(MAINMENU_OPTIMIZE)!=TrackerSection::Optimize ||
	    trackerSectionFor(BUTTON_SAMPLE_LOAD)!=TrackerSection::None) {
		std::fprintf(stderr,"Incorrect tracker section binding\n");
		return 1;
	}
	for (bool large:{false,true}) {
		TrackerPiano piano;
		piano.resize(large);
		if (piano.pitch(0)!=49 || piano.pitch(-1) || piano.pitch(12*piano.visible())) return 1;
		for (int width:{149,182,316}) {
			int height=large ? 75 : 25;
			for (int i=0;i<12*piano.visible();++i) {
				auto a=piano.keyBounds(i,width,height);
				if (a.width<=0 || a.height<=0 || a.x<0 || a.x+a.width>width || a.y<0 || a.y+a.height>height) return 1;
				for (int j=0;j<i;++j) {
					auto b=piano.keyBounds(j,width,height);
					if (a.y==b.y && a.x<b.x+b.width && b.x<a.x+a.width) return 1;
				}
			}
		}
		piano.scroll(-1);
		if (piano.pitch(0)!=1) return 1;
		for (int i=0;i<96;++i) {
			piano.scroll(i/12);
			if (piano.pitch(i-piano.first*12)!=i+1) return 1;
		}
		piano.scroll(8);
		piano.resize(false);
		if (piano.pitch(23)!=96) return 1;
	}
	{
		using namespace TrackerActions;
		int input=0;
		bool pitches[24]={};
		for (const auto &key:TrackerInputKeys::keys()) {
			int n=TrackerInputKeys::noteOffset(key.id);
			if (n<0) continue;
			if (n>=24 || pitches[n] ||
			    typingAction(key.id,false,false,false,1,input)!=PreviewNote || input!=13+n) return 1;
			pitches[n]=true;
		}
		for (bool found:pitches) if (!found) return 1;
		if (typingAction(INPUT_BUTTON_2,true,false,false,1,input)!=PreviewNote || input!=26 ||
		    typingAction(INPUT_BUTTON_2,true,true,false,1,input)!=WriteKey0+2 ||
		    typingAction(INPUT_BUTTON_2,true,false,true,1,input)!=WriteKey0+2 ||
		    typingAction(INPUT_BUTTON_ENTER,true,true,false,1,input)!=HoldChord ||
		    typingAction(INPUT_BUTTON_A,true,false,false,1,input)!=HoldNote ||
		    typingAction(INPUT_BUTTON_TAB,true,false,false,1,input)!=MarkRow ||
		    typingAction(INPUT_BUTTON_SPACE,false,false,false,1,input)!=ToggleEntry ||
		    typingAction(INPUT_BUTTON_SPACE,false,true,false,1,input)!=PlayRow ||
		    typingAction(INPUT_BUTTON_ENTER,false,false,false,1,input)!=Play ||
		    typingAction(INPUT_BUTTON_ENTER,false,true,false,1,input)!=ContinueSong ||
		    typingAction(INPUT_BUTTON_TAB,false,true,false,1,input)!=CursorLeft ||
		    typingAction(INPUT_BUTTON_1,false,false,false,1,input)!=EnterHex || input!=1) return 1;
		TrackerInputKeys keys;
		char text[5]="ab";
		int pos=1;
		if (!keys.toggle(INPUT_BUTTON_LSHIFT) || !keys.edit(text,4,pos,INPUT_BUTTON_2) ||
		    !keys.consumeShift() || keys.shifted() || std::strcmp(text,"a@b")) return 1;
		if (!keys.toggle(INPUT_BUTTON_CAPSLOCK) || !keys.edit(text,4,pos,INPUT_BUTTON_Z) ||
		    keys.edit(text,4,pos,INPUT_BUTTON_SPACE) || std::strcmp(text,"a@Zb") || pos!=3) return 1;
		if (!keys.edit(text,4,pos,INPUT_BUTTON_DEL) || !keys.edit(text,4,pos,INPUT_BUTTON_BACK) ||
		    !keys.shifted() || std::strcmp(text,"a@") || pos!=2) return 1;
		if (!keys.toggle(INPUT_BUTTON_CAPSLOCK) || !keys.edit(text,4,pos,INPUT_BUTTON_Q) ||
		    std::strcmp(text,"a@q")) return 1;
	}
	for (bool classic:{false,true}) {
		LayoutRecorder ui;
		buildTrackerLayout(ui,320,240,classic,64);
		if (!ui.checkSmall() || !ui.checkPanelReplay(320,classic)) {
			std::fprintf(stderr,"Invalid 320x240 layout\n");
			return 1;
		}
	}
	for (bool classic:{false,true}) for (int scopeHeight:{0,48}) {
		LayoutRecorder ui;
		buildTrackerLayout(ui,640,480,classic,scopeHeight);
		if (!ui.check(classic,scopeHeight) || !ui.checkPanelReplay(640,classic)) {
			std::fprintf(stderr,"Invalid editor layout (classic=%d, scope height=%d)\n",classic,scopeHeight);
			return 1;
		}
	}
	return 0;
}
