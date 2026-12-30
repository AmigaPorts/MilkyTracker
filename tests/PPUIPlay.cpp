// Exercise the shared PLAY page using the real PPUI controls and event loop.
#include "MEDPlayLayout.h"
#include "PPUIMEDPage.h"
#include "PPUIMEDBrowser.h"
#include "PPUIMEDKeys.h"
#include "PPUIMEDLibrary.h"
#include "PPUIMEDScore.h"
#include "PPUIMEDSynth.h"
#include "PPUIMEDSample.h"
#include "PPUIMEDGrid.h"
#include "PPUIMEDFooter.h"
#include "Graphics.h"
#include "Screen.h"
#include "EditModes.h"
#include "TrackerSettingsDatabase.h"
#include "XMFile.h"
#include "Button.h"
#include "Container.h"
#include "StaticText.h"
#include "Slider.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#test); std::abort(); } } while (0)

namespace {
using namespace TrackerActions;

class Display : public PPDisplayDeviceBase
{
	std::vector<pp_uint8> pixels;
	PPGraphics_BGR24 graphics;
public:
	Display():PPDisplayDeviceBase(640,256),pixels(640*256*3),graphics(640,256,640*3,pixels.data()) {}
	PPGraphicsAbstract *open() override { return &graphics; }
	void close() override {}
	void update() override {}
	void update(const PPRect &) override {}
	void shutDown() override {}
	PPColor pixel(int x,int y) const
	{
		const auto *p=&pixels[(y*640+x)*3];
		return PPColor(p[2],p[1],p[0]);
	}
};

struct Commands : EventListenerInterface {
	MEDStatusView view={};
	MEDPlayOptions options={};
	int base=0;
	Action action=None;
	int value=0,fileChanges=0,fileConfirms=0,selections=0;
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		auto *control=static_cast<PPControl *>(sender);
		if (event->getID()==eSelection) ++selections;
		if (control->getID()==base+AcceptFile) {
			if (event->getID()==eValueChanged) ++fileChanges;
			if (event->getID()==eConfirmed) ++fileConfirms;
			return 0;
		}
		if (event->getID()!=eCommand && event->getID()!=eValueChanged) return 0;
		if (event->getID()==eValueChanged) value=static_cast<PPSlider *>(control)->getCurrentValue();
		action=options.resolve(Action(control->getID()-base),value,view);
		return 0;
	}
};
}

int main()
{
	// Read back the committed settings in a fresh database before shutdown.
#if defined(__linux__) || defined(__APPLE__)
	const char* path="ppui-play-test.config";
	TrackerSettingsDatabase preferences;
	preferences.store("MEDLAYOUT",1);
	preferences.store("EDITMODE",EditModeOctaMED4);
	preferences.store("OTHER","retained");
	CHECK(preferences.save(path));
	TrackerSettingsDatabase limited(1);
	limited.store("MEDLAYOUT",0);
	limited.store("EDITMODE",0);
	CHECK(!limited.save(path));
	{
		XMFile source(path);
		TrackerSettingsDatabase restored;
		CHECK(source.isOpen() && restored.serialize(source));
		CHECK(restored.restore("MEDLAYOUT")->getBoolValue());
		CHECK(restored.restore("EDITMODE")->getIntValue()==EditModeOctaMED4);
		CHECK(!restored.restore("OTHER")->getStringValue().compareTo("retained"));
	}
	CHECK(!std::remove(path));
#endif
	Display display;
	Commands commands;
	PPScreen screen(&display,&commands);
	{
		// Right presses during capture go to the modal listener only.
		struct RightPress : EventListenerInterface {
			int count=0;
			pp_int32 handleEvent(PPObject *,PPEvent *e) override {
				if (e->getID()==eRMouseDown) ++count;
				return 0;
			}
		} root,modal;
		PPScreen local(&display,&root);
		PPContainer box(1,&local,&modal,PPPoint(0,0),PPSize(240,60));
		local.setModalControl(&box,false);
		PPPoint point(10,10);
		PPEvent right(eRMouseDown,&point,sizeof(point));
		local.raiseEvent(&right);
		CHECK(modal.count==1 && !root.count);
		CHECK(PPUIMEDSample::recorderAction(MEDRecorder::Armed,&right)==PCMCancel);
		CHECK(PPUIMEDSample::recorderAction(MEDRecorder::Recording,&right)==PCMFinish);
		PPEvent left(eLMouseDown,&point,sizeof(point));
		CHECK(PPUIMEDSample::recorderAction(MEDRecorder::Armed,&left)==PCMStartTake);
		CHECK(PPUIMEDSample::recorderAction(MEDRecorder::Monitor,&left)==PCMCancel);
		local.setModalControl(nullptr,false);
	}
	{
		// In the resize requester the second button clears the sample.
		PPContainer dialog(1,&screen,&commands,PPPoint(0,0),PPSize(240,60));
		auto add=[&](int id,int x) {
			auto *button=new PPButton(id,&screen,&commands,PPPoint(x,20),PPSize(60,11));
			dialog.addControl(button);
			return button;
		};
		auto *retain=add(PP_MESSAGEBOX_BUTTON_YES,10);
		auto *clear=add(PP_MESSAGEBOX_BUTTON_NO,80);
		CHECK(PPUIControlPanel::messageButton(dialog,VK_ESCAPE)==clear);
		auto *cancel=add(PP_MESSAGEBOX_BUTTON_CANCEL,150);
		CHECK(PPUIControlPanel::messageButton(dialog,VK_ESCAPE)==cancel);
		CHECK(PPUIControlPanel::messageButton(dialog,VK_RETURN)==retain);
		CHECK(!PPUIControlPanel::messageButton(dialog,VK_TAB));
	}
	PPUIControlPanel backend(&screen,&commands);
	const std::string systemFace=PPFont::getCurrentFontFace(PPFont::FONT_SYSTEM);
	buildMEDPlayLayout(backend);
	CHECK(systemFace==PPFont::getCurrentFontFace(PPFont::FONT_SYSTEM));
	auto &v=commands.view;
	v.orderCount=3;
	v.orders[1]=7;
	v.bpm=125;
	v.ticks=12;
	v.playing=true;
	v.soundMode=4;
	updateMEDPlayLayout(backend,commands.options,v,nullptr);
	screen.paint();
	auto label=[&](int id) { return static_cast<PPStaticText *>(screen.getControlByID(id)); };
	auto key=[&](int id) { return static_cast<PPButton *>(screen.getControlByID(id)); };
	auto click=[&](int x,int y) {
		PPPoint point(x,y);
		PPEvent down(eLMouseDown,&point,sizeof(point)), up(eLMouseUp,&point,sizeof(point));
		screen.raiseEvent(&down);
		screen.raiseEvent(&up);
	};
	CHECK(key(Play)->isPressed() && !key(PlayBlock)->isPressed());
	CHECK(!std::strcmp(label(TempoValue)->getText(),"125"));
	CHECK(!std::strcmp(key(OrderBelow)->getText(),"07"));
	CHECK(!std::strcmp(key(OrderAbove)->getText(),""));
	// The v4 sequence is a single list. Its five hit targets share a
	// background, except for the fixed selection bar at y=37..44.
	const auto &light=TrackerConfig::colorPatternEditorNote;
	const auto &shadow=TrackerConfig::colorPatternEditorCursorLine;
	const auto &face=TrackerConfig::colorThemeMain;
	for (int y=21;y<61;++y)
		for (int x=14;x<30;++x)
			CHECK(display.pixel(x,y)==(y>=37 && y<45 ? shadow : face));
	CHECK(display.pixel(8,17)==light && display.pixel(9,17)==shadow);
	CHECK(display.pixel(12,19)==shadow && display.pixel(13,19)==light);
	CHECK(display.pixel(12,61)==shadow && display.pixel(47,61)==light);
	CHECK(display.pixel(30,37)==shadow && display.pixel(32,37)==light);
	CHECK(display.pixel(45,40)==shadow && display.pixel(44,40)==light);
	const auto &arrowInk=*key(FirstOrder)->getTextColor();
	for (int x=52;x<64;++x) {
		CHECK(display.pixel(x,21)==arrowInk && display.pixel(x,58)==arrowInk);
		CHECK(display.pixel(x,32)==(x==57 || x==58 ? arrowInk : *key(PrevOrder)->getColor()));
		CHECK(display.pixel(x,48)==(x==57 || x==58 ? arrowInk : *key(NextOrder)->getColor()));
	}
	for (int x=48;x<68;++x) CHECK(display.pixel(x,40)==arrowInk);
	// Native upper controls have an uninterrupted 186/88 pixel track and
	// a separate pair of arrow buttons to the right of each one.
	auto *tempoSlider=static_cast<PPSlider *>(screen.getControlByID(SetBPM));
	auto *lengthSlider=static_cast<PPSlider *>(screen.getControlByID(SetTicks));
	CHECK(tempoSlider->getSize().width==190 && tempoSlider->getSize().height==15);
	CHECK(lengthSlider->getSize().width==92 && lengthSlider->getSize().height==15);
	const auto &black=TrackerConfig::colorPatternEditorBackground;
	for (int x=106;x<292;++x)
		CHECK(display.pixel(x,31)==((x&1) ? shadow : black));
	for (int x=332;x<420;++x)
		CHECK(display.pixel(x,31)==((x&1) ? shadow : black));
	CHECK(display.pixel(198,19)==light && display.pixel(205,19)==shadow);
	CHECK(display.pixel(200,20)==face && display.pixel(200,28)==shadow);
	CHECK(display.pixel(253,45)==black && display.pixel(253,54)==*key(PlayBlock)->getColor());
	auto drag=[&](int from,int y,int to) {
		PPPoint start(from,y),end(to,y);
		PPEvent down(eLMouseDown,&start,sizeof(start)),move(eLMouseDrag,&end,sizeof(end)),up(eLMouseUp,&end,sizeof(end));
		screen.raiseEvent(&down);
		screen.raiseEvent(&move);
		screen.raiseEvent(&up);
	};
	click(284,25);
	CHECK(commands.action==SetBPM && commands.value==126);
	click(111,25);
	CHECK(commands.action==SetBPM && commands.value==125);
	drag(202,25,300);
	CHECK(commands.action==SetBPM && commands.value==240);
	drag(288,25,100);
	CHECK(commands.action==SetBPM && commands.value==1);
	drag(364,25,421);
	CHECK(commands.action==SetTicks && commands.value==32);
	drag(416,25,331);
	CHECK(commands.action==SetTicks && commands.value==1);
	// Native 88-pixel track positions for each of the 32 beat lengths.
	const int offsets[]={1,3,6,8,11,13,16,18,21,24,26,29,31,34,36,39,
	                     41,44,46,49,51,54,56,59,62,64,67,69,72,74,77,79};
	for (int i=0;i<32;++i) {
		backend.setValue(SetTicks,i+1,32);
		screen.paintControl(lengthSlider);
		int x=332+offsets[i];
		CHECK(display.pixel(x-1,19)!=light && display.pixel(x,19)==light);
		CHECK(display.pixel(x+6,19)==light && display.pixel(x+7,19)==shadow);
		CHECK(display.pixel(x,28)==light && display.pixel(x+1,28)==shadow);
	}
	click(302,25); CHECK(commands.action==Slower);
	click(319,25); CHECK(commands.action==Faster);
	click(430,25); CHECK(commands.action==FewerTicks);
	click(448,25); CHECK(commands.action==MoreTicks);
	updateMEDPlayLayout(backend,commands.options,v,nullptr);
	const auto before=v;
	v.patternPlay=v.spd=true;
	v.bpm=260;
	updateMEDPlayLayout(backend,commands.options,v,&before);
	CHECK(!key(Play)->isPressed() && key(PlayBlock)->isPressed());
	CHECK(!std::strcmp(label(LengthValue)->getText(),"0C"));
	CHECK(static_cast<PPSlider *>(screen.getControlByID(SetBPM))->getCurrentValue()==260);
	click(198,56);
	CHECK(commands.action==Stop);
	click(26,48);
	CHECK(commands.action==SetOrder && commands.value==1);
	click(27,30);
	CHECK(commands.action==None);
	click(270,56);
	CHECK(commands.action==PlayBlock);
	click(334,56);
	CHECK(commands.action==None && commands.options.effects[FromRow-History]);
	click(270,56);
	CHECK(commands.action==ContinueBlock);
	click(284,25);
	CHECK(commands.action==SetBPM && commands.value==261);

	// Switch to the full toolbar on the same display. Its controls must
	// coexist with controls that use the same local IDs.
	screen.getControlByID(PlayPanel)->show(false);
	commands.base=0x10000;
	PPUIControlPanel full(&screen,&commands,commands.base);
	buildMEDEditorLayout(full,640,"MilkyTracker");
	updateMEDPlayLayout(full,commands.options,v,nullptr);
	v.ins=32;
	v.blockCount=4;
	v.songNumber=2;
	v.songCount=3;
	updateMEDStatusLayout(full,v,nullptr);
	CHECK(!std::strcmp(label(commands.base+OrderValue)->getText(),"0001"));
	CHECK(!std::strcmp(label(commands.base+OrderCountValue)->getText(),"0003"));
	CHECK(!std::strcmp(label(commands.base+BlockValue)->getText(),"000"));
	CHECK(!std::strcmp(label(commands.base+BlockCountValue)->getText(),"003"));
	CHECK(!std::strcmp(label(commands.base+InstrumentValue)->getText(),"10"));
	CHECK(!std::strcmp(label(commands.base+SongNumberValue)->getText(),"02/03"));
	const auto populated=v;
	v.order=v.orderCount;
	updateMEDPlayLayout(full,commands.options,v,&populated);
	updateMEDStatusLayout(full,v,&populated);
	CHECK(!std::strcmp(key(commands.base+OrderCenter)->getText(),""));
	CHECK(!std::strcmp(label(commands.base+OrderValue)->getText(),"0004"));
	v=populated;
	updateMEDPlayLayout(full,commands.options,v,nullptr);
	updateMEDStatusLayout(full,v,nullptr);
	screen.paint();
	CHECK(!key(Play)->isVisible() && key(commands.base+Play)->isVisible());
	click(548,39);
	CHECK(commands.action==MidiSettings);
	click(560,6);
	CHECK(commands.action==Settings);
	click(265,47);
	CHECK(commands.action==Play);
	for (int i=0;i<16;++i) {
		click(251+7*(i%8),67+6*(i/8));
		CHECK(commands.action==Mute0+i);
	}
	CHECK(screen.getControlByID(commands.base+EditorPanel)->getSize().height==77);
	CHECK(!full.find(EditorToolsPanel)->isVisible());
	click(490,6);
	CHECK(commands.action==EditorTools);
	// A conventional PPUI border paints outside its hit rectangle.
	// The first waveform scanline belongs entirely to the lower page.
	const PPColor marker(171,43,207);
	auto *surface=display.open();
	surface->setRect(0,77,640,78);
	surface->setColor(marker);
	surface->fill();
	display.close();
	showMEDEditorTools(full,true);
	screen.paintControl(full.find(EditorTools)->getOwnerControl());
	for (int x=0;x<640;++x) CHECK(display.pixel(x,77)==marker);
	CHECK(!full.find(ToolbarPanel)->isVisible() && full.find(EditorToolsPanel)->isVisible());
	CHECK(!std::strcmp(key(commands.base+EditorTools)->getText(),"back"));
	const struct { int x,y; Action action; } shortcuts[]={
		{30,25,Open},{90,25,Save},{160,25,Quick},{260,25,Advanced},{360,25,Optimize},
		{465,25,About},{585,25,Instruments},{433,46,PrevBlock},{504,46,NextBlock},{580,46,EditorHelp}
	};
	for (const auto &shortcut:shortcuts) {
		click(shortcut.x,shortcut.y);
		CHECK(commands.action==shortcut.action);
	}
	click(490,6);
	CHECK(commands.action==EditorTools);
	showMEDEditorTools(full,false);
	screen.paintControl(full.find(EditorTools)->getOwnerControl());
	for (int x=0;x<640;++x) CHECK(display.pixel(x,77)==marker);
	CHECK(full.find(ToolbarPanel)->isVisible() && !full.find(EditorToolsPanel)->isVisible());
	CHECK(!std::strcmp(key(commands.base+EditorTools)->getText(),"tools"));
	click(580,70);
	CHECK(commands.action==NextInstrument);

	// Use the same nested controls and page-local IDs as the tracker.
	const auto toolbar=commands.base;
	auto *host=static_cast<PPContainer *>(screen.getControlByID(toolbar+ToolbarPanel));
	screen.getControlByID(toolbar+PlayPanel)->show(false);
	struct Hit { Action page,command; int x,y; };
	const Hit hits[]={
		{FilePage,FormatXM,43,38},{FilePage,LoadSample,398,23},{FilePage,FileInfo,116,23},
		{MiscPage,PTKeys,199,23},{MiscPage,SaveClassicPrefs,211,55},
		{MiscPage,AddPaths,285,22},{MiscPage,RemovePaths,317,22},{MiscPage,NoteB,208,33},
		{MiscPage,Color0,18,56},{MiscPage,Color7,159,56},{MiscPage,UndoColors,182,52},
		{MiscPage,ArmAll,390,22},{MiscPage,ArmSong,382,34},{MiscPage,ArmQuit,379,45},
		{MiscPage,ConfirmMisc,380,56},
		{EditPage,AuditionRow,54,58},{EditPage,AdvanceUp,78,57},{EditPage,AdvanceDown,101,57},
		{EditPage,AdvanceTrackRight,122,57},{EditPage,AdvanceTrackLeft,146,57},
		{EditPage,AdvanceFieldRight,173,57},{EditPage,AdvanceFieldLeft,197,57},
		{BlockPage,FewerLines,387,34},{BlockPage,MoreLines,407,34},
		{BlockPage,TenFewerLines,427,34},{BlockPage,TenMoreLines,447,34},
		{BlockPage,Width4,342,23},{BlockPage,Width16,441,23},
		{BlockPage,SplitBlock,390,56},{BlockPage,JoinBlock,431,56},{EditPage,PickNote,264,57},
		{InstrumentPage,InstrumentMidi,330,23},{InstrumentPage,FineUp,301,41},
		{InstrumentPage,PitchDown,209,41},{InstrumentPage,PitchUp,225,41},
		{InstrumentPage,FineDown,285,41},{InstrumentPage,LevelDown,431,56},
		{InstrumentPage,LevelUp,449,56},{InstrumentPage,LastUsedInstrument,148,34},
		{MiscPage,ResetColors,180,28},{VolumePage,TrackDown1,107,56},
		{TransposePage,AffectTracks,248,22},{TransposePage,AffectCurrent,440,22},
		{TransposePage,SourceNote,187,34},{TransposePage,TargetNote,256,34},
		{TransposePage,ReplaceNote,216,34},{TransposePage,SwapNotes,235,34},
		{TransposePage,TransposeUp,295,34},{TransposePage,TransposeDown,339,34},
		{TransposePage,OctaveUp,380,34},{TransposePage,OctaveDown,432,34},
		{TransposePage,SourceInstrument,54,45},{TransposePage,TargetInstrument,114,45},
		{TransposePage,ReplaceInstrument,74,45},{TransposePage,SwapInstruments,96,45},
		{TransposePage,DeleteInstrumentNotes,28,45},{TransposePage,PlayTransposeDown,394,45},
		{TransposePage,PlayTransposeUp,418,45},{RangePage,RangeCancel,201,45},
		{RangePage,ChordMode,370,34},{RangePage,ChordMode,430,34},
		{RangePage,ChordReset,431,34},{RangePage,ChordReset,455,34},
		{RangePage,RangeTrack0,67,23},{RangePage,RangeTrack15,397,23}
	};
	for (int i=FilePage;i<=RangePage;++i) {
		commands.base=0x20000+(i-PlayPage)*0x1000;
		PPUIMEDPage page(&screen,host,&commands,Action(i),commands.base);
		screen.paint();
		if (i==FilePage) {
			MEDFileView files;
			files.update(page);
			CHECK(key(commands.base+Open)->isPressed() && !files.saving());
			CHECK(!files.choose(FileInfo));
			CHECK(files.choose(Save) && files.saving());
			const char *const extensions[]={".med",".xm",".tmm",".mod"};
			for (int k=0;k<4;++k) {
				CHECK(files.choose(Action(FormatMED+k)));
				CHECK(!std::strcmp(files.extension(),extensions[k]));
				files.update(page);
				for (int j=0;j<4;++j)
					CHECK(key(commands.base+FormatMED+j)->isPressed()==(j==k));
			}
			CHECK(files.choose(SaveInstrument) && !std::strcmp(files.extension(),".xi"));
			CHECK(files.choose(SaveSample) && !std::strcmp(files.extension(),".wav"));
			CHECK(files.choose(SampleIFF) && !std::strcmp(files.extension(),".iff"));
			files.update(page);
			CHECK(key(commands.base+SaveSample)->isPressed() && !key(commands.base+Save)->isPressed());
			CHECK(key(commands.base+SampleIFF)->isPressed() && !key(commands.base+SampleWAV)->isPressed());
			auto *field=static_cast<PPListBox *>(page.find(AcceptFile));
			click(150,56);
			CHECK(field->isEditing());
			pp_uint16 code='A';
			PPEvent typed(eKeyChar,&code,sizeof(code));
			field->dispatchEvent(&typed);
			field->commitChanges();
			CHECK(commands.fileChanges==1 && commands.fileConfirms==0);
			// Return on an unchanged filename still runs the chosen command once.
			field->placeCursorAtStart();
			code=VK_RETURN;
			PPEvent enter(eKeyDown,&code,sizeof(code));
			field->dispatchEvent(&enter);
			CHECK(!field->isEditing() && commands.fileChanges==1 && commands.fileConfirms==1);
		}
		if (i==BlockPage) {
			// v4 hunk 9+$71c and +$748. Both fields have a recessed frame.
			CHECK(display.pixel(334,29)==light && display.pixel(335,29)==shadow);
			CHECK(display.pixel(88,41)==light && display.pixel(89,41)==shadow);
			for (int k=0;k<4;++k) {
				const auto &background=*key(commands.base+FewerLines+k)->getColor();
				for (int y=0;y<7;++y) for (int x=0;x<8;++x) {
					const int dx=(k&1) ? 7-x : x;
					const int inset=std::abs(y-3);
					const bool ink=k<2 ? dx>=2*inset : dx%4>=inset;
					CHECK(display.pixel(384+20*k+x,31+y)==(ink ? arrowInk : background));
				}
			}
			page.number(SetBlockRows,256);
			auto *field=static_cast<PPListBox *>(page.find(SetBlockRows));
			click(354,33);
			CHECK(field->isEditing());
			auto send=[&](pp_uint16 code,EEventDescriptor id=eKeyDown) {
				PPEvent event(id,&code,sizeof(code));
				field->dispatchEvent(&event);
			};
			send(VK_END);
			send(VK_BACK);
			send('X',eKeyChar);
			CHECK(!std::strcmp(field->getItem(0),"25"));
			send(VK_HOME);
			send('1',eKeyChar);
			CHECK(!std::strcmp(field->getItem(0),"125"));
			send(VK_ESCAPE);
			CHECK(!field->isEditing() && !std::strcmp(field->getItem(0),"256"));
		}
		if (i==MiscPage) {
			MEDMiscView misc;
			misc.begin(MEDPalette::defaults,false);
			CHECK(!misc.change(Color1,0) && !misc.embedded);
			CHECK(misc.change(RedLevel,11) && misc.colors[1]==0xbcc);
			misc.updateColors(page);
			screen.paint();
			CHECK(display.pixel(38,56)==PPColor(187,204,204));
			CHECK(!std::strcmp(label(commands.base+Component0)->getText(),"B"));
			CHECK(static_cast<PPSlider *>(page.find(GreenLevel))->getCurrentValue()==12);
			CHECK(misc.change(UndoColors,0) && misc.colors[1]==0xccc);
			misc.change(BlueLevel,1);
			misc.begin(misc.colors,true);
			CHECK(misc.change(ResetColors,0) && misc.colors[1]==0xccc);
			CHECK(misc.change(UndoColors,0) && misc.colors[1]==0xcc1 && misc.embedded);
			ClassicOptions options;
			options.removePaths=true;
			MEDMiscView::updateOptions(page,options);
			CHECK(key(commands.base+RemovePaths)->isPressed() && !key(commands.base+AddPaths)->isPressed());
			miscCommand(misc.armed,ArmSong);
			misc.updateChoices(page);
			CHECK(*misc.warning() && key(commands.base+ArmSong)->isPressed());
			misc.begin(misc.colors,true);
			misc.updateChoices(page);
			CHECK(!*misc.warning() && !key(commands.base+ArmSong)->isPressed());
		}
		if (i==InstrumentPage) {
			MEDInstrumentView ins={32,"sample one",{}};
			ins.details.level=42;
			ins.details.length=6200;
			ins.details.pitch=-7;
			ins.details.fine=-3;
			ins.details.hold=5;
			ins.details.decay=7;
			ins.update(page);
			screen.paint();
			CHECK(display.pixel(13,18)==shadow && display.pixel(14,18)==light);
			CHECK(!std::strcmp(label(commands.base+InstrumentNumber)->getText(),"10"));
			CHECK(!std::strcmp(label(commands.base+InstrumentLength)->getText(),"  6200"));
			CHECK(!std::strcmp(label(commands.base+LevelValue)->getText(),"42/2A"));
			CHECK(static_cast<PPSlider *>(page.find(SampleLevel))->getCurrentValue()==42);
			auto field=[&](int id) { return static_cast<PPListBox *>(page.find(id))->getItem(0); };
			CHECK(!std::strcmp(field(InstrumentName),"sample one"));
			CHECK(!std::strcmp(field(SamplePitch),"-7") && !std::strcmp(field(SampleFine),"-3"));
			CHECK(!std::strcmp(field(SampleHold),"5") && !std::strcmp(field(SampleDecay),"7"));
			CHECK(key(commands.base+Samples)->isPressed());
			auto next=ins;
			next.details.kind=InstrumentView::Hybrid;
			next.details.length=1048576;
			next.update(page,&ins);
			CHECK(!std::strcmp(label(commands.base+InstrumentLength)->getText()," 1024K"));
			CHECK(!key(commands.base+Samples)->isPressed());
#ifdef SYNTH
			CHECK(key(commands.base+MEDHybrid)->isPressed());
#endif
			CHECK(MEDInstrumentView::pitchStep(false)==1 && MEDInstrumentView::pitchStep(true)==12);
			CHECK(MEDInstrumentView::repeats(PitchDown) && MEDInstrumentView::repeats(LevelUp));
			CHECK(!MEDInstrumentView::repeats(ClearInstrument));
			TrackerUIEntries &entries=page;
			entries.focusEntry(InstrumentName);
			CHECK(page.editing() && screen.getFocusedControl()==page.find(InstrumentName));
			next.update(page);
			CHECK(page.editing() && !std::strcmp(field(InstrumentName),"sample one"));
			entries.focusEntry(LoopStart);
			CHECK(page.editing() && screen.getFocusedControl()==page.find(LoopStart));
			screen.setFocus(nullptr);
			CHECK(!page.editing());
		}
		if (i==VolumePage) {
			MEDVolumeView volume={0,15,42,{}};
			for (int k=0;k<16;++k) volume.levels[k]=k+1;
			volume.update(page);
			screen.paint();
			auto field=[&](int id) { return static_cast<PPListBox *>(page.find(id))->getItem(0); };
			CHECK(!std::strcmp(label(commands.base+TrackBank)->getText(),"0 - 15:"));
			CHECK(!std::strcmp(label(commands.base+SelectedTrack)->getText(),"15"));
			CHECK(!std::strcmp(field(SetTrackVolume),"16") && !std::strcmp(field(SetMasterVolume),"42"));
			for (int k=0;k<16;++k) {
				const int x=20+(k%8)*20,y=28+(k/8)*11;
				CHECK(display.pixel(x,y)==light && display.pixel(x+1,y)==shadow);
				CHECK(key(commands.base+VolumeTrack0+k)->isPressed()==(k==15));
				click(x+10,y+5);
				CHECK(commands.action==VolumeTrack0+k);
			}
			// Hunk 9+$a74 has eight independent arrow commands. The
			// double glyphs repeat a six-pixel triangle at both ends.
			const int steps[]={-10,-1,1,10};
			const int actions[]={TrackDown10,TrackDown1,TrackUp1,TrackUp10,
			                    MasterDown10,MasterDown1,MasterUp1,MasterUp10};
			for (int k=0;k<8;++k) {
				const int left=(k<4 ? 80 : 197)+20*(k%4);
				const auto &background=*key(commands.base+actions[k])->getColor();
				for (int y=52;y<61;++y) for (int x=2;x<18;++x) {
					const int width=6-2*std::abs(56-y);
					const bool two=std::abs(steps[k%4])==10;
					const int dx=x-(two ? (x<10 ? 4 : 10) : 7);
					const bool ink=dx>=0 && dx<6 && (k%4<2 ? 5-dx : dx)<width;
					CHECK(display.pixel(left+x,y)==(ink ? arrowInk : background));
				}
				click(left+10,56);
				CHECK(commands.action==actions[k] && MEDVolumeView::step(commands.action)==steps[k%4]);
			}
			CHECK(!MEDVolumeView::step(SetTrackVolume) && !MEDVolumeView::step(SetMasterVolume));
			CHECK(MEDVolumeView::clamp(0)==1 && MEDVolumeView::clamp(99)==64);
			MEDVolumeView next=volume;
			next.bank=16;
			next.levels[15]=53;
			next.update(page,&volume);
			CHECK(!std::strcmp(label(commands.base+SelectedTrack)->getText(),"31"));
			CHECK(!std::strcmp(label(commands.base+TrackBank)->getText(),"16-31:"));
			CHECK(!std::strcmp(field(SetTrackVolume),"53"));
			MEDVolumeView unavailable=next;
			unavailable.bank=64;
			unavailable.update(page,&next);
			CHECK(!key(commands.base+VolumeTrack0)->isEnabled() && !page.find(SetTrackVolume)->isEnabled());
			CHECK(!key(commands.base+TrackDown10)->isEnabled() && key(commands.base+MasterDown10)->isEnabled());
			volume.update(page,&unavailable);
			CHECK(key(commands.base+TrackDown10)->isEnabled() && page.find(SetTrackVolume)->isEnabled());
		}
		if (i==TransposePage) {
			MEDTransposeView trans={};
			trans.scope=AffectTracks-AffectSong;
			trans.current=true;
			trans.picking=2;
			trans.instrument[0]=1;
			trans.instrument[1]=12;
			std::strcpy(trans.notes[0],"C-1");
			std::strcpy(trans.notes[1],"D-1");
			std::strcpy(trans.annotation,"demo");
			trans.update(page);
			CHECK(key(commands.base+AffectTracks)->isPressed() && key(commands.base+AffectCurrent)->isPressed());
			CHECK(key(commands.base+TargetNote)->isPressed() && !key(commands.base+SourceNote)->isPressed());
			for (auto selected:{AffectTracks,AffectCurrent}) {
				key(commands.base+selected)->setPressed(false);
				trans.update(page,&trans,selected);
				CHECK(key(commands.base+selected)->isPressed());
			}
			CHECK(!std::strcmp(key(commands.base+SourceNote)->getText(),"c-1"));
			CHECK(!std::strcmp(key(commands.base+TargetInstrument)->getText(),"12"));
			auto *field=static_cast<PPListBox *>(page.find(SetAnnotation));
			CHECK(!std::strcmp(field->getItem(0),"demo"));
			field->updateItem(0,"pending");
			trans.update(page,&trans,PlayTransposeUp);
			CHECK(!std::strcmp(field->getItem(0),"pending"));
			trans.update(page,&trans,SetAnnotation);
			CHECK(!std::strcmp(field->getItem(0),"demo"));
			auto *slider=static_cast<PPSlider *>(page.find(SetPlayTranspose));
			for (int step=-12;step<=12;++step) {
				auto next=trans;
				next.amount=step;
				next.update(page,&trans);
				trans=next;
				char text[5];
				std::snprintf(text,sizeof(text),"%c%02d",step<0 ? '-' : ' ',std::abs(step));
				CHECK(!std::strcmp(label(commands.base+TransposeValue)->getText(),text));
				CHECK(slider->getCurrentValue()==step);
			}
			// The TRANSPOSE caption ends immediately before the left rail.
			click(254,45);
			CHECK(commands.action==SetPlayTranspose && commands.value==11);
			click(378,45);
			CHECK(commands.action==SetPlayTranspose && commands.value==12);
			click(60,55);
			CHECK(field->isEditing());
			field->placeCursorAtEnd();
			pp_uint16 code='s';
			PPEvent type(eKeyChar,&code,sizeof(code));
			for (int j=0;j<71;++j) field->dispatchEvent(&type);
			CHECK(field->getItem(0).length()==70 && field->getEditColumn()==70);
			screen.paint();
			int x=52+(field->getEditColumn()-field->getFirstVisibleColumn())*8;
			CHECK(x>=52 && x+8<=456 && display.pixel(x,53)==TrackerConfig::colorPatternEditorCursor);
			code=VK_ESCAPE;
			PPEvent cancel(eKeyDown,&code,sizeof(code));
			field->dispatchEvent(&cancel);
			CHECK(!field->isEditing() && !std::strcmp(field->getItem(0),"demo"));
		}
		if (i==RangePage) {
			MEDRangeView range={0,-1,-1,-1,-1,0xffff,false,true,4,1};
			range.update(page);
			screen.paint();
			CHECK(display.pixel(368,29)==shadow && display.pixel(369,29)==light);
			CHECK(display.pixel(431,30)==shadow && display.pixel(432,30)==light);
			CHECK(display.pixel(117,52)==light && display.pixel(118,52)==shadow);
			CHECK(!key(commands.base+ChordMode)->isPressed() && key(commands.base+ChordReset)->isPressed());
			CHECK(!std::strcmp(label(commands.base+RangeEndpoint2)->getText(),"---"));
			MEDRangeView next={16,18,26,4,123,1,true,false,999,64};
			next.update(page,&range);
			CHECK(key(commands.base+ChordMode)->isPressed() && !key(commands.base+ChordReset)->isPressed());
			CHECK(key(commands.base+RangeTrack0)->isPressed() && !key(commands.base+RangeTrack15)->isPressed());
			CHECK(!std::strcmp(key(commands.base+RangeTrack0)->getText(),"10"));
			CHECK(!std::strcmp(label(commands.base+RangeEndpoint0)->getText(),"2"));
			CHECK(!std::strcmp(label(commands.base+RangeEndpoint1)->getText(),"A"));
			CHECK(!std::strcmp(label(commands.base+RangeEndpoint2)->getText(),"004"));
			CHECK(!std::strcmp(label(commands.base+RangeEndpoint3)->getText(),"123"));
			CHECK(!std::strcmp(static_cast<PPListBox *>(page.find(EchoDistance))->getItem(0),"999"));
			CHECK(!std::strcmp(static_cast<PPListBox *>(page.find(EchoMinimum))->getItem(0),"64"));
			CHECK(MEDRangeView::echoValue(EchoDistance,0)==1 && MEDRangeView::echoValue(EchoMinimum,999)==64);
		}
		if (i==EditPage) {
			// The nine touching octave buttons each own a 17 x 12 bevel.
			for (int k=0;k<9;++k) {
				const int x=68+17*k;
				CHECK(display.pixel(x,40)==shadow && display.pixel(x+1,40)==light);
				CHECK(display.pixel(x+15,51)==shadow && display.pixel(x+16,51)==light);
				click(x+8,46);
				CHECK(commands.action==EditOctave1+k);
			}
			CHECK(display.pixel(276,29)==light && display.pixel(277,29)==shadow);
			CHECK(display.pixel(378,39)==TrackerConfig::colorPatternEditorBackground);
			CHECK(display.pixel(380,40)==shadow && display.pixel(381,40)==light);
			CHECK(display.pixel(422,51)==shadow && display.pixel(423,51)==light);
			// The up and down arrows share the same 14-pixel base.
			for (int x=73;x<87;++x) {
				CHECK(display.pixel(x,59)==arrowInk);
				CHECK(display.pixel(x+23,56)==arrowInk);
			}
		}
		for (const auto &hit:hits) if (hit.page==i) {
			commands.action=None;
			click(hit.x,hit.y);
			CHECK(commands.action==hit.command);
		}
		page.container->show(false);
	}
	// v4 FILES commands 13..16 occupy alternating columns. During a
	// transfer, neither the opposite action nor a song save is allowed.
	for (auto tools:{MessageTools,MapTools}) {
		commands.base=tools==MessageTools ? 0x71000 : 0x72000;
		PPUIMEDPage page(&screen,host,&commands,FilePage,commands.base,nullptr,tools);
		MEDFileView files;
		for (auto action:{LoadMessage,SaveMessage}) {
			files.command=action;
			files.update(page);
			CHECK(!page.find(Open)->isEnabled() && !page.find(Save)->isEnabled());
			CHECK(!page.find(FormatMED)->isEnabled() && !page.find(FileInfo)->isEnabled());
			CHECK(page.find(LoadMessage)->isEnabled()==(action==LoadMessage));
			CHECK(page.find(SaveMessage)->isEnabled()==(action==SaveMessage));
			click(tools==MessageTools ? 406 : 437,action==LoadMessage ? 24 : 34);
			CHECK(commands.action==action);
			click(tools==MessageTools ? 437 : 406,26);
			CHECK(commands.action==CancelMessage);
		}
		page.container->show(false);
	}
	{
		PPContainer grid(1,&screen,&commands,PPPoint(0,77),PPSize(640,120),false);
		PPUIMEDBrowser files(&screen,&commands,0x73000,&TrackerConfig::colorThemeMain);
		files.layout(&grid);
		auto *roots=static_cast<PPListBox *>(files.find(SelectVolume));
		CHECK(files.list->getLocation().x==6 && files.list->getLocation().y==88);
		CHECK(files.list->getSize()==PPSize(448,106));
		CHECK(roots->getLocation().x==454 && roots->getSize()==PPSize(184,106));
		grid.setLocation(PPPoint(0,120));
		grid.setSize(PPSize(800,200));
		files.layout(&grid);
		CHECK(files.list->getLocation().y==131 && files.list->getSize()==PPSize(608,186));
		CHECK(roots->getLocation().x==614 && roots->getSize()==PPSize(184,186));
		char row[100];
		MEDFileView::describeDisk(row,100,24,77824);
		CHECK(!std::strcmp(row,"Disk  24 % full (77824 bytes free)"));
		MEDFileView::describeEntry(row,"Modules",0,true);
		CHECK(!std::strcmp(row,"(dir) Modules"));
		MEDFileView::describeEntry(row,"module.med",1234,false);
		CHECK(!std::strncmp(row,"module.med",10) && !std::strcmp(row+49,"1234"));
		files.show(&grid,false);
	}
	{
		PPContainer grid(1,&screen,&commands,PPPoint(0,77),PPSize(640,120),false);
		MEDLibrary model;
		PPUIMEDLibrary library(&screen,&commands,0x40000,&grid,&TrackerConfig::colorThemeMain,model);
		auto *names=static_cast<PPListBox *>(library.find(SelectName));
		auto *dirs=static_cast<PPListBox *>(library.find(SelectDir));
		auto key=[&](unsigned digit) { return library.shortcut(medRawKey(VK_NUMPAD0+digit,0)); };
		library.refresh(true);
		CHECK(key(1) && names->getStartIndex()==0 && !key(5));
		auto *dir=model.addDirectory("Work:Samples");
		for (int i=0;i<42;++i) {
			char name[16];
			std::snprintf(name,sizeof(name),"Sample%02d",i);
			CHECK(dir->add(name));
		}
		CHECK(model.addDirectory("RAM:")->add("Lead.xi"));
		model.addDirectory("Work:Samples");
		library.refresh(true);
		CHECK(names->getNumItems()==42 && names->getNumVisibleItems()==13);
		names->setSelectedIndex(2,false,false);
		CHECK(library.handle(SelectName)==LoadSample);
		// A confirmation can take over the modal window as soon as the
		// listener sees a selection. The list must release the mouse first.
		auto point=names->getLocation();
		point.x+=8;
		point.y+=5;
		PPEvent down(eLMouseDown,&point,sizeof(point)),up(eLMouseUp,&point,sizeof(point));
		const int before=commands.selections;
		names->dispatchEvent(&down);
		CHECK(commands.selections==before);
		names->dispatchEvent(&up);
		CHECK(commands.selections==before+1 && names->getSelectedIndex()==0);
		names->setSelectedIndex(2,false,false);
		CHECK(key(3) && names->getStartIndex()==5);
		CHECK(key(2) && names->getStartIndex()==6);
		CHECK(key(9) && names->getStartIndex()==1);
		CHECK(key(8) && names->getStartIndex()==0);
		CHECK(key(9) && names->getStartIndex()==0);
		CHECK(key(1) && names->getStartIndex()==29);
		CHECK(key(3) && names->getStartIndex()==29);
		CHECK(names->getSelectedIndex()==2 && !std::strcmp(model.entry(),"Sample02"));
		CHECK(library.handle(ForgetName)==None && key(8));
		names->setSelectedIndex(30,false,false);
		CHECK(library.handle(SelectName)==None);
		CHECK(names->getStartIndex()==28 && names->getNumItems()==41);
		CHECK(model.current()->names[30]=="Sample31");
		CHECK(library.handle(ForgetName)==None);
		names->setSelectedIndex(28,false,false);
		CHECK(library.handle(SelectName)==None && names->getStartIndex()==27);
		CHECK(key(7) && names->getStartIndex()==0);
		CHECK(key(3) && dirs->getSelectedIndex()==0);
		dirs->setSelectedIndex(1,false,false);
		CHECK(library.handle(SelectDir)==None && names->getStartIndex()==0);
		CHECK(names->getNumItems()==1 && key(1) && names->getStartIndex()==0);
		library.show(&grid,false);
	}
	// The staff is independent of the upper toolbar and uses absolute
	// score coordinates even when the editor starts below the tabs.
	commands.base=0x30000;
	PPContainer grid(1,&screen,&commands,PPPoint(0,120),PPSize(640,136),false);
	const PPColor paper(230,230,230),ink(0,0,0),theme(128,128,128);
	PPUIMEDScore score(&screen,&commands,commands.base,&grid,{theme,paper,ink,theme});
	MEDScore::Settings settings={};
	settings.notation.reset();
	settings.print={true,true,false,true,true,true,0,0};
	settings.duration=2;
	TXMPattern pattern={};
	mp_ubyte data[16*4]={37,1};
	pattern.patternData=data;
	pattern.channum=pattern.effnum=1;
	pattern.rows=16;
	XModule scoreModule;
	score.update(settings,pattern,1,scoreModule,1,0,true);
	screen.paint();
	CHECK(score.bar().notes[0][0].note==1);
	// The native track bank starts at y=153. Its bevel must not
	// overwrite the bottom of the staff, even when a track is selected.
	for (int x=376;x<632;++x) CHECK(display.pixel(x,43+152)==paper);
	CHECK(display.pixel(376,43+153)==shadow && display.pixel(377,43+153)==light);
	CHECK(display.pixel(115,43+154)==ink && display.pixel(190,43+171)==ink);
	CHECK(display.pixel(192,43+186)==light && display.pixel(193,43+186)==shadow);
	CHECK(key(commands.base+ScoreShow)->isPressed());
	CHECK(key(commands.base+FourFour)->isPressed());
	CHECK(key(commands.base+ScoreValue+3)->isPressed());
	for (int i=0;i<6;++i) {
		CHECK(key(commands.base+ScorePrint+i)->isPressed()==(i!=0 && i!=3));
		click(35+50*(i%2),43+158+11*(i/2));
		CHECK(commands.action==ScorePrint+i);
	}
	click(93,43+191);
	CHECK(commands.action==ScoreAll);
	CHECK(score.find(ScoreFirst) && score.find(ScoreEnd));
	settings.print.last=255;
	score.update(settings,pattern,1,scoreModule,1,0,true);
	screen.paint();
	const auto digitColor=PPUIConfig::getInstance()->getColor(PPUIConfig::ColorStaticText);
	for (int i=0;i<3;++i)
		for (int y=0;y<7;++y)
			for (int x=0;x<3;++x) {
				const unsigned mask=ClassicGrid::thin("255"[i],y);
				CHECK((display.pixel(65+4*i+x,43+188+y)==digitColor)==bool(mask&(4>>x)));
			}
	for (int i=0;i<48;++i) {
		click(384+16*(i%16),43+158+11*(i/16));
		CHECK(commands.action==ScoreShow+i);
	}
	for (int i=0;i<10;++i) {
		auto *button=key(commands.base+ScoreValue+i);
		click(button->getLocation().x+2,43+162);
		CHECK(commands.action==ScoreValue+i);
	}
	click(184,43+115);
	CHECK(commands.action==StaffClick);
	click(590,43+191);
	CHECK(commands.action==ThreeFour);
	// A downward sixteenth on row 7 must stay inside its ten columns.
	// A ghost over a unison must leave the solid head underneath intact.
	mp_ubyte parts[16][2][4]={};
	pattern.patternData=parts[0][0];
	pattern.channum=2;
	for (int ch=0;ch<2;++ch) {
		parts[7][ch][0]=MEDScore::base(scoreModule.header)+18;
		parts[8][ch][0]=XModule::NOTE_CUT;
	}
	settings.notation.setVisibility(0,0,MEDNotation::Ghost);
	settings.notation.setVisibility(0,1,MEDNotation::Hidden);
	score.update(settings,pattern,2,scoreModule,1,0,true);
	screen.paint();
	for (int x=354;x<360;++x) CHECK(display.pixel(x,43+121)==(x%2?paper:ink));
	settings.notation.setVisibility(0,1,MEDNotation::Shown);
	score.update(settings,pattern,2,scoreModule,1,0,true);
	screen.paint();
	for (int x=354;x<360;++x) CHECK(display.pixel(x,43+121)==ink);
	for (int x=362;x<367;++x) CHECK(display.pixel(x,43+121)==paper);
	score.show(&grid,false);
	CHECK(!key(commands.base+FourFour)->isVisible());

	// Page 13 replaces only the grid. Test the conversion actions first,
	// then the two signal areas, table columns and bank controls.
	commands.base=0x50000;
	const PPColor frameColor(255,17,101);
	PPUIMEDSynth synth(&screen,&commands,commands.base,&grid,{theme,paper,ink,theme,frameColor});
	{
		// The standard keypad and classic keyboard feed the same table cursor.
		SynthView state={};
		state.tables[0]={4,1,{0x40,0x10,0x20,0xff}};
		state.tables[1]={3,15,{0,4,0xff}};
		state.selectField();
		const char *notice=nullptr;
		auto edit=[&](Action a) { return state.editTable(a,0,true,notice); };
		CHECK(state.field==SynthHigh && state.shortcut(2,false,false)==None);
		CHECK(!state.editTable(SynthInsert,0,false,notice) && notice);
		CHECK(!edit(SynthSlower) && !edit(SynthWaveSpeed) && !edit(SynthFaster));
		CHECK(!edit(SynthLeft) && state.field==SynthCommand && !state.column);
		CHECK(!edit(SynthLeft) && state.field==SynthLow && state.column==1);
		CHECK(!edit(SynthRight) && state.field==SynthCommand && !state.column);
		CHECK(state.shortcut(0x21,true,true)==SynthOpcode+6);
		CHECK(edit(state.shortcut(0x21,false,true)) && state.tables[0].bytes[0]==0xf0);
		CHECK(state.row==1 && state.field==SynthHigh);
		CHECK(!edit(Action(SynthDigit+8)) && state.field==SynthHigh);
		CHECK(edit(Action(SynthDigit+7)) && state.field==SynthLow);
		CHECK(edit(Action(SynthDigit+15)) && state.tables[0].bytes[1]==127 && state.row==2);
		CHECK(!edit(SynthDown) && state.row==3 && state.field==SynthCommand);
		CHECK(!edit(SynthNumeric) && notice && state.tables[0].bytes[3]==0xff);
		CHECK(edit(state.shortcut(0x44,false,true)) && state.tables[0].bytes[4]==0xff);
		CHECK(edit(state.shortcut(0x46,false,true)) && state.tables[0].length==4);
		CHECK(!state.editTable(SynthColumn,6,true,notice) && state.column==1 && state.row==1);
		CHECK(edit(SynthTransition) && state.tables[1].length==6 && state.tables[1].bytes[2]==2);
		CHECK(!edit(SynthUp) && !edit(SynthUp) && state.row==5);
		CHECK(state.shortcut(0x34,true,true)==SynthOpcode+5);
		CHECK(state.shortcut(0x26,true,true)==SynthOpcode+10);
		CHECK(state.shortcut(0x20,false,true)==SynthOpcode+12);
	}
	SynthView live={};
	synth.update(live);
	CHECK(synth.find(SynthEditor)->isVisible() && !synth.find(WaveNext)->isEnabled());
	click(50,43+123);
	CHECK(commands.action==MEDSynth);
	click(180,43+123);
	CHECK(commands.action==MEDHybrid);
	live.count=3;
	live.waves[0].size=live.waves[1].size=128;
	live.end=127;
	live.tables[0]={2,2,{0x2a,0xff}};
	live.tables[1]={2,5,{0xf5,0xff}};
	// Relocated v4 hunk 31 gives the six cursor origins. Check the
	// entire band, including the pixels left behind when moving.
	const int origins[]={449,457,465,486,494,502};
	for (int i=0;i<6;++i) {
		live.column=i/3;
		live.field=Action(SynthCommand+i%3);
		synth.update(live);
		screen.paint();
		for (int y=161;y<173;++y) for (int x=446;x<515;++x) {
			int dx=x-origins[i];
			bool edge=dx>=0 && dx<10 && y>=162 && y<=171 &&
			          (dx==0 || dx==9 || y==162 || y==171);
			CHECK((display.pixel(x,43+y)==frameColor)==edge);
		}
	}
	CHECK(!synth.find(SynthEditor)->isVisible() && synth.find(WaveNext)->isEnabled());
	CHECK(key(commands.base+WavePixel)->isPressed());
	for (int c=0;c<4;++c) {
		const auto *cell=key(commands.base+SynthCell+2+6*c);
		CHECK(cell->getFont()->getCharWidth()==8);
		CHECK(!cell->isPressed());
	}
	CHECK(key(commands.base+SynthVolSpeed)->isPressed());
	const struct { int x,y; Action action; } synthHits[]={
		{14,79,WaveDraw},{627,142,WaveDrawRight},{273,80,WaveCopyLeft},{361,81,WaveCopyRight},
		{281,120,WaveEditLeft},{348,118,WaveEditRight},{108,148,WaveNext},{50,158,WaveInsert},
		{82,168,WaveDropLast},{234,178,WaveSquare},{277,188,WaveReset},{354,190,SynthWaveSpeed},
		{374,178,SynthFaster},{524,191,SynthDown},{571,151,SynthDelete},{605,151,SynthTransition}
	};
	for (const auto &hit:synthHits) {
		click(hit.x,43+hit.y);
		CHECK(commands.action==hit.action);
	}
	const int columns[]={407,431,455,491};
	for (int c=0;c<4;++c) for (int i=0;i<6;++i) {
		click(columns[c],43+150+8*i);
		CHECK(commands.action==SynthCell+c*6+i);
	}
	synth.show(&grid,false);
	CHECK(!synth.find(WaveDraw)->isVisible());

	// The compact editor shows the selected 128-point wave in one area.
	// Verify both halves of a point and both amplitude extremes.
	{
		live.waves[0].points[0]=127;
		live.waves[1].points[127]=-128;
		PPUIMEDSynth::WaveView graph(commands.base+SynthWaveGraph,&screen,&commands,PPPoint(32,50),
		                             live,-1,{theme,paper,ink,theme,frameColor});
		for (int side=0;side<2;++side) {
			live.right=side!=0;
			graph.paint(display.open());
			display.close();
			for (int x=0;x<2;++x) {
				CHECK((display.pixel(32+x,50)==frameColor)==!side);
				CHECK((display.pixel(286+x,113)==frameColor)==bool(side));
			}
		}
		CHECK(!SynthView::waveLength(1) && SynthView::waveLength(2)==2);
		CHECK(SynthView::waveLength(77)==76 && SynthView::waveLength(129)==128);
		CHECK(!SynthView::waveLength(130));
		CHECK(SynthView::wavePoint(0,0)==0 && SynthView::wavePoint(1,0)==0);
		CHECK(SynthView::wavePoint(255,63)==(127+(63<<8)));
		CHECK(SynthView::wavePoint(256,63)<0 && SynthView::wavePoint(0,64)<0);
		CHECK(SynthView::wavePoint(-1,0)<0 && SynthView::wavePoint(1,-1)<0);
	}

	commands.base=0x70000;
	PPUIMEDSample samples(&screen,&commands,commands.base,&grid,{theme,paper,ink,theme,ink});
	screen.paint();
	CHECK(samples.find(PCMGraph)->getLocation().y==120);
	MEDSampleView wave={};
	wave.span=wave.length=640;
	wave.pitch=428;
	wave.destination=856;
	wave.clipboard=wave.undo=wave.redo=true;
	wave.start=0;
	wave.end=511;
	wave.loop=true;
	wave.phase=1;
	wave.noiseLevel=20;
	wave.loopEnd=640;
	{
		// Native string gadgets and PPUI fields can submit a new range with
		// the command. Do not disable the button based on stale fields.
		struct SampleControls : TrackerUIUpdates {
			bool enabled[ActionCount]={},seen[ActionCount]={},valid=true;
			void setLabel(int id,const char *) override {
				if (id!=PCMStatus && !MEDSampleDialog::entry(id)) valid=false;
			}
			char notes[2][4]={};
			int picking=0;
			void setButtonText(int id,const char *label) override {
				if (id!=PCMPickPitch && id!=PCMPickDestination) valid=false;
				else std::snprintf(notes[id-PCMPickPitch],4,"%s",label);
			}
			void select(int id,bool on) override {
				if (!MEDSampleDialog::includes(id)) valid=false;
				if (on && (id==PCMPickPitch || id==PCMPickDestination)) picking=id;
			}
			void setEnabled(int id,bool on) override { seen[id]=true; enabled[id]=on; }
			void setValue(int,int,int) override {}
		} ui;
		MEDSampleView v=wave;
		v.end=0;
		v.destination=v.pitch;
		v.delay=20;
		v.update(ui,true);
		CHECK(ui.valid && ui.enabled[PCMChangeRate] && ui.enabled[PCMEcho]);
		for (int i=0;i<ActionCount;++i) CHECK(ui.seen[i]==MEDSampleDialog::includes(i));
		CHECK(v.rangeError(PCMChangeRate) && v.rangeError(PCMEcho) && v.rangeError(PCMNoise));
		v.destination=856;
		v.picking=PCMPickDestination;
		v.update(ui,true);
		CHECK(ui.valid && ui.picking==PCMPickDestination && !strcmp(ui.notes[0],"C-2") && !strcmp(ui.notes[1],"C-1"));
		v.end=20;
		CHECK(!v.rangeError(PCMChangeRate) && v.rangeError(PCMEcho));
		v.end=21;
		CHECK(!v.rangeError(PCMEcho) && !v.rangeError(PCMNoise));
		v.phase=11;
		CHECK(v.rangeError(PCMFilter) && v.rangeError(PCMBoost));
		v.end=22;
		CHECK(!v.rangeError(PCMFilter) && !v.rangeError(PCMBoost));
		v.end=637;
		CHECK(!v.rangeError(PCMDelete));
		v.end=638;
		CHECK(v.rangeError(PCMDelete) && v.rangeError(PCMCut));
		v.length=0;
		v.update(ui,true);
		CHECK(!ui.enabled[PCMChangeRate] && !ui.enabled[PCMEcho] && !ui.enabled[PCMVolume]);
		CHECK(ui.enabled[PCMLength] && ui.enabled[PCMResize]);
		CHECK(ui.enabled[PCMMonitor] && !ui.enabled[PCMRecord]);
		v.mode=MEDRecorder::Monitor;
		v.update(ui,true);
		CHECK(ui.enabled[PCMGraph]);
		v.mode=MEDRecorder::Idle;
		v.synth=true;
		v.update(ui,true);
		CHECK(!ui.enabled[PCMLength] && !ui.enabled[PCMResize]);
	}
	samples.update(wave);
	CHECK(!strcmp(key(commands.base+PCMPickPitch)->getText(),"c-2"));
	CHECK(!strcmp(key(commands.base+PCMPickDestination)->getText(),"c-1"));
	CHECK(!strcmp(static_cast<PPListBox *>(samples.find(PCMNoiseLevel))->getItem(0).getStrBuffer(),"20"));
	const struct { int x,y; Action action; } sampleHits[]={
		{164,146,PCMPlayDisplay},{234,146,PCMPlayRange},{178,158,PCMShowRange},{266,158,PCMShowAll},
		{22,181,PCMClear},{80,181,PCMDelete},{144,181,PCMRangeAll},
		{12,191,PCMCut},{92,191,PCMCopy},{180,191,PCMPaste},
		{207,180,PCMFilter},{249,180,PCMBoost},{305,191,PCMEcho},{479,158,PCMReverse},
		{332,146,PCMUndo},{361,146,PCMRedo},{332,157,PCMLoad},{361,157,PCMSave},
		{391,146,PCMMonitor},{482,146,PCMRecord},
		{510,157,PCMMix},{437,157,PCMDiscard},{335,170,PCMFreehand},{392,170,PCMVolume},
		{474,181,PCMPrevZero},{501,181,PCMNextZero},{625,191,PCMDots},
		{223,191,PCMNoise},{395,157,PCMToSynth},
		{610,147,PCMPickPitch},{610,157,PCMPickDestination},{541,170,PCMChangeRate},
		{532,181,PCMOctaveUp},{610,181,PCMOctaveDown},{533,191,PCMLoopRange},{568,191,PCMFromLoop}
	};
	for (const auto &hit:sampleHits) {
		click(hit.x,43+hit.y);
		CHECK(commands.action==hit.action);
	}
	PPPoint anchor(639,183),finish(31,120);
	PPEvent begin(eLMouseDown,&anchor,sizeof(anchor)),end(eLMouseUp,&finish,sizeof(finish));
	screen.raiseEvent(&begin);
	screen.raiseEvent(&end);
	CHECK(commands.action==PCMGraph);
	CHECK(!samples.stroke.active && samples.stroke.first==31 && samples.stroke.last==639);
	wave.freehand=true;
	wave.end=wave.start;
	samples.update(wave);
	CHECK(!samples.find(PCMNoise)->isEnabled() && samples.find(PCMToSynth)->isEnabled());
	auto pointer=[&](EEventDescriptor id,int x,int y) {
		PPPoint point(x,y+120);
		PPEvent event(id,&point,sizeof(point));
		screen.raiseEvent(&event);
	};
	pointer(eLMouseDown,20,20);
	pointer(eLMouseDrag,100,60);
	samples.update(wave);
	CHECK(samples.stroke.active && samples.stroke.preview.y[60]==40);
	pointer(eLMouseDrag,80,10);
	pointer(eLMouseUp,50,-2);
	CHECK(!samples.stroke.active && samples.stroke.first==20 && samples.stroke.last==100);
	CHECK(samples.stroke.preview.y[20]==20 && samples.stroke.preview.y[50]==0);
	CHECK(samples.stroke.preview.y[80]==10 && samples.stroke.preview.y[90]==35 && samples.stroke.preview.y[100]==60);
	wave.span=100;
	wave.offset=100;
	samples.update(wave);
	pointer(eLMouseDown,1,1);
	pointer(eLMouseUp,3,7);
	CHECK(samples.stroke.first==100 && samples.stroke.last==100);
	CHECK(samples.stroke.preview.y[0]==7 && samples.stroke.preview.y[6]==7 && !samples.stroke.preview.y[7]);
	pointer(eLMouseDown,639,63);
	pointer(eLMouseDrag,700,70);
	CHECK(samples.stroke.last==199 && samples.stroke.preview.y[639]==63);
	wave.offset=0;
	samples.update(wave);
	CHECK(!samples.stroke.active);
	commands.action=None;
	pointer(eLMouseUp,639,63);
	CHECK(commands.action==None);
	wave.span=0;
	CHECK(!samples.stroke.begin(wave,0,0));
	wave.length=wave.span=641;
	CHECK(!samples.stroke.begin(wave,0,0));
	samples.show(&grid,false);
	CHECK(!samples.find(PCMGraph)->isVisible());

	// The compact waveform occupies only 288 columns. A click selects
	// the same sample that was painted there, including after a zoom.
	{
		MEDSampleView compact={};
		compact.columns=MEDSampleDialog::GraphWidth;
		compact.offset=50;
		compact.length=1024;
		for (int span:{1,7,32,151,287,288,289,639,640,957}) {
			compact.span=span;
			for (int x=0;x<compact.columns;++x) {
				const int pos=compact.position(x);
				CHECK(compact.column(pos)<=x && x<compact.column(pos+1));
			}
		}
		MEDSampleStroke stroke;
		PPUIMEDSample::Graph graph(commands.base+PCMGraph,&screen,&commands,PPPoint(16,123),compact,
		                           {theme,paper,ink,theme,ink},stroke,compact.columns);
		auto point=[&](EEventDescriptor kind,int x,int y) {
			PPPoint pos(16+x,123+y);
			PPEvent event(kind,&pos,sizeof(pos));
			graph.dispatchEvent(&event);
		};
		compact.span=32;
		point(eLMouseDown,251,0);
		point(eLMouseUp,9,63);
		CHECK(commands.action==PCMGraph && stroke.first==51 && stroke.last==77);
		compact.freehand=true;
		point(eLMouseDown,45,12);
		point(eLMouseUp,45,12);
		CHECK(stroke.first==55 && stroke.last==55 && !stroke.preview.y[44] && !stroke.preview.y[54]);
		for (int x=45;x<54;++x) CHECK(stroke.preview.y[x]==12);
		point(eLMouseDown,0,0);
		point(eLMouseUp,300,65);
		CHECK(stroke.first==50 && stroke.last==81 && stroke.preview.y[287]==63);
		compact.span=289;
		CHECK(!stroke.begin(compact,287,0));
	}

	// The shared status and history strip stays below the grid and
	// lower pages. Hide it when the tabs leave less than a full PAL body.
	ClassicMeters footerLevels;
	PPUIMEDFooter footer(&screen,0x90000,&theme,footerLevels);
	struct GridCase { int width,height,body,rows; };
	for (const auto &test:{GridCase{640,179,120,15},GridCase{640,163,163,18},GridCase{640,179,120,15},
	                      GridCase{640,403,344,41},GridCase{975,438,379,45}}) {
		const int body=footer.layout(true,77,test.height);
		CHECK(body==test.body);
		CHECK(footer.height()==test.height-body);
		if (footer.height()) {
			CHECK(footer.find(MemoryValue)->getLocation().y==77+body);
			CHECK(footer.find(Spectrum)->getLocation().y==77+body+11);
		}
		const PPSize size(test.width,body);
		const PPUIMEDGrid::Viewport view(size);
		CHECK(view.rows==test.rows);
		CHECK(view.line(view.rows)==view.height);
		CHECK(view.width==640 && PPUIMEDGrid::local(PPPoint(640,64),size).x<0);
		for (int n:{4,8,12,16}) {
			ClassicGrid grid(n,false,view.rows);
			for (int c=0;c<n;++c) for (int r=0;r<grid.rows;++r) {
				for (int dy:{0,7}) {
					auto p=PPUIMEDGrid::local(PPPoint(grid.left(c)*view.width/640,view.line(r)+dy),size);
					CHECK(grid.hit(p.x,p.y,n)==r*grid.columns+c);
				}
			}
			CHECK(PPUIMEDGrid::local(PPPoint(100,view.top-1),size).y<0);
			CHECK(PPUIMEDGrid::local(PPPoint(100,view.height),size).y<0);
		}
	}
	CHECK(footer.layout(false,118,362)==362 && !footer.find(Spectrum)->isVisible());
	// The panel, grid, MISC swatches and history band must all follow
	// the active PPUI palette. Keep full precision until a MED edit.
	using Colors=GlobalColorConfig;
	auto *colors=Colors::getInstance();
	const PPColor dark(32,40,41),cursor(71,116,132),line(51,58,77);
	colors->setColor(Colors::ColorTheme,dark);
	colors->setColor(Colors::ColorCursor,cursor);
	colors->setColor(Colors::ColorCursorLine,line);
	colors->setColor(Colors::ColorPatternNote,PPColor(255,255,255));
	colors->setColor(Colors::ColorPatternInstrument,PPColor(114,125,236));
	unsigned short rgb[8];
	colors->getMEDColors(rgb);
	CHECK(rgb[MEDPalette::Face]==0x222);
	// The dash and hold strokes use the full cell, including scanline 7.
	for (int tracks : {4,12,16}) {
		auto *graphics=display.open();
		PPUIMEDGrid grid(*graphics,PPPoint(0,0),PPSize(640,120));
		ClassicGrid layout(tracks);
		grid.cell(layout,8,0,false,false,"-|- 10000");
		for (int y=0;y<8;++y) for (int x=0;x<3*layout.cell;++x) {
			const int bit=x%layout.cell;
			const bool vertical=x/layout.cell==1;
			const bool expected=vertical ? (tracks==4 ? bit>=6 && bit<=8 : bit==2)
			                             : y==3 && (tracks==4 ? bit>=3 && bit<=12 : bit>=1);
			const auto mark=ClassicGrid::noteMark(vertical?'|':'-',layout.cell);
			CHECK(bool(mark.bits(layout.cell,y)&(1u<<(layout.cell-1-bit)))==expected);
			CHECK((display.pixel(layout.left(0)+x,64+y)==PPColor(255,255,255))==expected);
		}
		display.close();
	}
	auto checkGrid=[&](PPColor face,PPColor cursor,PPColor line,PPColor instrument) {
		auto *graphics=display.open();
		PPUIMEDGrid grid(*graphics,PPPoint(0,0),PPSize(640,120));
		ClassicGrid layout(8);
		bool muted[8]={};
		grid.row(layout,7,0,false);
		grid.cell(layout,8,0,false,false,"C#3 10F03");
		grid.overlay(layout,8,0,8,muted,0,0,1u<<2);
		int armedPixels=0;
		for (int y=0;y<8;++y) for (int x=-8;x<0;++x)
			if (display.pixel(layout.label(2)+x,y)!=display.pixel(layout.label(1)+x,y)) ++armedPixels;
		CHECK(armedPixels>0);
		PPUIMEDHistory history(0,&screen,PPPoint(0,120),PPSize(640,48),footerLevels);
		history.paint(graphics);
		CHECK(display.pixel(30,124)==face);
		CHECK(display.pixel(28,60)==line);
		CHECK(display.pixel(layout.left(0),ClassicGrid::CursorTop)==cursor);
		int inkCount=0;
		for(int y=64;y<72;++y) for(int x=64;x<72;++x)
			if (display.pixel(x,y)==instrument) ++inkCount;
		CHECK(inkCount>0);
		display.close();
	};
	checkGrid(dark,cursor,line,PPColor(114,125,236));
	colors->setSongPalette(rgb);
	CHECK(colors->getColor(Colors::ColorButtonText)==PPColor(255,255,255));
	unsigned short embedded[8]={0x123,0xccc,0x567,0x89a,0xf00,0xf88,0xfaa,0xfcc};
	colors->setSongPalette(embedded);
	colors->getMEDColors(rgb);
	CHECK(!std::memcmp(embedded,rgb,sizeof(rgb)));
	CHECK(TrackerConfig::colorPatternEditorBackground==PPColor(17,34,51));
	checkGrid(PPColor(136,153,170),PPColor(255,0,0),PPColor(85,102,119),PPColor(204,204,204));
	colors->setSongPalette(nullptr);
	CHECK(TrackerConfig::colorPatternEditorBackground==PPColor(0,0,0));
	checkGrid(dark,cursor,line,PPColor(114,125,236));

	// A tall panel must keep the original eight-pixel strike and a
	// 63-pixel peak. The next silent paint must restore the background.
	{
		ClassicGrid layout(4);
		auto *graphics=display.open();
		PPUIMEDGrid grid(*graphics,PPPoint(0,0),PPSize(640,256));
		const int bottom=grid.view.height;
		const int x=layout.meter(0)+10;
		const auto background=display.pixel(x,bottom-1);
		grid.signal(layout,0,63,nullptr);
		CHECK(display.pixel(x,bottom-64)==background);
		CHECK(display.pixel(x,bottom-63)!=background && display.pixel(x,bottom-1)!=background);
		PPUIMEDGrid silent(*graphics,PPPoint(0,0),PPSize(640,256));
		silent.signal(layout,0,0,nullptr);
		CHECK(display.pixel(x,bottom-63)==background && display.pixel(x,bottom-1)==background);
		bool muted[4]={};
		silent.overlay(layout,4,0,4,muted,0,0);
		const int y=silent.view.line(silent.view.center());
		CHECK(display.pixel(layout.left(0),y-2)==cursor && display.pixel(layout.left(0),y+8)==cursor);
		display.close();
	}

	// A single note lights all three banks. Check the last lit pixel
	// in each bank as the PAL clock advances without another note.
	{
		auto *graphics=display.open();
		ClassicGrid layout(4);
		ClassicMeters levels;
		NoteEvents notes;
		PPUIMEDGrid initial(*graphics,PPPoint(0,0),PPSize(640,208));
		PPUIMEDHistory history(0,&screen,PPPoint(0,208),PPSize(640,48),levels);
		history.paint(graphics);
		const int bottom=initial.view.height;
		const int x=layout.meter(0)+10;
		const auto paper=display.pixel(x,bottom-1), face=display.pixel(19,bottom+39);
		unsigned last=0;
		CHECK(notes.push({0,1,37,64}));
		for (unsigned frame=0;frame<=32;++frame) {
			CHECK(levels.advance(notes,frame*20,last,36,0,false,true,true));
			PPUIMEDGrid grid(*graphics,PPPoint(0,0),PPSize(640,208));
			grid.signal(layout,0,levels.channels[0],nullptr);
			history.paint(graphics);
			const int height=frame<32 ? 63-2*frame : 0;
			CHECK(display.pixel(x,bottom-height-1)==paper);
			if (height) CHECK(display.pixel(x,bottom-height)!=paper);
			for (int col:{19,283}) {
				CHECK(display.pixel(col,bottom+7+frame)==face);
				if (frame<32) CHECK(display.pixel(col,bottom+8+frame)!=face);
			}
		}
		display.close();
	}

	PPUIMEDGrid displayGrid(*display.open(),PPPoint(0,0),PPSize(640,168));
	ClassicMeters meters;
	meters.trigger(1,43,3,64);
	signed char trace[ClassicTrace::Samples]={};
	trace[0]=-32;
	trace[47]=31;
	for (int n:{4,8,16}) {
		ClassicGrid layout(n);
		bool muted[16]={};
		displayGrid.row(layout,7,10,false);
		displayGrid.cell(layout,7,n-1,false,false,"C#3 10F03");
		displayGrid.overlay(layout,n,0,n,muted,n-1,8);
		displayGrid.signal(layout,3,meters.channels[3],trace);
	}
	display.close();

	commands.base=0x60000;
	PPUIControlPanel welcome(&screen,&commands,commands.base,&theme);
	welcome.mount(host);
	buildMEDWelcomeLayout(welcome);
	screen.paint();
	commands.action=None;
	click(181,51);
	CHECK(commands.action==PlayPage);
	int inkPixels=0;
	MEDWelcome::paint([&](int x,int y,int length,MEDPalette::Pen pen) {
		CHECK(x>=0 && x+length<=MEDWelcome::Width && length>0);
		CHECK(pen==MEDPalette::Shadow || pen==MEDPalette::Face || pen==MEDPalette::Text);
		for (int i=0;i<length;++i) CHECK(MEDWelcome::pixel(x+i,y)!=0);
		inkPixels+=length;
	});
	CHECK(inkPixels>0);

	// SDL and Amiga virtual keys, followed by Cocoa's historical virtual
	// layout with independent physical keypad codes.
	pp_uint16 lockedPad[3]={VK_NUMPAD5,0,0};
	const PPEvent locked=ppKeyDown(lockedPad,true),plain=ppKeyDown(lockedPad,false);
	CHECK(ppCapsLock(locked) && !ppCapsLock(plain));
	CHECK(locked.getDataSize()==sizeof(lockedPad) && !std::memcmp(locked.getDataPtr(),lockedPad,sizeof(lockedPad)));
	CHECK(MEDKeys::lookup(medRawKey(lockedPad[0],lockedPad[1]),medQualifier(locked,0),true)==InsertAdvance);
	CHECK(MEDKeys::lookup(medRawKey(lockedPad[0],lockedPad[1]),medQualifier(plain,0),true)==None);
	CHECK(medRawKey(VK_DIVIDE,0)==0x5c && medRawKey(VK_MULTIPLY,0)==0x5d);
	CHECK(medRawKey(VK_SUBTRACT,0)==0x4a && medRawKey(VK_ADD,0)==0x5e);
	CHECK(medRawKey(VK_SEPARATOR,0)==0x43 && medRawKey(VK_DECIMAL,0)==0x3c);
	CHECK(medRawKey(VK_MULTIPLY,SC_KP_DIVIDE)==0x5c);
	CHECK(medRawKey(VK_SUBTRACT,SC_KP_MULTIPLY)==0x5d);
	CHECK(medRawKey(VK_ADD,SC_KP_MINUS)==0x4a && medRawKey(VK_SEPARATOR,SC_KP_PLUS)==0x5e);
	CHECK(medRawKey(VK_DECIMAL,SC_KP_ENTER)==0x43 && medRawKey(VK_UNDEFINED,SC_KP_DECIMAL)==0x3c);
	CHECK(medRawKey(0,SC_KP_LEFTPAREN)==0x5a && medRawKey(0,SC_KP_RIGHTPAREN)==0x5b);
	CHECK(medRawKey(VK_RETURN,0)==0x44 && medRawKey('Q',SC_A)==0x20);
	for (bool classic:{false,true}) {
		CHECK(MEDKeys::lookup(medRawKey(VK_TAB,0),0,classic)==MarkRow);
		CHECK(MEDKeys::lookup(medRawKey(VK_TAB,0),1,classic)==None);
	}
	CHECK(MEDKeys::lookup(medRawKey(VK_RETURN,0),1,true)==HoldChord);
	CHECK(MEDKeys::lookup(medRawKey(VK_RETURN,0),1,false)==HoldChord);
	CHECK(MEDKeys::lookup(medRawKey('A',SC_A),0,false)==HoldNote);
	CHECK(MEDKeys::lookup(medRawKey('A',SC_A),8,false)==None);
	CHECK(MEDKeys::lookup(medRawKey('A',SC_A),8,true)==ToggleAdvance);
	for (unsigned key='A';key<='V';++key)
		CHECK(MEDKeys::fieldKey(medTypingKey(key,0),0)==FieldDigit0+10+key-'A');
	CHECK(MEDKeys::fieldKey(medTypingKey('W',SC_W),0)==None);
	CHECK(MEDKeys::fieldKey(medTypingKey('Q',SC_A),1)==FieldDigit0+42);
	CHECK(MEDKeys::fieldKey(medTypingKey('V',SC_V),2)==FieldDigit63);
	CHECK(MEDKeys::fieldKey(medTypingKey('0',SC_0),0)==FieldDigit0);
	CHECK(medAlphaKey('Q',SC_A)==FieldDigit0+10 && medAlphaKey('A',SC_Q)==FieldDigit0+26);
	CHECK(medAlphaKey('V',SC_V)==FieldDigit31 && medAlphaKey('W',SC_W)==FieldDigit0);
	CHECK(medAlphaKey('1',SC_1)==FieldDigit0+1 && medAlphaKey('0',SC_0)==FieldDigit0);
	CHECK(medAlphaKey(VK_NUMPAD1,0)==None && medAlphaKey(VK_DECIMAL,SC_KP_ENTER)==None);
	// The desktop command modifier follows the Amiga action table.
	const struct { unsigned scan; Action track,block; } commandsByKey[]={
		{SC_X,CutTrack,CutBlock},{SC_C,CopyTrack,CopyBlock},{SC_V,PasteTrack,PasteBlock}
	};
	for (const auto &key:commandsByKey) {
		const auto raw=medTypingKey(0,key.scan);
		CHECK(medCommandKey(raw,KeyModifierCTRL)==key.track);
		CHECK(medCommandKey(raw,KeyModifierCTRL|KeyModifierSHIFT)==key.block);
		CHECK(medCommandKey(raw,KeyModifierSHIFT)==None && medCommandKey(raw,KeyModifierCTRL|KeyModifierALT)==None);
	}
	CHECK(medCommandKey(medTypingKey('F',0),KeyModifierCTRL)==SampleFilter);
	CHECK(medCommandKey(medTypingKey('F',0),KeyModifierCTRL|KeyModifierSHIFT)==WriteFilter);
	CHECK(medCommandKey(medTypingKey('O',0),KeyModifierCTRL)==None);
	CHECK(medCommandKey(medTypingKey('O',0),KeyModifierCTRL|KeyModifierSHIFT)==RangeSlideVolume);
	CHECK(medCommandKey(medTypingKey('T',0),KeyModifierCTRL)==RangeSlide1);
	CHECK(medCommandKey(medTypingKey('T',0),KeyModifierCTRL|KeyModifierSHIFT)==RangeSlide2);
	for (bool classic:{false,true}) {
		CHECK(medCommandKey(medTypingKey(VK_SPACE,0),KeyModifierCTRL,classic)==PlayBlock);
		CHECK(medCommandKey(medTypingKey(VK_SPACE,0),KeyModifierCTRL|KeyModifierSHIFT,classic)==ResetMidiEffects);
	}
	CHECK(medCommandKey(medTypingKey('P',0),KeyModifierCTRL)==Play);
	CHECK(medCommandKey(medTypingKey('I',SC_I),KeyModifierCTRL,true)==FocusInstrumentName);
	CHECK(medCommandKey(medTypingKey('I',0),KeyModifierCTRL|KeyModifierSHIFT,true)==ClearInstrumentName);
	CHECK(medCommandKey(medTypingKey('R',SC_R),KeyModifierCTRL,true)==FocusLoopStart);
	CHECK(medCommandKey(medTypingKey('I',SC_I),KeyModifierCTRL,false)==FocusInstrumentName);
	CHECK(medCommandKey(medTypingKey('R',SC_R),KeyModifierCTRL,false)==None);
	CHECK(medCommandKey(medTypingKey('A',0),KeyModifierCTRL)==None);
	PPUIProTrackerKeys pt;
	Action result=None;
	CHECK(pt.handle(VK_SHIFT,SC_RSHIFT,KeyModifierSHIFT,false,false,result) && result==None);
	CHECK(pt.handle(VK_F3,0,KeyModifierSHIFT,false,false,result) && result==CutTrack);
	CHECK(pt.handle(VK_F3,0,KeyModifierSHIFT,false,false,result) && result==None);
	CHECK(pt.handle(VK_F3,0,KeyModifierSHIFT,true,false,result) && result==None);
	CHECK(pt.handle(VK_SHIFT,SC_RSHIFT,0,true,false,result) && result==None);
	CHECK(pt.handle(VK_RMENU,SC_RALT,KeyModifierALT,false,false,result) && result==None);
	CHECK(pt.handle(VK_RMENU,SC_RALT,0,true,false,result) && result==ContinueSong);
	CHECK(pt.handle(0,SC_RGUI,0,false,false,result) && result==None);
	pt.reset();
	CHECK(pt.handle(0,SC_RGUI,0,true,false,result) && result==None);
	CHECK(pt.handle(VK_SPACE,0,0,false,true,result) && result==Stop);
	CHECK(pt.handle(VK_SPACE,0,0,false,false,result) && result==None);
	CHECK(pt.handle(VK_SPACE,0,0,true,false,result) && result==None);
	CHECK(pt.handle(VK_TAB,0,KeyModifierSHIFT,false,false,result) && result==CursorLeft);
	CHECK(pt.handle(VK_F4,0,KeyModifierALT,false,false,result) && result==CopyBlock);

	Action armed=None;
	CHECK(miscCommand(armed,ConfirmMisc)==None);
	CHECK(miscCommand(armed,ArmAll)==None && armed==ArmAll);
	CHECK(miscCommand(armed,ArmAll)==None && armed==None);
	CHECK(miscCommand(armed,ArmQuit)==None && armed==ArmQuit);
	CHECK(miscCommand(armed,ArmSong)==None && armed==ArmSong);
	CHECK(miscCommand(armed,ConfirmMisc)==ClearSequence && armed==None);
	CHECK(miscCommand(armed,ConfirmMisc)==None);
	return 0;
}
