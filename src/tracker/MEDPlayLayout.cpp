#include "MEDPlayLayout.h"
#include "TrackerUI.h"
#include "ClassicGrid.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace TrackerActions;

void buildMEDPlayLayout(TrackerUI &ui)
{
	using U=TrackerUI;
	static const U::Range tempo={1,240,125},ticks={1,32,6};
	auto key=[&](Action action,int x,int y,int w,int h,const char *label,unsigned style) {
		ui.create({U::Button,action,x,y,w,h,label,style|U::ClassicBevel});
	};

	// v4 PLAY. Panel rectangles include the frame, child positions are
	// absolute. The centre order stays fixed even at either end of a song.
	ui.create({U::Panel,PlayPanel,8,17,452,47,"",U::InsetFrame|U::ClassicBevel});
	ui.create({U::Panel,SequencePanel,12,19,36,43,"",U::RaisedFrame|U::ClassicBevel});
	for (int i=0;i<5;++i)
		key(Action(OrderAbove2+i),14,21+8*i,32,8,"",U::Flat|U::ClassicDigits|U::AlignRight|(i==2?U::Selected:0));
	ui.endPanel();
	key(FirstOrder,48,19,20,11,"",U::First);
	key(PrevOrder,48,30,20,10,"",U::Up);
	ui.create({U::Divider,0,48,40,20,1,"",U::ClassicBevel});
	key(NextOrder,48,41,20,10,"",U::Down);
	key(LastOrder,48,51,20,11,"",U::Last);
	key(IncBlock,68,19,18,10,"+",0);
	key(DecBlock,86,19,18,10,"-",0);
	key(InsertOrder,68,29,36,11,"INS",U::Compact|U::ClassicCaption);
	key(DeleteOrder,68,40,36,11,"DEL",U::Compact|U::ClassicCaption);
	key(InsertAdvance,68,51,36,11,"INSv",U::Compact|U::ClassicCaption);
	ui.create({U::Slider,SetBPM,104,18,190,15,"Tempo in BPM or MED speed units",U::ClassicBevel,&tempo});
	key(Slower,294,18,18,15,"",U::Left);
	key(Faster,312,18,18,15,"",U::Right);
	ui.create({U::Slider,SetTicks,330,18,92,15,"Lines per beat in MED BPM mode, otherwise ticks per line",U::ClassicBevel,&ticks});
	key(FewerTicks,422,18,18,15,"",U::Left);
	key(MoreTicks,440,18,18,15,"",U::Right);
	ui.create({U::Label,0,105,33,27,11,"VOL",U::Compact|U::ClassicCaption});
	key(Hex,132,33,30,11,"HEX",U::Compact);
	key(Decimal,162,33,30,11,"DEC",U::Compact);
	key(SampleFilter,192,33,51,11,"FILTER",U::Compact);
	key(History,243,33,26,11,"E1",U::Compact);
	key(Meters,269,33,26,11,"E2",U::Compact);
	key(Trace,295,33,26,11,"E3",U::Compact);
	key(ToggleSTSlides,321,33,30,11,"STS",U::Compact);
	key(ToggleTempoMode,357,33,36,11,"BPM",U::Compact|U::AlignTop);
	ui.create({U::Panel,TempoPanel,393,33,65,11,"",U::RaisedFrame|U::ClassicBevel});
	ui.create({U::Label,TempoValue,398,35,24,8,"",U::ClassicDigits});
	ui.create({U::Label,0,426,35,8,8,"/",U::ClassicDigits});
	ui.create({U::Label,LengthValue,437,35,16,8,"",U::ClassicDigits});
	ui.endPanel();
	ui.create({U::Label,0,105,44,50,9,"CH.MODE:",U::Caption|U::ClassicCaption});
	key(SplitHQ,155,44,26,9,"HQ",0);
	static const char *const modes[]={"4","5","6","7","8"};
	for (int i=0;i<5;++i) key(Action(Channels4+i),106+15*i,53,15,9,modes[i],0);
	key(Stop,183,44,48,18,"STOP",U::Bold);
	key(Play,231,44,113,9,"PLAY SONG",U::Compact);
	key(ContinueSong,344,44,114,9,"CONT. SONG",U::Compact);
	key(PlayBlock,231,53,95,9,"PLAY BLOCK",U::Compact);
	key(FromRow,326,53,18,9,"D",0);
	key(ContinueBlock,344,53,114,9,"CONT. BLOCK",U::Compact);
	ui.endPanel();
}

Action MEDPlayOptions::resolve(Action action,int &input,const MEDPlayView &view)
{
	if (action>=History && action<=FromRow) {
		bool &enabled=effects[action-History];
		enabled=!enabled;
		return None;
	}
	if (action>=OrderAbove2 && action<=OrderBelow2) {
		input=view.order+int(action)-int(OrderCenter);
		return input>=0 && input<=view.orderCount ? SetOrder : None;
	}
	if (action==PlayBlock && effects[FromRow-History]) return ContinueBlock;
	return action;
}

void MEDPlayDialog::build(TrackerUI &ui)
{
	using U=TrackerUI;
	static const U::Range rate={1,240,125},length={1,32,6};
	int y=19;
	auto row=[&]() { ui.create({U::Panel,None,8,y,292,16,"",0}); };
	auto end=[&]() { ui.endPanel(); y+=18; };
	auto key=[&](Action a,int x,int w,const char *label) { ui.create({U::Button,a,x,y,w,16,label,0}); };
	row();
	ui.create({U::Label,TempoPanel,8,y,292,16,"",0});
	end();
	for (int i=0;i<2;++i) {
		row();
		if (i) ui.create({U::Label,None,8,y,52,16,"Length",0});
		else key(ToggleTempoMode,8,52,"BPM");
		key(i?FewerTicks:Slower,61,24,"-");
		ui.create({U::Slider,i?SetTicks:SetBPM,86,y,149,16,i?"Length":"Tempo",0,i?&length:&rate});
		key(i?MoreTicks:Faster,236,24,"+");
		ui.create({U::Label,i?LengthValue:TempoValue,262,y,38,16,"",0});
		end();
	}
	row();
	ui.create({U::Label,None,8,y,74,16,"CH.MODE",0});
	static const char *const modes[]={"4","5","6","7","8"};
	for (int i=0;i<5;++i) key(Action(Channels4+i),83+34*i,33,modes[i]);
	key(SplitHQ,253,47,"HQ");
	end();
	row();
	key(Hex,8,65,"HEX");
	key(Decimal,74,65,"DEC");
	key(SampleFilter,140,94,"Filter");
	key(ToggleSTSlides,235,65,"STS");
	end();
	row();
	key(Play,8,145,"Play song");
	key(ContinueSong,154,146,"Cont. song");
	end();
	row();
	key(PlayBlock,8,106,"Play block");
	key(ContinueBlock,115,113,"Cont. block");
	key(Stop,229,71,"Stop");
	end();
}

Action MEDPlayDialog::command(Action key,bool shift)
{
	if (key>=Play && key<=ContinueBlock) return recordTransport(key,shift);
	if (key==SampleFilter) return shift ? WriteFilter : SampleFilter;
	return None;
}

static void updatePlaySettings(TrackerUIUpdates &ui,const MEDPlayView &v,const MEDPlayView *old)
{
	if (!old || v.playing!=old->playing || v.patternPlay!=old->patternPlay) {
		ui.select(Play,v.playing && !v.patternPlay);
		ui.select(PlayBlock,v.playing && v.patternPlay);
	}
	if (!old || v.filter!=old->filter) ui.select(SampleFilter,v.filter);
	if (!old || v.stSlides!=old->stSlides) ui.select(ToggleSTSlides,v.stSlides);
	if (!old || v.decimal!=old->decimal) {
		ui.select(Hex,!v.decimal);
		ui.select(Decimal,v.decimal);
	}
	char buf[16];
	if (!old || v.spd!=old->spd) ui.setButtonText(ToggleTempoMode,v.spd?"SPD":"BPM");
	if (!old || v.bpm!=old->bpm) {
		std::snprintf(buf,sizeof(buf),"%03d",v.bpm);
		ui.setLabel(TempoValue,buf);
		ui.setValue(SetBPM,v.bpm,v.bpm>240?624:240);
	}
	if (!old || v.spd!=old->spd || v.ticks!=old->ticks) {
		std::snprintf(buf,sizeof(buf),v.spd?"%02X":"%02d",v.ticks);
		ui.setLabel(LengthValue,buf);
		ui.setValue(SetTicks,v.ticks,32);
	}
	if (!old || v.soundMode!=old->soundMode)
		for (int i=0;i<5;++i) ui.select(Channels4+i,i+4==v.soundMode);
	if (!old || v.splitHQ!=old->splitHQ) ui.select(SplitHQ,v.splitHQ);
}

void MEDPlayDialog::update(TrackerUIUpdates &ui,const MEDPlayView &v,bool beatMode,bool external,bool invalid)
{
	updatePlaySettings(ui,v,nullptr);
	ui.setLabel(TempoPanel,invalid ? "SPD requires a rate of 1 to 240" :
	            external ? "External BPM / ticks per line" :
	            v.spd ? "MED speed / ticks per line (hex)" :
	            beatMode ? "MED BPM / lines per beat" : "BPM / ticks per line");
	for (auto key:{ToggleTempoMode,Slower,SetBPM,Faster}) ui.setEnabled(key,!external);
	for (int i=Channels4;i<=SplitHQ;++i) ui.setEnabled(i,!v.playing);
}

void updateMEDPlayLayout(TrackerUIUpdates &ui,const MEDPlayOptions &options,
                         const MEDPlayView &v,const MEDPlayView *old)
{
	updatePlaySettings(ui,v,old);
	char buf[16];
	if (!old || v.orderCount!=old->orderCount || v.order!=old->order ||
	    std::memcmp(v.orders,old->orders,sizeof(v.orders))) {
		for (int i=0;i<5;++i) {
			const int pos=v.order+i-2;
			buf[0]=0;
			if (pos>=0 && pos<v.orderCount) std::snprintf(buf,sizeof(buf),"%02d",v.orders[pos]);
			ui.setButtonText(OrderAbove2+i,buf);
		}
	}
	if (!old)
		for (int i=0;i<4;++i) ui.select(History+i,options.effects[i]);
}

TrackerUI::Item MEDPALScreen::region(int index)
{
	using U=TrackerUI;
	static const U::Item parts[]={
		{U::Panel,EditorPanel,0,0,640,13,"",0},medToolbarPanel(),
		{U::Pattern,GridSelect,0,ClassicGrid::Top,ClassicGrid::Width,ClassicGrid::Height,"",0},
		{U::Panel,StatusPanel,0,197,640,11,"",0},
		{U::Scopes,Spectrum,0,208,640,48,"",0}
	};
	return parts[index];
}

TrackerUI::Item MEDPALScreen::header(int index,const char *title)
{
	using U=TrackerUI;
	const U::Item fields[]={
		{U::Label,TimerTitle,0,0,50,13,"TIMER",U::Accent},
		{U::Label,TimerValue,50,0,48,12,"00:00",U::RaisedFrame},
		{U::Divider,None,50,12,48,1,"",U::Accent},
		{U::Label,EditorTitle,98,0,444,13,title,U::Accent|U::CenterText},
		{U::Button,Settings,542,0,98,13,"CONFIG",0}
	};
	return fields[index];
}

TrackerUI::Item MEDPALScreen::footer(int index)
{
	using U=TrackerUI;
	static const U::Item fields[]={
		{U::Label,MemoryValue,0,197,176,11,"",U::RaisedFrame},
		{U::Label,StatusText,176,197,228,11,"",U::Accent},
		{U::Label,SongTitleValue,404,197,202,11,"",U::Accent},
		{U::Label,ModeText,606,197,34,11,"NRM",0}
	};
	return fields[index];
}

void buildMEDToolbarLayout(TrackerUI &ui,Action page)
{
	ui.create(medToolbarPanel());
	if (page==PlayPage) buildMEDPlayLayout(ui);
	else buildMEDPageLayout(ui,page);
	buildMEDStatusLayout(ui);
	for (int i=0;i<15;++i) ui.create(medPageKey(i));
	ui.endPanel();
}

void MEDPALScreen::build(TrackerUI &ui,const char *title,Action page,Action lower)
{
	ui.create(region(Head));
	for (int i=0;i<5;++i) ui.create(header(i,title));
	ui.endPanel();
	buildMEDToolbarLayout(ui,page);
	const auto body=region(Body);
	if (page==FilePage) buildMEDBrowserLayout(ui,body.x,body.y,body.width,body.height);
	else if (lower==SamplePage) buildMEDSampleLayout(ui);
	else ui.create(body);
	buildFooter(ui);
}

void MEDPALScreen::buildFooter(TrackerUI &ui)
{
	ui.create(region(Info));
	for (int i=0;i<4;++i) ui.create(footer(i));
	ui.endPanel();
	ui.create(region(Meters));
}

// Extra MilkyTracker shortcuts share the toolbar's slot. Switching tools
// must never shift the lower editor or change its pointer coordinates.
void buildMEDEditorLayout(TrackerUI &ui,int width,const char *title)
{
	using U=TrackerUI;
	const auto toolbar=MEDPALScreen::region(MEDPALScreen::Toolbar);
	ui.create({U::Panel,EditorPanel,0,0,width,toolbar.y+toolbar.height,"",0});
	ui.create({U::Label,EditorTempo,6,4,236,9,"",0});
	ui.create({U::Label,EditorTitle,245,4,190,9,title,0});
	ui.create({U::Button,EditorTools,462,0,80,13,"TOOLS",U::Compact});
	ui.create({U::Button,Settings,542,0,98,13,"CONFIG",U::Compact});
	buildMEDToolbarLayout(ui,PlayPage);
	ui.create({U::Panel,EditorToolsPanel,toolbar.x,toolbar.y,toolbar.width,toolbar.height,"",
	           U::RaisedFrame|U::ClassicBevel|U::Hidden});
	auto key=[&](Action action,int x,int y,int w,int h,const char *label,unsigned style=U::Compact) {
		ui.create({U::Button,action,x,y,w,h,label,style});
	};
	key(Open,4,17,66,18,"LOAD");
	key(Save,70,17,66,18,"SAVE");
	key(Quick,136,17,98,18,"PLAY MODE");
	key(Advanced,234,17,98,18,"ADV. EDIT");
	key(Optimize,332,17,98,18,"OPTIMIZE");
	key(About,430,17,98,18,"ABOUT");
	key(Instruments,528,17,108,18,"INSTRUMENTS");
	key(PrevBlock,410,40,78,16,"PREV BLOCK");
	key(NextBlock,488,40,78,16,"NEXT BLOCK");
	key(EditorHelp,566,40,70,16,"HELP");
	ui.create({U::Label,SongTitleValue,6,44,400,8,"",0});
	ui.endPanel();
	ui.endPanel();
}

void showMEDEditorTools(TrackerUIUpdates &ui,bool tools)
{
	ui.setVisible(ToolbarPanel,!tools);
	ui.setVisible(EditorToolsPanel,tools);
	ui.select(EditorTools,tools);
	ui.setButtonText(EditorTools,tools ? "BACK" : "TOOLS");
}

TrackerUI::Item medToolbarPanel()
{
	using U=TrackerUI;
	return {U::Panel,ToolbarPanel,0,13,640,64,"",U::RaisedFrame|U::ClassicBevel};
}

TrackerUI::Item medPageKey(int i)
{
	static const struct { Action action; const char *text; } pages[]={
		{FilePage,"FILES"},{MiscPage,"MISC"},{PatternPage,"===="},
		{PlayPage,"PLAY"},{VolumePage,"VOL"},{NotationPage,"NOTES"},
		{InstrumentPage,"INSTR"},{MidiSettings,"MIDI"},{LiveSynthPage,"SYNTH"},
		{BlockPage,"BLOCK"},{TransposePage,"TRANS"},{SamplePage,"SMPED"},
		{EditPage,"EDIT"},{RangePage,"RANGE"},{SampleList,"SLIST"}
	};
	return {TrackerUI::Button,pages[i].action,462+58*(i%3),15+10*(i/3),58,10,pages[i].text,
	        TrackerUI::ClassicBevel|(pages[i].action==NotationPage ? TrackerUI::MusicIcon : 0u)};
}

TrackerUI::Item medMuteKey(int i)
{
	return {TrackerUI::Button,Mute0+i,248+7*(i%8),64+6*(i/8),7,6,"",TrackerUI::ClassicBevel};
}

// The two sides of each counter have independent origins in the v4
// refresh routine (hunk 11 + $dee). A monospaced slash would shift them.
void buildMEDStatusLayout(TrackerUI &ui)
{
	using U=TrackerUI;
	ui.create({U::Panel,StatusPanel,2,64,636,12,"",U::Flat|U::ClassicBevel});
	auto frame=[&](Action id,int x,int w) {
		ui.create({U::Panel,id,x,65,w,11,"",U::RaisedFrame|U::ClassicBevel});
	};
	frame(PositionFrame,3,84);
	ui.create({U::Label,OrderValue,6,67,32,8,"",U::ClassicDigits});
	ui.create({U::Label,None,40,67,8,8,"/",U::ClassicDigits});
	ui.create({U::Label,OrderCountValue,50,67,32,8,"",U::ClassicDigits});
	ui.endPanel();
	frame(BlockFrame,87,68);
	ui.create({U::Label,BlockValue,90,67,24,8,"",U::ClassicDigits});
	ui.create({U::Label,None,116,67,8,8,"/",U::ClassicDigits});
	ui.create({U::Label,BlockCountValue,126,67,24,8,"",U::ClassicDigits});
	ui.endPanel();
	ui.create({U::Button,CycleOctave,155,65,22,11,"12",U::ClassicBevel|U::ClassicDigits});
	ui.create({U::Button,ToggleEntry,177,65,14,11,"E",U::ClassicBevel});
	ui.create({U::Button,AutoSpace,191,65,22,11,"SP",U::ClassicBevel});
	ui.create({U::Button,ToggleChord,213,65,35,11,"CHRD",U::Caption|U::ClassicBevel});
	for (int i=0;i<16;++i) ui.create(medMuteKey(i));
	frame(InstrumentFrame,304,20);
	ui.create({U::Label,InstrumentValue,306,66,16,9,"",U::ClassicDigits});
	ui.endPanel();
	frame(NameFrame,324,237);
	ui.create({U::Label,InstrumentNameValue,326,66,233,9,"",U::ClassicDigits});
	ui.endPanel();
	ui.create({U::Button,PrevInstrument,561,65,13,11,"",U::Left|U::ClassicBevel});
	ui.create({U::Button,NextInstrument,574,65,13,11,"",U::Right|U::ClassicBevel});
	frame(SongFrame,587,49);
	ui.create({U::Label,SongNumberValue,589,66,45,9,"",U::ClassicDigits|U::CenterText});
	ui.endPanel();
	ui.endPanel();
}

void updateMEDStatusLayout(TrackerUIUpdates &ui,const MEDStatusView &v,const MEDStatusView *old)
{
	char buf[24];
	auto number=[&](Action id,int value,const char *format) {
		std::snprintf(buf,sizeof(buf),format,value);
		ui.setLabel(id,buf);
	};
	if (!old || v.order!=old->order) number(OrderValue,v.order+1,"%04d");
	if (!old || v.orderCount!=old->orderCount) number(OrderCountValue,v.orderCount,"%04d");
	if (!old || v.block!=old->block) number(BlockValue,v.block,"%03d");
	if (!old || v.blockCount!=old->blockCount) number(BlockCountValue,v.blockCount ? v.blockCount-1 : 0,"%03d");
	if (!old || v.ins!=old->ins) {
		buf[0]=instrumentDigit(v.ins>>5);
		buf[1]=instrumentDigit(v.ins);
		buf[2]=0;
		ui.setLabel(InstrumentValue,buf);
	}
	if (!old || std::strcmp(v.instrument,old->instrument)) ui.setLabel(InstrumentNameValue,v.instrument);
	if (!old || v.octave!=old->octave) {
		std::snprintf(buf,sizeof(buf),"%d%c",v.octave,instrumentDigit(v.octave+1));
		ui.setButtonText(CycleOctave,buf);
	}
	if (!old || v.entry!=old->entry) ui.select(ToggleEntry,v.entry);
	if (!old || v.step!=old->step) ui.select(AutoSpace,v.step!=0);
	if (!old || v.chord!=old->chord) ui.select(ToggleChord,v.chord);
	if (!old || v.songNumber!=old->songNumber || v.songCount!=old->songCount) {
		std::snprintf(buf,sizeof(buf),"%02u/%02u",v.songNumber,v.songCount);
		ui.setLabel(SongNumberValue,buf);
	}
}
