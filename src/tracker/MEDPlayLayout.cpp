#include "MEDPlayLayout.h"
#include "TrackerUI.h"
#include <cstdio>
#include <cstring>

using namespace TrackerActions;

void buildMEDPlayLayout(TrackerUI &ui)
{
	using U=TrackerUI;
	static const U::Range tempo={1,240,125},ticks={1,32,6};
	auto key=[&](Action action,int x,int y,int w,int h,const char *label,unsigned style) {
		ui.create({U::Button,action,x,y,w,h,label,style});
	};

	// v4 PLAY. Panel rectangles include the frame, child positions are
	// absolute. The centre order stays fixed even at either end of a song.
	ui.create({U::Panel,PlayPanel,8,17,452,47,"",U::InsetFrame});
	ui.create({U::Panel,SequencePanel,12,19,36,43,"",U::RaisedFrame});
	for (int i=0;i<5;++i)
		key(Action(OrderAbove2+i),14,21+8*i,32,8,"",U::Flat|U::AlignRight|(i==2?U::Selected:0));
	ui.endPanel();
	key(FirstOrder,48,19,20,11,"",U::First);
	key(PrevOrder,48,30,20,10,"",U::Up);
	ui.create({U::Divider,0,48,40,20,1,"",0});
	key(NextOrder,48,41,20,10,"",U::Down);
	key(LastOrder,48,51,20,11,"",U::Last);
	key(IncBlock,68,19,18,10,"+",0);
	key(DecBlock,86,19,18,10,"-",0);
	key(InsertOrder,68,29,36,11,"INS",U::Compact);
	key(DeleteOrder,68,40,36,11,"DEL",U::Compact);
	key(InsertAdvance,68,51,36,11,"INSv",U::Compact);
	ui.create({U::Slider,SetBPM,104,18,190,15,"Tempo in BPM or MED speed units",0,&tempo});
	key(Slower,294,18,18,15,"",U::Left);
	key(Faster,312,18,18,15,"",U::Right);
	ui.create({U::Slider,SetTicks,330,18,92,15,"Lines per beat in MED BPM mode, otherwise ticks per line",0,&ticks});
	key(FewerTicks,422,18,18,15,"",U::Left);
	key(MoreTicks,440,18,18,15,"",U::Right);
	ui.create({U::Label,0,105,33,27,11,"VOL",U::Compact});
	key(Hex,132,33,30,11,"HEX",U::Compact);
	key(Decimal,162,33,30,11,"DEC",U::Compact);
	key(SampleFilter,192,33,51,11,"FILTER",U::Compact);
	key(History,243,33,26,11,"E1",U::Compact);
	key(Meters,269,33,26,11,"E2",U::Compact);
	key(Trace,295,33,26,11,"E3",U::Compact);
	key(ToggleSTSlides,321,33,30,11,"STS",U::Compact);
	key(ToggleTempoMode,357,33,36,11,"BPM",U::Compact);
	ui.create({U::Panel,TempoPanel,393,33,65,11,"",U::RaisedFrame});
	ui.create({U::Label,TempoValue,398,35,24,8,"",0});
	ui.create({U::Label,0,426,35,8,8,"/",0});
	ui.create({U::Label,LengthValue,437,35,16,8,"",0});
	ui.endPanel();
	ui.create({U::Label,0,105,44,50,9,"CH.MODE:",U::Caption});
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

void updateMEDPlayLayout(TrackerUIUpdates &ui,const MEDPlayOptions &options,
                         const MEDPlayView &v,const MEDPlayView *old)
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
	if (!old || v.orderCount!=old->orderCount || v.order!=old->order ||
	    std::memcmp(v.orders,old->orders,sizeof(v.orders))) {
		for (int i=0;i<5;++i) {
			const int pos=v.order+i-2;
			buf[0]=0;
			if (pos>=0 && pos<v.orderCount) std::snprintf(buf,sizeof(buf),"%02d",v.orders[pos]);
			ui.setButtonText(OrderAbove2+i,buf);
		}
	}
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
	if (!old)
		for (int i=0;i<4;++i) ui.select(History+i,options.effects[i]);
}

// The full-size editor keeps the normal tracker grid, scopes and tabs below
// the 118-pixel control area. Backends receive absolute gadget rectangles.
void buildMEDEditorLayout(TrackerUI &ui,int width,const char *title)
{
	using U=TrackerUI;
	ui.create({U::Panel,EditorPanel,0,0,width,118,"",U::RaisedFrame});
	ui.create({U::Label,EditorTempo,6,4,236,9,"",0});
	ui.create({U::Label,EditorTitle,245,4,190,9,title,0});
	ui.create({U::Button,Settings,542,0,98,13,"CONFIG",U::Compact});
	buildMEDPlayLayout(ui);
	auto key=[&](Action action,int x,int y,int w,int h,const char *label,unsigned style=U::Compact) {
		ui.create({U::Button,action,x,y,w,h,label,style});
	};
	for (int i=0;i<15;++i) {
		auto page=medPageKey(i);
		if (page.id==NotationPage) { page.id=EditorHelp; page.text="HELP"; }
		ui.create(page);
	}
	ui.create({U::Label,OrderValue,6,67,74,8,"",0});
	ui.create({U::Label,BlockValue,90,67,62,8,"",0});
	key(CycleOctave,155,65,22,11,"12");
	key(ToggleEntry,177,65,14,11,"E");
	key(AutoSpace,191,65,22,11,"SP");
	key(ToggleChord,213,65,35,11,"CHRD");
	for (int i=0;i<16;++i) ui.create(medMuteKey(i));
	ui.create({U::Label,InstrumentValue,306,67,250,8,"",0});
	key(PrevInstrument,561,65,13,11,"",U::Left);
	key(NextInstrument,574,65,13,11,"",U::Right);
	key(PrevBlock,588,65,24,11,"-",U::Compact);
	key(NextBlock,612,65,24,11,"+",U::Compact);
	key(Open,4,84,66,14,"LOAD");
	key(Save,70,84,66,14,"SAVE");
	key(Quick,136,84,98,14,"PLAY MODE");
	key(Advanced,234,84,98,14,"ADV. EDIT");
	key(Optimize,332,84,98,14,"OPTIMIZE");
	key(About,430,84,98,14,"ABOUT");
	key(Instruments,528,84,108,14,"INSTRUMENTS");
	ui.create({U::Label,SongTitleValue,6,103,360,8,"",0});
	ui.endPanel();
}

TrackerUI::Item medPageKey(int i)
{
	static const struct { Action action; const char *text; } pages[]={
		{FilePage,"FILES"},{MiscPage,"MISC"},{PatternPage,"===="},
		{PlayPage,"PLAY"},{VolumePage,"VOL"},{NotationPage,"NOTES"},
		{InstrumentPage,"INSTR"},{MidiSettings,"MIDI"},{LiveSynthPage,"SYNTH"},
		{BlockPage,"BLOCK"},{TransposePage,"TRANS"},{Samples,"SMPED"},
		{EditPage,"EDIT"},{RangePage,"RANGE"},{SampleList,"SLIST"}
	};
	return {TrackerUI::Button,pages[i].action,462+58*(i%3),15+10*(i/3),58,10,pages[i].text,TrackerUI::Compact};
}

TrackerUI::Item medMuteKey(int i)
{
	return {TrackerUI::Button,Mute0+i,248+7*(i%8),64+6*(i/8),7,6,"",0};
}
