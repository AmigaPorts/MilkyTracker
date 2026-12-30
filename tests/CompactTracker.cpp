#include "CompactTracker.h"
#include "CompactPlayback.h"
#include "AudioDriver_NULL.h"
#include "ControlIDs.h"
#include <cstdio>
#include <vector>

using namespace TrackerActions;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#test); return 1; } } while (0)

struct Layout : TrackerUI {
	std::vector<Item> items;
	void create(const Item &i) override { items.push_back(i); }
	void endPanel() override { items.push_back({Panel,-1,0,0,0,0,"",0}); }
};

static int samples()
{
	std::vector<unsigned char> data(1084+1024+64);
	data[950]=1;
	std::memcpy(&data[1080],"M.K.",4);
	data[43]=32;
	data[45]=64;
	for (int i=0;i<64;i++) data[2108+i]=i;
	const auto original=data;
	CompactTracker e;
	CHECK(e.song.attach(data.data(),data.size()));
	auto &sample=e.sample;
	const auto &v=sample.graph();
	auto edit=[&](Action key,int value=0,const MEDSampleStroke *stroke=nullptr) {
		return sample.command(e.song,key,value,e.dirty,stroke);
	};
	int input=0;
	for (auto mode:{CompactTracker::Standard,CompactTracker::Classic,CompactTracker::Octamed}) {
		e.layout=mode;
		Action open=e.command(mode==CompactTracker::Octamed?int(SamplePage):int(MAINMENU_SMPEDIT),input);
		CHECK(open==SamplePage && e.navigate(open));
		CHECK(e.pages.shows(PlayPage) && e.showingSample() && !e.pages.shows(InstrumentPage));
		Layout page;
		e.build(page,"Test");
		int graphs=0,patterns=0;
		for (auto &item:page.items) {
			if (item.kind==TrackerUI::Waveform && item.id==PCMGraph && item.width==640 && item.height==64) ++graphs;
			if (item.kind==TrackerUI::Pattern) ++patterns;
		}
		CHECK(graphs==1 && patterns==0 && e.supports(PCMFreehand));
		CHECK(e.navigate(InstrumentPage) && e.showingSample());
		CHECK(e.navigate(FilePage) && !e.showingSample());
		CHECK(e.navigate(SamplePage) && e.pages.shows(InstrumentPage));
		CHECK(e.navigate(PatternPage) && e.pages.shows(InstrumentPage));
		CHECK(e.navigate(PlayPage));
		CHECK(e.command(mode==CompactTracker::Octamed?int(InstrumentPage):int(MAINMENU_INSEDIT),input)==InstrumentPage);
	}
	CHECK(e.navigate(SamplePage));
	CHECK(v.length==64 && v.span==64 && v.y[639]==47);
	MEDSampleStroke stroke;
	CHECK(stroke.begin(v,309,63) && stroke.finish(140,32));
	CHECK(!edit(PCMGraph,0,&stroke) && v.start==14 && v.end==30);
	CHECK(!edit(PCMShowRange) && v.span==17 && v.offset==14 && v.start==v.end);
	CHECK(!edit(PCMRangeAll) && v.start==14 && v.end==30);
	CHECK(!e.dirty && edit(PCMLoopRange) && data==original);
	CHECK(!edit(PCMEnd,31) && !edit(PCMLoopRange));
	CHECK(v.loop && v.loopStart==14 && v.loopEnd==32 && e.song.sample(1).repeat==9);
	CHECK(!edit(PCMLoopEnd) && !edit(PCMLoopDec) && v.loopEnd==30);
	CHECK(!edit(PCMFromLoop) && v.start==14 && v.end==29);
	CHECK(!edit(PCMReverse) && v.undo && data[2108+14]==29 && data[2108+29]==14);
	CHECK(data[2108+13]==13 && data[2108+30]==30);
	CHECK(!edit(PCMUndo) && v.redo && data[2108+14]==14);
	CHECK(!edit(PCMRedo) && v.undo && data[2108+14]==29);
	CHECK(!edit(PCMUndo) && !edit(PCMShowAll) && !edit(PCMFreehand));
	CHECK(stroke.begin(v,152,12) && stroke.finish(152,12));
	CHECK(!edit(PCMGraph,0,&stroke));
	for (int i=0;i<64;++i) CHECK(data[2108+i]==(i==15 ? 176 : i));
	CHECK(!edit(PCMUndo) && data[2108+15]==15);
	CHECK(!edit(PCMStart,10) && !edit(PCMEnd,13));
	CHECK(!edit(PCMGain,200) && !edit(PCMGainEnd,200) && !edit(PCMVolume));
	CHECK(data[2118]==20 && data[2121]==26 && data[2122]==14);
	CHECK(!edit(PCMUndo) && !edit(PCMClear) && !v.redo && data[2118]==0);
	CHECK(!edit(PCMUndo) && !edit(PCMFilter) && !edit(PCMUndo));
	CHECK(edit(PCMEcho) && !edit(PCMDelay,1) && !edit(PCMEcho) && !edit(PCMUndo));
	CHECK(!edit(PCMZoomIn) && v.span==32 && edit(PCMGraph,0,&stroke));
	CHECK(e.action(NextInstrument) && !v.length && !v.undo && !v.redo && edit(PCMReverse));
	CHECK(e.action(PrevInstrument) && v.length==64 && !v.redo);
	CHECK(!std::memcmp(data.data()+2108,original.data()+2108,64));
	return 0;
}

struct TempoUpdates : TrackerUIUpdates {
	std::vector<int> labels,sliders;
	void setLabel(int id,const char *) override { labels.push_back(id); }
	void select(int id,bool) override { labels.push_back(id); }
	void setValue(int id,int,int) override { sliders.push_back(id); }
};

static int mixerAndBlocks(int channels)
{
	std::vector<unsigned char> data(1084+channels*256*2);
	data[950]=2;
	data[953]=1;
	std::memcpy(&data[1080],"4CHN",4);
	data[1080]='0'+channels;
	CompactTracker e;
	CHECK(e.song.attach(data.data(),data.size()));
	for (auto mode:{CompactTracker::Standard,CompactTracker::Classic,CompactTracker::Octamed}) {
		e.layout=mode;
		int input=0;
		const int id=mode==CompactTracker::Octamed ? int(BlockPage) : int(BUTTON_PATTERN_TOOLS);
		CHECK(e.supports(id) && e.command(id,input)==BlockPage);
		CHECK(e.navigate(BlockPage) && e.supports(InsertTrack) && e.supports(CopyBlock));
		CHECK(e.supports(VolumePage) && e.navigate(VolumePage) && e.supports(SetMasterVolume));
		TempoUpdates changes;
		e.updateTempo(changes,e.bpm,1);
		CHECK(changes.labels.empty() && changes.sliders.empty());
		CHECK(e.navigate(PlayPage));
		e.updateTempo(changes,e.bpm,1);
		CHECK(changes.labels.size()==1);
		if (mode==CompactTracker::Octamed) {
			CHECK(e.supports(SetTicks) && e.supports(SetBPM));
			CHECK(changes.labels[0]==LengthValue && changes.sliders.size()==1 && changes.sliders[0]==SetTicks);
			CHECK(e.action(SetTicks,31) && e.action(SetBPM,255));
			CHECK(e.speed==31 && e.bpm==255);
		} else CHECK(changes.labels[0]==STATICTEXT_SPEED_SPEED && changes.sliders.empty());
	}
	CHECK(e.action(Mark3) && e.highlighted(0,0) && e.highlighted(0,63));
	CHECK(!e.highlighted(0,1) && !e.highlighted(1,63) && !e.highlighted(0,-1) && !e.highlighted(0,64));
	CHECK(e.point(0,63) && e.action(MarkRow) && !e.highlighted(0,63));
	CHECK(e.action(Mark3) && e.highlighted(0,63) && !e.highlighted(0,0));
	CHECK(e.action(ClearMarks) && !e.highlighted(0,63) && !e.dirty);
	CHECK(e.action(Play) && !e.action(Mark8) && e.action(Action(VolumeTrack0+channels-1)));
	CHECK(e.action(TrackDown10) && e.action(MasterDown10));
	CHECK(e.volume.master==54 && e.volume.levels[channels-1]==54);
	CHECK(e.action(SetTrackVolume,0) && e.volume.levels[channels-1]==1);
	CHECK(e.action(SetTrackVolume,99) && e.action(MasterUp10));
	CHECK(e.volume.levels[channels-1]==64 && !e.dirty);
	CHECK(e.action(Stop));
	for (int c=0;c<channels;++c)
		for (int r=0;r<64;++r) e.song.cell(0,r,c).data[3]=r+c+1;
	const auto original=data;
	CHECK(!e.action(PasteBlock) && e.action(CopyBlock) && !e.dirty);
	CHECK(e.point(channels-1,63) && e.action(SwapTrack) && e.dirty);
	CHECK(e.song.cell(0,63,channels-1).param()==64);
	CHECK(e.action(NextOrder) && e.action(PasteBlock));
	for (int c=0;c<channels;++c) {
		const int source=c ? c : channels-1;
		for (int r=0;r<64;++r) CHECK(e.song.cell(1,r,c).param()==unsigned(r+source+1));
	}
	CHECK(e.action(PrevOrder) && e.action(SwapTrack));
	CHECK(!std::memcmp(data.data(),original.data(),1084+channels*256));
	CHECK(e.point(1,63) && e.action(CutTrack) && !e.song.cell(0,63,1).param());
	CHECK(e.action(PasteTrack) && e.action(DeleteTrack));
	CHECK(e.song.cell(0,0,1).param()==3 && !e.song.cell(0,63,channels-1).param());
	CHECK(e.action(InsertTrack) && !e.song.cell(0,0,1).param() && e.song.cell(0,63,2).param()==66);
	CHECK(e.action(Play) && !e.action(CutBlock) && !e.action(DeleteTrack));
	CHECK(e.action(CopyTrack) && e.action(FreeBuffer) && e.action(Stop) && !e.action(PasteTrack));
	return 0;
}

static int ranges(int channels)
{
	std::vector<unsigned char> data(1084+channels*256);
	data[950]=1;
	std::memcpy(&data[1080],"4CHN",4);
	data[1080]='0'+channels;
	data[45+16*30]=64;
	CompactTracker e;
	CHECK(e.song.attach(data.data(),data.size()));
	for (auto mode:{CompactTracker::Standard,CompactTracker::Classic,CompactTracker::Octamed}) {
		e.layout=mode;
		CHECK(e.navigate(RangePage) && e.palPage());
		Layout page;
		e.build(page,"Test");
		int tracks=0,panels=0,fields=0;
		for (auto &item:page.items) {
			if (item.id>=RangeTrack0 && item.id<=RangeTrack15) ++tracks;
			if (item.id==ChordPanel) ++panels;
			if (item.id==EchoDistance || item.id==EchoMinimum) ++fields;
		}
		CHECK(tracks==16 && panels==1 && fields==2 && e.supports(ChordMode) && e.supports(RangeEcho));
		CHECK(e.navigate(PlayPage));
	}
	auto cell=[&](int x,int y){ return e.song.cell(0,y,x); };
	cell(1,2).note(428,17);
	cell(2,2).note(381,31);
	cell(1,3).note(339,17);
	CHECK(e.point(2,3) && e.point(1,2,true));
	CHECK(e.range.visibleMask(0,channels,2)==6 && e.range.visibleMask(0,channels,4)==0);
	CHECK(e.action(RangeCopy) && !e.dirty && e.range.firstTrack==-1);
	CHECK(e.point(0,63) && e.action(RangeClearTracks) && !e.action(RangePasteSelected));
	CHECK(e.action(RangeTrack0) && e.action(Action(RangeTrack0+2)) && e.action(RangePasteSelected));
	CHECK(cell(0,63).instrument()==17 && cell(2,63).instrument()==31 && !cell(1,63).period());
	CHECK(e.action(PasteBlock) && cell(1,0).period()==381 && cell(0,1).period()==339);
	CHECK(e.action(CopyTrack) && e.point(channels-1,62) && e.action(RangePaste));
	CHECK(cell(channels-1,63).period()==339);
	CHECK(e.action(RangeSelectTrack) && !e.action(RangeSpread2) && e.action(RangeCut));
	CHECK(!cell(channels-1,63).period() && e.action(RangeSelectBlock) && e.action(RangeClear));
	CHECK(e.point(0,0) && e.action(RangeSelectTrack));
	for (int r=0;r<4;++r) cell(0,r).note(428,17);
	CHECK(e.action(RangeSpread3));
	for (int r=0;r<4;++r) CHECK(cell(r%3,r).instrument()==17);
	CHECK(e.action(RangeSelectBlock) && e.action(RangeClear));
	cell(0,0).note(428,17);
	cell(0,12).data[2]=15;
	CHECK(e.action(RangeSelectTrack) && !e.action(RangeEcho) && e.action(ToggleEntry));
	CHECK(e.action(EchoDistance,1000) && e.range.distance==999 && !e.action(RangeEcho));
	CHECK(e.action(EchoDistance,4) && e.action(EchoMinimum,0) && e.range.minimum==1);
	CHECK(e.action(RangeEcho) && cell(0,4).instrument()==17 && cell(0,4).param()==32);
	CHECK(cell(0,8).param()==16 && cell(0,12).effect()==15 && !cell(0,16).period());
	CHECK(e.point(0,5) && e.action(RangeSlideVolume) && cell(0,5).param()==28);
	CHECK(e.action(RangeCancel));
	cell(1,0).note(428,17);
	cell(1,4).note(328,31);
	CHECK(e.point(1,0) && e.action(RangeSlide2));
	CHECK(cell(1,0).instrument()==17 && cell(1,0).effect()==1 && cell(1,0).param()==5);
	CHECK(e.point(1,1) && e.action(RangeSlide1));
	CHECK(cell(1,1).instrument()==31 && cell(1,1).effect()==3 && !cell(1,4).period());
	CHECK(e.point(0,20) && e.action(ToggleChord) && e.status().chord);
	e.input(0,0x31);
	CHECK(e.row==20 && e.channel==2 && !e.release(0x33));
	e.input(2,0x32);
	CHECK(cell(0,20).period()==856 && cell(2,20).period()==762);
	CHECK(e.release(0x31) && e.row==21 && e.channel==0);
	CHECK(e.action(ChordReset));
	e.input(4,0x33);
	CHECK(!e.release(0x32) && e.release(0x33) && e.row==22 && e.channel==2);
	e.input(5,0x34);
	CHECK(e.action(Play) && !e.release(0x34) && !e.action(RangeSelectBlock) && !e.action(RangePaste));
	return 0;
}

static int transpose(int channels)
{
	// Pattern 0 is referenced twice, pattern 1 is unsequenced.
	std::vector<unsigned char> data(1084+channels*256*3+8);
	data[950]=3;
	data[954]=2;
	data[43]=data[49]=4;
	data[45]=64;
	std::memcpy(&data[1080],"4CHN",4);
	data[1080]='0'+channels;
	CompactTracker e;
	CHECK(e.song.attach(data.data(),data.size()));
	for (auto mode:{CompactTracker::Standard,CompactTracker::Classic,CompactTracker::Octamed}) {
		e.layout=mode;
		const int id=mode==CompactTracker::Octamed ? int(TransposePage) : int(MAINMENU_TRANSPOSE);
		int value=0;
		CHECK(e.supports(id) && e.command(id,value)==TransposePage);
		CHECK(e.navigate(TransposePage));
		Layout page;
		e.build(page,"Test");
		int shifts=0,sliders=0,entries=0;
		for (auto &item:page.items) {
			if (item.id>=TransposeUp && item.id<=OctaveDown && e.supports(item.id)) ++shifts;
			if (item.id==SetPlayTranspose && item.range && item.range->min==-12 && item.range->max==12) ++sliders;
			if (item.id==SetAnnotation && e.supports(item.id)) ++entries;
		}
		CHECK(shifts==4 && sliders==1 && entries==1);
		CHECK(e.action(SourceNote) && e.navigate(PlayPage) && !e.transpose.picking);
	}
	CHECK(e.navigate(TransposePage));
	auto cell=[&](int index,int track,int row){return e.song.patternCell(index,row,track);};
	for (int b=0;b<3;++b) {
		cell(b,0,0).note(428,17);
		cell(b,0,0).data[2]|=12;
		cell(b,0,0).data[3]=43;
		cell(b,1,1).note(428,31);
		cell(b,2,2).note(428,17);
	}
	const auto initial=data;
	CHECK(e.editTranspose(TransposeUp,0,nullptr,[](){return false;})==nullptr);
	CHECK(e.action(PlayTransposeDown) && e.transpose.amount==-1);
	CHECK(e.action(SetPlayTranspose,-50) && e.transpose.amount==-12);
	CHECK(e.action(SetPlayTranspose,50) && e.transpose.amount==12);

	CHECK(!e.editTranspose(SetAnnotation,0,"Session note"));
	CHECK(!std::strcmp(e.transposeView().annotation,"Session note"));
	CHECK(!e.dirty && data==initial);
	CHECK(e.action(TransposeUp));
	for (int i=0;i<3;++i) CHECK(cell(i,0,0).period()==404);
	CHECK(e.action(AffectBlock) && e.action(AffectCurrent) && e.action(SetInstrument,17));
	CHECK(e.action(TransposeDown) && cell(0,0,0).period()==428);
	CHECK(cell(0,1,1).period()==404 && cell(1,0,0).period()==404);
	CHECK(e.action(AffectTracks) && e.action(RangeClearTracks) && e.action(Action(RangeTrack0+2)));
	CHECK(e.action(OctaveUp) && cell(0,2,2).period()==214 && cell(0,0,0).period()==428);
	CHECK(e.action(OctaveUp) && cell(0,2,2).period()==214);
	CHECK(e.action(AffectRange) && !e.action(TransposeUp));
	CHECK(e.point(2,1) && e.point(0,0,true) && e.action(AffectAll));
	CHECK(e.action(OctaveDown) && cell(0,0,0).period()==856 && cell(0,2,2).period()==214);
	CHECK(e.action(TransposeDown) && cell(0,0,0).period()==453);
	CHECK(e.action(AffectTrack) && e.action(SourceNote) && e.pickTransposeNote(11));
	CHECK(!e.action(ReplaceNote) && !e.pickTransposeNote(1));
	CHECK(e.action(TargetNote) && e.pickTransposeNote(14));
	CHECK(!std::strcmp(e.transposeView().notes[1],"D-2"));
	CHECK(e.action(ReplaceNote) && cell(0,0,0).period()==381);
	CHECK(e.action(SwapNotes) && cell(0,0,0).period()==453);
	CHECK(e.action(SourceInstrument) && e.action(SetInstrument,31) && e.action(TargetInstrument));
	cell(0,0,3).note(427,17);
	cell(0,0,4).note(0,17);
	CHECK(e.action(ReplaceInstrument) && cell(0,0,3).instrument()==31 && cell(0,0,3).period()==427);
	CHECK(cell(0,0,4).instrument()==17);
	CHECK(e.action(SwapInstruments) && cell(0,0,0).instrument()==17);
	CHECK(e.action(DeleteInstrumentNotes) && !cell(0,0,0).period() && !cell(0,0,4).instrument());
	CHECK(cell(0,0,0).effect()==12 && cell(0,0,0).param()==43 && cell(0,2,2).instrument()==17);
	cell(0,0,0).note(428,1);
	CHECK(e.action(Play) && !e.action(TransposeUp));
	return 0;
}

static int sharedPlayback(int channels)
{
	struct Output : AudioDriver_NULL {
		bool audible() {
			advance();
			for (unsigned i=0;i<bufferSize;++i)
				if (compensateBuffer[i]) return true;
			return false;
		}
	} output;
	CompactTracker e;
	CompactPlayback transport(&output);
	std::vector<unsigned char> data(1084+channels*256+32);
	data[950]=1;
	std::memcpy(&data[1080],"4CHN",4);
	data[1080]='0'+channels;
	data[43]=data[49]=16;
	data[45]=64;
	for (int i=0;i<32;++i) data[data.size()-32+i]=i<16 ? 60 : 196;
	CHECK(e.song.attach(data.data(),data.size()));
	auto cell=e.song.cell(0,0,0);
	cell.note(428,1);
	cell.data[2]|=15;
	cell.data[3]=3;
	auto render=[&]() {
		bool audible=false;
		for (int i=0;i<16;++i) {
			audible|=output.audible();
			transport.update(e,23*i);
		}
		return audible;
	};
	CHECK(e.action(Play) && transport.start(e));
	CHECK(render() && e.speed==3 && e.row>0);
	transport.stop();
	CHECK(e.action(Stop));
	// Unsaved pattern edits must be heard after a restart.
	cell.note(0,0);
	CHECK(e.action(PlayBlock) && transport.start(e));
	CHECK(!render() && e.row>0);
	transport.stop();
	CHECK(e.action(Stop));
	CHECK(e.navigate(SamplePage));
	CHECK(transport.audition(e,false));
	CHECK(output.audible());
	transport.stop();
	return 0;
}

static int importedPlayback()
{
	AudioDriver_NULL output;
	CompactTracker e;
	e.imported.reset(new XModule);
	auto &m=*e.imported;
	m.createEmptySong(true,true,12);
	m.header.patnum=1;
	m.header.speed=e.bpm;
	m.header.tempo=e.speed;
	auto &pattern=m.phead[0];
	pattern.channum=12;
	pattern.rows=24;
	pattern.effnum=2;
	pattern.patternData=new mp_ubyte[12*24*6]();
	pattern.patternData[11*6]=49;
	for (auto mode:{CompactTracker::Standard,CompactTracker::Classic,CompactTracker::Octamed}) {
		e.layout=mode;
		CHECK(e.action(SetRow,23) && e.action(CursorDown) && e.row==0);
		CHECK(!e.action(DeleteCell) && !e.action(ToggleEntry) && !e.navigate(SamplePage));
		CHECK(!e.allows(Save) && !e.dirty);
		char text[81];
		e.format(0,text,5);
		CHECK(std::strstr(text,"C-4"));
	}
	CompactPlayback transport(&output);
	CHECK(e.action(ContinueSong) && transport.start(e));
	for (int i=0;i<16;++i) output.advance();
	transport.update(e,368);
	CHECK(e.row>0 && e.row<24);
	transport.stop();
	CHECK(e.action(Stop) && pattern.patternData[11*6]==49);
	return 0;
}

int main()
{
	CHECK(importedPlayback()==0);
	CHECK(samples()==0);
	CompactTracker tracker;
	for (auto mode:{CompactTracker::Standard,CompactTracker::Classic,CompactTracker::Octamed}) {
		Layout expected,actual;
		tracker.layout=mode;
		tracker.build(actual,"Test");
		if (mode==CompactTracker::Octamed) MEDPALScreen::build(expected,"Test",PlayPage);
		else buildTrackerLayout(expected,640,256,mode==CompactTracker::Classic,24);
		CHECK(actual.items.size()==expected.items.size() && actual.items.size()>60);
		for (unsigned j=0;j<actual.items.size();++j) {
			auto &a=actual.items[j],&b=expected.items[j];
			CHECK(a.id==b.id && a.kind==b.kind && a.x==b.x && a.y==b.y);
			CHECK(a.width==b.width && a.height==b.height && a.style==b.style);
			CHECK(a.text==b.text || (a.text && b.text && !std::strcmp(a.text,b.text)));
		}
	}
	tracker.layout=CompactTracker::Standard;
	int input=0;
	CHECK(tracker.command(MAINMENU_PLAY_SONG,input)==Play);
	CHECK(tracker.command(MAINMENU_PLAY_PATTERN,input)==PlayBlock);
	CHECK(tracker.command(BUTTON_JAMMENU_NEXTINSTRUMENT,input)==NextInstrument);
	CHECK(tracker.command(LISTBOX_INSTRUMENTS,input)==SetInstrument && input==1);
	for (int n=0;n<36;n++) CHECK(CompactMOD::pitch(CompactMOD::period(n))==n);
	for (int channels=4;channels<=8;channels++) {
		CHECK(sharedPlayback(channels)==0);
		CHECK(mixerAndBlocks(channels)==0);
		CHECK(ranges(channels)==0);
		CHECK(transpose(channels)==0);
		CompactTracker e;
		std::vector<unsigned char> data(1084+channels*256*2+8);
		data[950]=2;
		data[953]=1;
		std::memcpy(&data[1080],"4CHN",4);
		data[1080]='0'+channels;
		data[43]=4;
		data[45]=64;
		data[47]=2;
		data[49]=2;
		CHECK(!e.song.attach(data.data(),data.size()-1));
		data[49]=3;
		CHECK(!e.song.attach(data.data(),data.size()));
		data[49]=2;
		data[953]=128;
		CHECK(!e.song.attach(data.data(),data.size()));
		data[953]=1;
		CHECK(e.song.attach(data.data(),data.size()));
		CHECK(e.song.channels==channels && e.song.sample(1).data==data.data()+data.size()-8);
		CHECK(e.supports(MAINMENU_CONFIG) && e.supports(LISTBOX_ORDERLIST));
		CHECK(!e.supports(BUTTON_MIDI_PAGE));
		CHECK(e.navigate(FilePage));
		CHECK(e.palPage() && e.supports(SelectEntry) && !e.supports(FormatXM));
		CHECK(e.navigate(InstrumentPage));
		CHECK(e.supports(SampleLevel) && !e.supports(MEDHybrid));
		CHECK(!e.changeLoop("1","4") && !e.changeLoop("4","6"));
		CHECK(e.changeLoop("2","6") && data[47]==1 && data[49]==3);
		CHECK(e.changeLoop("4","4"));
		CHECK(e.action(LevelDown) && data[45]==63 && e.song.sample(1).volume==63);
		CHECK(e.action(SampleLevel,64) && !e.action(SampleLevel,65));
		e.renameInstrument("12345678901234567890123");
		char name[23];
		auto view=e.instrumentView(name);
		CHECK(std::strlen(view.name)==22 && view.details.length==8 && view.details.level==64);
		CHECK(view.details.start==4 && view.details.repeat==4 && data[42]==0);
		CHECK(e.navigate(PlayPage));
		CHECK(e.action(NextOrder) && e.order==1);
		CHECK(e.action(CursorUp) && e.row==63);
		CHECK(!e.point(channels,63) && !e.point(1,64));
		CHECK(!e.action(DeleteOrder) && !e.action(DecBlock));
		CHECK(e.song.orders()==2 && e.song.block(1)==1);
		CHECK(e.action(DuplicateOrder) && e.song.orders()==3);
		CHECK(e.action(DeleteOrder) && e.song.orders()==2);
		e.dirty=false;
		e.layout=CompactTracker::Octamed;
		CHECK(e.command(OrderAbove,input)==SetOrder && input==0);
		CHECK(e.point(channels-1,63));
		CHECK(e.channel==channels-1 && e.row==63);
		auto cell=e.song.cell(1,63,channels-1);
		CHECK(cell.data==data.data()+data.size()-12);
		cell.data[2]=12;
		cell.data[3]=32;
		e.input(0);
		CHECK(!e.dirty && cell.period()==0);
		e.action(ToggleEntry);
		e.action(PrevInstrument);
		e.input(0);
		CHECK(e.dirty && cell.instrument()==31 && cell.period()==856);
		CHECK(cell.effect()==12 && cell.param()==32 && e.row==0);
		char line[81];
		e.format(63,line);
		CHECK(!std::memcmp(line+4+9*e.channel,"C-1 VC20",8));
		e.action(PlayBlock);
		CHECK(e.loop && e.playing && !e.action(DeleteCell));
		e.action(Play);
		CHECK(e.order==0 && e.row==0 && !e.loop);
		e.action(Stop);
		CHECK(!e.playing);
		e.action(Mute0);
		CHECK(e.muted==1);
		CHECK(e.action(Mute7)==(channels==8));
	}
}
