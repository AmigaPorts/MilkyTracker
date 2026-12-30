#include "TrackerUI.h"
#include "TrackerPiano.h"
#include "SIPButtons.h"
#include "MEDShortcuts.h"
#include "TrackerActions.h"
#include "ControlIDs.h"
#include <algorithm>

// Use the physical keyboard's note map and MED commands for the
// expanded input panel. The separate compact keypad always enters hex.
namespace {
unsigned typingRawKey(int id)
{
	if (id>=INPUT_BUTTON_A && id<=INPUT_BUTTON_Z)
		return TrackerActions::MEDKeys::letters[id-INPUT_BUTTON_A];
	if (id>=INPUT_BUTTON_0 && id<=INPUT_BUTTON_9)
		return id==INPUT_BUTTON_0 ? 10 : id-INPUT_BUTTON_0;
	switch (id) {
	case INPUT_BUTTON_WTF: return 0;
	case INPUT_BUTTON_SPACE: return 0x40;
	case INPUT_BUTTON_BACK: return 0x41;
	case INPUT_BUTTON_TAB: return 0x42;
	case INPUT_BUTTON_ENTER: return 0x44;
	case INPUT_BUTTON_DEL: return 0x46;
	default: return 0xff;
	}
}
}

int TrackerInputKeys::noteOffset(int id)
{
	return TrackerActions::MEDKeys::noteOffset(typingRawKey(id));
}

TrackerActions::Action TrackerActions::typingAction(int control,bool med,bool shift,bool caps,int octave,int &input)
{
	const unsigned raw=typingRawKey(control);
	if (med) {
		const Action shortcut=MEDKeys::lookup(raw,(shift?1:0)|(caps?4:0),false);
		if (shortcut!=None) return shortcut;
	}
	switch (control) {
	case INPUT_BUTTON_SPACE: return shift ? PlayRow : ToggleEntry;
	case INPUT_BUTTON_TAB: return shift ? CursorLeft : CursorRight;
	case INPUT_BUTTON_ENTER: return shift ? ContinueSong : Play;
	case INPUT_BUTTON_WTF: return NoteOff;
	case INPUT_BUTTON_BACK: return EraseNote;
	case INPUT_BUTTON_DEL: return DeleteCell;
	}
	const int offset=MEDKeys::noteOffset(raw);
	if (offset>=0) {
		input=MEDKeys::notePitch(octave,offset,false);
		return PreviewNote;
	}
	if (control>=INPUT_BUTTON_0 && control<=INPUT_BUTTON_F) {
		input=control-INPUT_BUTTON_0;
		return EnterHex;
	}
	return None;
}

TrackerActions::Action TrackerActions::editorAction(int control)
{
	switch (control) {
	case BUTTON_INSTRUMENT: return ToggleInstrument;
	case BUTTON_INSTRUMENTS_PLUS: return AddInstrument;
	case BUTTON_INSTRUMENTS_MINUS: return RemoveInstrument;
	case BUTTON_JAMMENU_NEXTORDERLIST: return NextOrder;
	case BUTTON_JAMMENU_PREVORDERLIST: return PrevOrder;
	case BUTTON_JAMMENU_NEXTINSTRUMENT: return NextInstrument;
	case BUTTON_JAMMENU_PREVINSTRUMENT: return PrevInstrument;
	case BUTTON_MENU_ITEM_ADDCHANNELS: return MoreChannels;
	case BUTTON_MENU_ITEM_SUBCHANNELS: return FewerChannels;
	case BUTTON_INSTRUMENTS_ROUNDROBIN: return ToggleRotation;
	case BUTTON_ORDERLIST_INSERT: return DuplicateOrder;
	case BUTTON_ORDERLIST_DELETE: return DeleteOrder;
	case BUTTON_ORDERLIST_SEQENTRY: return SeqOrder;
	case BUTTON_ORDERLIST_CLNENTRY: return CloneOrder;
	case BUTTON_ORDERLIST_NEXT: return IncBlock;
	case BUTTON_ORDERLIST_PREVIOUS: return DecBlock;
	case BUTTON_ORDERLIST_SONGLENGTH_PLUS: return Longer;
	case BUTTON_ORDERLIST_SONGLENGTH_MINUS: return Shorter;
	case BUTTON_ORDERLIST_REPEAT_PLUS: return IncRepeat;
	case BUTTON_ORDERLIST_REPEAT_MINUS: return DecRepeat;
	case BUTTON_BPM_PLUS: return Faster;
	case BUTTON_BPM_MINUS: return Slower;
	case BUTTON_SPEED_PLUS: return MoreTicks;
	case BUTTON_SPEED_MINUS: return FewerTicks;
	case BUTTON_OCTAVE_PLUS: return NextOctave;
	case BUTTON_OCTAVE_MINUS: return PrevOctave;
	case BUTTON_ADD_PLUS: return MoreStep;
	case BUTTON_ADD_MINUS: return LessStep;
	case BUTTON_PATTERN_PLUS: return NextBlock;
	case BUTTON_PATTERN_MINUS: return PrevBlock;
	case BUTTON_PATTERN_SIZE_PLUS: return MoreRows;
	case BUTTON_PATTERN_SIZE_MINUS: return FewerRows;
	case BUTTON_PATTERN_CHORD: return ToggleChord;
	case BUTTON_PATTERN_EXPAND: return Expand;
	case BUTTON_PATTERN_SHRINK: return Shrink;
	default: return None;
	}
}

TrackerActions::Action TrackerActions::playButtonAction(int control,bool shift)
{
	switch (control) {
	case MAINMENU_PLAY_SONG: return recordTransport(Play,shift);
	case MAINMENU_PLAY_PATTERN: return recordTransport(PlayBlock,shift);
	default: return None;
	}
}

TrackerSection trackerSectionFor(int control)
{
	switch (control) {
	case BUTTON_PATTERN_SCORE: return TrackerSection::Score;
	case BUTTON_SAMPLE_LIST: return TrackerSection::Library;
	case BUTTON_PATTERN_TOOLS: return TrackerSection::Block;
	case MAINMENU_ADVEDIT: return TrackerSection::Advanced;
	case MAINMENU_TRANSPOSE: return TrackerSection::Transpose;
	case MAINMENU_OPTIMIZE: return TrackerSection::Optimize;
	case BUTTON_MIDI_PAGE: return TrackerSection::Midi;
	case BUTTON_INSTRUMENT_MIDI: return TrackerSection::InstrumentMidi;
	case MAINMENU_CONFIG: return TrackerSection::Configuration;
	case MAINMENU_HELP: return TrackerSection::Help;
	case MAINMENU_INSEDIT: return TrackerSection::Instrument;
	case MAINMENU_SMPEDIT: return TrackerSection::Sample;
	default: return TrackerSection::None;
	}
}

// Toolbar actions are independent of toolkit event types. List selections
// and other controls with toolkit-specific values are handled after this.
TrackerActions::Action TrackerActions::standardCommand(int id,bool shift,int &input)
{
	const Action editor=editorAction(id);
	if (editor!=None) return editor;
	auto section=trackerSectionFor(id);
	if (section!=TrackerSection::None) {
		input=int(section);
		return OpenSection;
	}
	switch (id) {
	case BUTTON_APP_EXIT: return Quit;
	case BUTTON_ABOUT_ESTIMATESONGLENGTH: return EstimateTime;
	case BUTTON_ABOUT_FOLLOWSONG: return ToggleFollow;
	case BUTTON_ABOUT_WRAPCURSOR: return ToggleWrap;
	case MAINMENU_QUICKOPTIONS: return Quick;
	case MAINMENU_PLAY_SONG: case MAINMENU_PLAY_PATTERN: return playButtonAction(id,shift);
	case MAINMENU_PLAY_POSITION: return ContinueSong;
	case MAINMENU_STOP: return Stop;
	case MAINMENU_LOAD: case MAINMENU_DISKMENU: return Open;
	case MAINMENU_SAVE: case MAINMENU_SAVEAS: return Save;
	case MAINMENU_ABOUT: return About;
	case MAINMENU_EDIT: return ToggleEntry;
	case MAINMENU_ZAP: return ClearSong;
	case BUTTON_INSTRUMENTEDITOR_CLEAR: return ClearInstrument;
	case BUTTON_SAMPLE_LOAD: return LoadSample;
	case BUTTON_SAMPLE_SAVE: return SaveSample;
	case BUTTON_SAMPLE_EDIT_CLEAR: return ClearSample;
	case BUTTON_INSTRUMENTEDITOR_LOAD: return LoadInstrument;
	case BUTTON_INSTRUMENTEDITOR_SAVE: return SaveInstrument;

	default: return None;
	}
}

// Main editor layout. The compact and classic MilkyTracker settings apply
// equally to every backend. Glyphs are translated by the receiving toolkit.
namespace {
class EditorLayout
{
	using U=TrackerUI;
	TrackerUI &ui;
	const int width, height;
	const bool classic,small;
	int left, top;

	void panel(int id,int x,int y,int w,int h)
	{
		left=x;
		top=y;
		ui.create({U::Panel,id,x,y,w,h,"",0});
	}
	void key(int id,int x,int y,int w,int h,const char *label,unsigned style=0)
	{
		ui.create({U::Button,id,left+x,top+y,w,h,label,style});
	}
	void text(int id,int x,int y,int w,const char *value="",unsigned style=0)
	{
		ui.create({U::Label,id,left+x,top+y,w,8,value,style});
	}
	void pair(int plus,int minus,int x,int y,int w,int w2)
	{
		key(plus,x,y,w,11,"+");
		key(minus,x+w+1,y,w2,11,"-");
	}
	void title()
	{
		panel(CONTAINER_ABOUT,classic?114:0,0,classic?206:320,24);
		ui.create({U::List,LISTBOX_SONGTITLE,116,10,202,12,"",0});
		text(STATICTEXT_ABOUT_TIME,118-left,13,142);
		key(BUTTON_ABOUT_ESTIMATESONGLENGTH,268-left,12,48,9,"estimate",U::Tiny);
		ui.create({U::Peak,PEAKLEVEL_CONTROL,116,10,202,12,"",0});
		if (!classic) text(0,4,14,106,"patterns",U::Caption|U::Tiny);
		text(STATICTEXT_ABOUT_HEADING,116-left,3,56,"Song title:",U::Caption|U::Tiny);
		const unsigned tab=U::Flat|U::Toggle|U::Tiny;
		key(BUTTON_ABOUT_FOLLOWSONG,269-left,1,12,9,"F",tab);
		key(BUTTON_ABOUT_PROSPECTIVE,281-left,1,12,9,"P",tab|U::Selected);
		key(BUTTON_ABOUT_WRAPCURSOR,293-left,1,12,9,"W",tab);
		key(BUTTON_ABOUT_LIVESWITCH,305-left,1,12,9,"L",tab);
		key(BUTTON_ABOUT_SHOWPEAK,235-left,1,30,9,"Peak",tab|U::Caption);
		key(BUTTON_ABOUT_SHOWTIME,205-left,1,30,9,"Time",tab|U::Caption);
		key(BUTTON_ABOUT_SHOWTITLE,175-left,1,30,9,"Title",tab|U::Caption);
		ui.endPanel();
	}
	void orders()
	{
		panel(CONTAINER_ORDERLIST,0,small?160:(classic?0:24),114,64);
		key(BUTTON_ORDERLIST_EXTENT,56,2,19,10,"=",U::Flat|U::Caption);
		key(BUTTON_ORDERLIST_SEQENTRY,56,14,18,11,classic?"Seq":"Add",U::Tiny|U::Compact);
		key(BUTTON_ORDERLIST_CLNENTRY,56,26,18,11,classic?"Cln":"Dup",U::Tiny|U::Compact);
		key(BUTTON_ORDERLIST_INSERT,78,2,33,11,classic?"Ins.":"Add",classic?0:U::Tiny);
		pair(BUTTON_ORDERLIST_NEXT,BUTTON_ORDERLIST_PREVIOUS,78,14,16,16);
		key(BUTTON_ORDERLIST_DELETE,78,26,33,11,"Del",classic?0:U::Tiny);
		pair(BUTTON_ORDERLIST_SONGLENGTH_PLUS,BUTTON_ORDERLIST_SONGLENGTH_MINUS,78,38,16,16);
		pair(BUTTON_ORDERLIST_REPEAT_PLUS,BUTTON_ORDERLIST_REPEAT_MINUS,78,50,16,16);
		text(0,2,40,52,"Length",U::Caption);
		text(1,56,52,32,"Len.",U::Caption|U::Hidden);
		text(STATICTEXT_ORDERLIST_SONGLENGTH,58,40,20);
		text(2,2,52,52,"Repeat",U::Caption);
		text(STATICTEXT_ORDERLIST_REPEAT,58,52,20);
		ui.create({U::List,LISTBOX_ORDERLIST,2,top+2,51,36,"",0});
		ui.endPanel();
	}
	void speed()
	{
		panel(CONTAINER_SPEED,114,small?184:24,97,classic?40:64);
		unsigned label=U::Caption|(classic?0:U::Tiny);
		int y=classic?4:5;
		text(STATICTEXT_SPEED_BPM_DESC,2,y,27,classic?"BPM":" BPM",label);
		text(STATICTEXT_SPEED_BPM,29,4,26);
		unsigned hidden=classic?U::Hidden:0;
		int oct=classic?0:36;
		text(STATICTEXT_SPEED_OCTAVE_DESC,2,y+oct,34,classic?"Oct":" Oct",label|hidden);
		text(STATICTEXT_SPEED_OCTAVE,37,4+oct,18,"",hidden);
		text(STATICTEXT_SPEED_SPEED_DESC,2,y+12,34,classic?"Spd":" TPB",label);
		text(STATICTEXT_SPEED_SPEED,37,16,18);
		text(STATICTEXT_SPEED_PATTERNADD_DESC,2,y+24,34,classic?"Add":" Step",label);
		text(STATICTEXT_SPEED_PATTERNADD,37,28,18);
		text(STATICTEXT_SPEED_MAINVOL_DESC,2,y+24,60,classic?"Mainvol":" Mainvolume",label|U::Hidden);
		text(STATICTEXT_SPEED_MAINVOL,63,28,22,"xx",U::Hidden);
		pair(BUTTON_BPM_PLUS,BUTTON_BPM_MINUS,56,2,14,13);
		key(BUTTON_OCTAVE_PLUS,56,2+oct,14,11,"+",hidden);
		key(BUTTON_OCTAVE_MINUS,71,2+oct,13,11,"-",hidden);
		pair(BUTTON_SPEED_PLUS,BUTTON_SPEED_MINUS,56,14,14,13);
		pair(BUTTON_ADD_PLUS,BUTTON_ADD_MINUS,56,26,14,13);
		if (classic) key(BUTTON_SPEEDCONTAINERFLIP,85,1,10,37,"Flip",U::Flat|U::Caption|U::Vertical);
		ui.endPanel();
	}
	void pattern()
	{
		panel(CONTAINER_PATTERN,211,small?184:24,109,classic?40:64);
		const unsigned label=U::Caption|(classic?0:U::Tiny);
		const int y=classic?4:6;
		key(BUTTON_PATTERN_TOOLS,3,2,47,11,classic?"Patn.":"Pattern",U::Tiny);
		text(STATICTEXT_PATTERN_INDEX,52,4,20,"",classic?0:U::Highlight);
		text(0,2,y+12,40,classic?"Len.":" Rows",label);
		text(STATICTEXT_PATTERN_LENGTH,44,16,28);
		pair(BUTTON_PATTERN_PLUS,BUTTON_PATTERN_MINUS,72,2,16,17);
		pair(BUTTON_PATTERN_SIZE_PLUS,BUTTON_PATTERN_SIZE_MINUS,72,14,16,17);
		key(BUTTON_PATTERN_CHORD,3,26,29,11,"CHRD",U::Toggle|U::Tiny);
		key(BUTTON_PATTERN_SCORE,33,26,38,11,"Score",U::Tiny);
		key(BUTTON_PATTERN_EXPAND,72,26,16,11,"*");
		key(BUTTON_PATTERN_SHRINK,89,26,17,11,"/");
		ui.endPanel();
	}

	void transport()
	{
		const int dy=small?14:12, y=small?5:3, bottom=y+3*dy;
		panel(CONTAINER_MENU,0,small?160:(classic?64:88),320,small?64:(classic?54:26));
		const char *labels[]={"Zap","Load","Save","Disk Op.","Smp. Ed.","Ins. Ed.","Adv. Edit","Transpose",
		                      "About","Optimize","Options","Config","Play Sng","Pat","Stop"};
		// Hidden commands remain addressable by shortcuts in compact mode.
		for (int i=0;i<15;++i) {
			int id=BUTTON_MENU_ITEM_0+i;
			if (!classic && (id==MAINMENU_LOAD || id==MAINMENU_INSEDIT || id==MAINMENU_SMPEDIT ||
			    id==MAINMENU_CONFIG || i>=12)) continue;
			key(id,4+78*(i%4),y+dy*(i/4),i==13?37:(i==2||i==14?38:77),dy-1,labels[i],classic?0:U::Hidden);
		}
		unsigned hidden=classic?0:U::Hidden;
		key(MAINMENU_SAVEAS,199,y,38,dy-1,"As...",hidden);
		key(BUTTON_MENU_ITEM_ADDCHANNELS,238,bottom,37,dy-1,"Add",hidden);
		key(BUTTON_MENU_ITEM_SUBCHANNELS,276,bottom,39,dy-1,"Sub",hidden);
		key(MAINMENU_PLAY_POSITION,120,bottom,39,dy-1,"Pos",hidden);
		if (classic) key(MAINMENU_EDIT,199,bottom,38,dy-1,"Rec",U::Toggle);
		else {
			key(BUTTON_ABOUT_FOLLOWSONG,1,0,14,28,"F");
			key(MAINMENU_PLAY_SONG,16,0,29,28,">",U::Accent);
			key(MAINMENU_PLAY_PATTERN,46,0,29,28,">|",U::Accent);
			key(MAINMENU_STOP,76,0,29,28,"[]",U::Accent);
			key(MAINMENU_EDIT,106,0,14,28,"R",U::Toggle);
			key(MAINMENU_LOAD,121,0,44,28,"file");
			key(MAINMENU_INSEDIT,166,0,52,28,"instr");
			key(MAINMENU_SMPEDIT,219,0,60,28,"sample");
			key(MAINMENU_CONFIG,280,0,39,14,"config",U::Tiny);
			key(MAINMENU_HELP,280,14,39,14,"Help",U::Tiny);
		}
		ui.endPanel();
	}
	void lists()
	{
		int size=(width-320)/2-4;
		if (size>236) size=236;
		int h=classic?118:120;
		panel(CONTAINER_INSTRUMENTLIST,320,0,width-320,h);
		int w=width<800?28:92;
		key(BUTTON_INSTRUMENT,2,2,w,12,width<800?"Ins":"Instruments",U::Caption|U::Selected|U::Flat|U::Toggle);
		// Reserve the optional Magic button's space even when hidden.
		key(BUTTON_INSTRUMENTS_PLUS,w+3,3,11,10,"+");
		key(BUTTON_INSTRUMENTS_MINUS,w+15,3,11,10,"-");
		key(BUTTON_INSTRUMENTS_ROUNDROBIN,w+27,3,11,10,"%",U::Tiny);
		key(BUTTON_INSTRUMENT_MAGIC,w+39,3,11,10,"M",U::Tiny|U::Hidden);
		const int slot=std::min(31,(size-w-50)/3);
		key(BUTTON_INSTRUMENTEDITOR_CLEAR,size-3*slot+1,3,slot-1,10,"Zap",U::Tiny);
		key(BUTTON_INSTRUMENTEDITOR_LOAD,size-2*slot+1,3,slot-1,10,"Load",U::Tiny);
		key(BUTTON_INSTRUMENTEDITOR_SAVE,size-slot+1,3,slot-1,10,"Save",U::Tiny);
		ui.create({U::List,LISTBOX_INSTRUMENTS,322,15,size,h-18,"",0});
		text(STATICTEXT_SAMPLEHEADER,size+6,4,23,"Smp",U::Caption);
		key(BUTTON_MIDI_PAGE,size+30,3,24,10,"MIDI",U::Tiny);
		key(BUTTON_SAMPLE_LIST,size+55,3,29,10,"SLIST",U::Tiny);
		const int button=std::min(31,(size-81)/3);
		key(BUTTON_SAMPLE_EDIT_CLEAR,2*size+4-3*button,3,button-1,10,button<30?"Zap":"Clear",U::Tiny);
		key(BUTTON_SAMPLE_LOAD,2*size+4-2*button,3,button-1,10,"Load",U::Tiny);
		key(BUTTON_SAMPLE_SAVE,2*size+4-button,3,button-1,10,"Save",U::Tiny);
		ui.create({U::List,LISTBOX_SAMPLES,326+size,15,size,h-18,"",0});
		ui.endPanel();
	}
	void smallSong()
	{
		panel(CONTAINER_ABOUT,114,160,206,24);
		ui.create({U::List,LISTBOX_SONGTITLE,116,170,202,12,"",0});
		text(STATICTEXT_ABOUT_TIME,4,13,142);
		key(BUTTON_ABOUT_ESTIMATESONGLENGTH,154,12,48,9,"Estimate",U::Tiny);
		ui.create({U::Peak,PEAKLEVEL_CONTROL,116,170,202,12,"",0});
		text(STATICTEXT_ABOUT_HEADING,2,3,46,"Title:",U::Caption|U::Tiny);
		const unsigned tab=U::Flat|U::Tiny|U::Caption|U::Toggle;
		key(BUTTON_ABOUT_SHOWTITLE,48,1,27,9,"Title",tab);
		key(BUTTON_ABOUT_SHOWTIME,75,1,22,9,"Time",tab);
		key(BUTTON_ABOUT_SHOWPEAK,97,1,22,9,"Peak",tab);
		key(MAINMENU_PLAY_SONG,120,1,23,9,"Play",U::Tiny);
		key(MAINMENU_PLAY_PATTERN,143,1,23,9,"Pat",U::Tiny);
		key(MAINMENU_STOP,166,1,23,9,"Stop",U::Tiny);
		key(BUTTON_ABOUT_FOLLOWSONG,189,1,15,9,"F",tab);
		ui.endPanel();
		orders();
		speed();
		pattern();
	}
	void smallLists()
	{
		panel(CONTAINER_LOWRES_TINYMENU,0,160,108,64);
		key(MAINMENU_PLAY_SONG,4,5,73,13,"Play Sng");
		key(MAINMENU_PLAY_PATTERN,4,19,35,13,"Pat");
		key(MAINMENU_PLAY_POSITION,40,19,37,13,"Pos");
		key(MAINMENU_STOP,4,33,35,13,"Stop");
		key(MAINMENU_EDIT,40,33,37,13,"Rec",U::Toggle);
		key(BUTTON_MENU_ITEM_ADDCHANNELS,4,47,35,13,"Add");
		key(BUTTON_MENU_ITEM_SUBCHANNELS,40,47,37,13,"Sub");
		key(MAINMENU_INSEDIT,79,5,26,13,"Ins");
		key(MAINMENU_SMPEDIT,79,19,26,13,"Smp");
		key(MAINMENU_ADVEDIT,79,33,26,13,"Adv");
		key(MAINMENU_TRANSPOSE,79,47,26,13,"Trn");
		ui.endPanel();
		smallInstruments();
	}
	void smallInstruments()
	{
		panel(CONTAINER_INSTRUMENTLIST,108,160,212,64);
		key(BUTTON_INSTRUMENT,2,1,46,11,"Ins.",U::Flat|U::Caption|U::Toggle|U::Selected);
		key(BUTTON_INSTRUMENTS_ROUNDROBIN,49,2,15,9,"%",U::Tiny);
		key(BUTTON_SAMPLE_LIST,65,2,30,9,"SLIST",U::Tiny);
		key(BUTTON_INSTRUMENTS_PLUS,96,2,15,9,"+");
		key(BUTTON_INSTRUMENTS_MINUS,112,2,15,9,"-");
		key(BUTTON_JAMMENU_NEXTINSTRUMENT,153,2,15,9,"v");
		key(BUTTON_JAMMENU_PREVINSTRUMENT,169,2,15,9,"^");
		key(BUTTON_MIDI_PAGE,128,2,24,9,"MIDI",U::Tiny);
		key(BUTTON_INSTRUMENTS_FLIP,185,1,24,11,"Flip",U::Tiny|U::Flat|U::Caption);
		text(STATICTEXT_INSTRUMENTS_ALTERNATIVEHEADER,3,3,25,"Smp",U::Caption|U::Hidden);
		text(STATICTEXT_INSTRUMENTS_ALTERNATIVEHEADER2,30,3,18,"00",U::Hidden);
		text(STATICTEXT_SAMPLEHEADER,3,3,64,"Samples",U::Caption|U::Hidden);
		ui.create({U::List,LISTBOX_INSTRUMENTS,110,173,207,48,"",0});
		ui.create({U::List,LISTBOX_SAMPLES,110,173,207,48,"",U::Hidden});
		ui.endPanel();
	}
	void smallInput()
	{
		static const char *digits[]={"0","1","2","3","4","5","6","7","8","9","A","B","C","D","E","F"};
		panel(CONTAINER_INPUTDEFAULT,0,TrackerPiano::InputTop,320,39);
		for (int k=0;k<16;++k)
			key(INPUT_BUTTON_0+k,2+11*(k%8),2+12*(k/8),11,12,digits[k],U::Flat);
		const unsigned style=U::Flat|U::Tiny;
		key(INPUT_BUTTON_DEL,90,2,22,12,"Del",style);
		key(INPUT_BUTTON_INS,90,14,22,12,"Ins",style);
		key(INPUT_BUTTON_BACK,90,26,22,12,"Back",style);
		key(INPUT_BUTTON_INSLINE,2,26,44,12,"Insline",style);
		key(INPUT_BUTTON_BACKLINE,46,26,44,12,"Backline",style);
		ui.create({U::Piano,PIANO_CONTROL,113,top+1,182,TrackerPiano::CompactHeight,"",0});
		key(INPUT_BUTTON_KEYOFF,296,2,22,12,"Off",style);
		key(MAINMENU_HELP,296,14,22,12,"Help",style);
		key(INPUT_BUTTON_EXPAND,296,26,22,12,"Exp.",style|U::Caption);
		ui.endPanel();
	}
	void extendedInput()
	{
		panel(CONTAINER_INPUTEXTENDED,0,TrackerPiano::ExtendedTop,320,
		      TrackerPiano::ToolbarTop-TrackerPiano::ExtendedTop);
		const unsigned style=U::Flat|U::Tiny;
		const int widths[]={11,11,11,11,11,11,12,11,11,11,12,12};
		const struct { int x,y,h,count; } rows[]={
			{2,2,12,13},{17,14,12,12},{20,26,13,12},{16,39,12,11}
		};
		int at=0;
		for (int line=0;line<4;++line) {
			const auto &row=rows[line];
			int x=row.x;
			for (int i=0;i<row.count;++i) {
				const auto &button=TrackerInputKeys::keys()[at++];
				int w=line==1 ? widths[i] : 11;
				key(button.id,x,row.y,w,row.h,button.plain,U::Flat);
				x+=w;
			}
		}
		key(INPUT_BUTTON_TAB,2,14,15,12,"->",style);
		key(INPUT_BUTTON_CAPSLOCK,2,26,18,13,"Cap",style|U::Toggle);
		key(INPUT_BUTTON_LSHIFT,2,39,14,12,"Sh",style|U::Toggle);
		key(INPUT_BUTTON_BACK,145,2,23,12,"Back",style);
		key(INPUT_BUTTON_ENTER,152,14,16,25,"Ret",style);
		key(INPUT_BUTTON_SPACE,137,39,31,12,"Space",style);
		ui.create({U::Piano,PIANO_CONTROL,170,top+1,149,TrackerPiano::CompactHeight,"",0});
		key(INPUT_BUTTON_DEL,170,39,18,12,"Del",style);
		key(INPUT_BUTTON_INS,188,39,18,12,"Ins",style);
		key(INPUT_BUTTON_INSLINE,206,39,37,12,"Insline",style);
		key(INPUT_BUTTON_BACKLINE,243,39,41,12,"Backline",style);
		key(INPUT_BUTTON_SHRINK,285,39,33,12,"Shrink",style|U::Caption);
		ui.endPanel();
	}
	void smallJam()
	{
		panel(CONTAINER_LOWRES_JAMMENU,0,TrackerPiano::JamTop,320,TrackerPiano::ToolbarBottom-TrackerPiano::JamTop);
		ui.create({U::Piano,PIANO_CONTROL,2,top+1,316,TrackerPiano::LargeHeight,"",0});
		text(0,4,91,26,"Pos",U::Caption);
		text(STATICTEXT_JAMMENU_CURORDER,32,91,17);
		pair(BUTTON_JAMMENU_NEXTORDERLIST,BUTTON_JAMMENU_PREVORDERLIST,49,89,12,12);
		text(0,77,91,26,"Pat",U::Caption);
		text(STATICTEXT_JAMMENU_CURPATTERN,105,91,17);
		pair(BUTTON_PATTERN_PLUS,BUTTON_PATTERN_MINUS,122,89,12,12);
		text(0,150,91,26,"Ins",U::Caption);
		text(STATICTEXT_JAMMENU_CURINSTRUMENT,178,91,17);
		pair(BUTTON_JAMMENU_NEXTINSTRUMENT,BUTTON_JAMMENU_PREVINSTRUMENT,195,89,12,12);
		key(INPUT_BUTTON_INS,223,89,17,11,"Ins",U::Tiny);
		key(INPUT_BUTTON_DEL,241,89,17,11,"Del",U::Tiny);
		key(INPUT_BUTTON_BACK,259,89,22,11,"Back",U::Tiny);
		key(INPUT_BUTTON_KEYOFF,282,89,20,11,"Off",U::Tiny);
		key(BUTTON_JAMMENU_TOGGLEPIANOSIZE,305,89,12,11,"=",U::Caption|U::Flat);
		key(MAINMENU_PLAY_SONG,4,103,77,11,"Play Sng");
		key(MAINMENU_PLAY_PATTERN,82,103,37,11,"Pat");
		key(MAINMENU_PLAY_POSITION,120,103,39,11,"Pos");
		key(MAINMENU_STOP,160,103,38,11,"Stop");
		key(MAINMENU_EDIT,199,103,38,11,"Rec",U::Toggle);
		key(BUTTON_MENU_ITEM_ADDCHANNELS,238,103,37,11,"Add");
		key(BUTTON_MENU_ITEM_SUBCHANNELS,276,103,39,11,"Sub");
		ui.endPanel();
	}
	void smallEditor()
	{
		smallSong();
		transport();
		smallLists();
		smallJam();
		ui.create({U::Scopes,SCOPES_CONTROL,0,160,294,64,"",0});
		panel(CONTAINER_SCOPECONTROL,294,160,26,64);
		key(BUTTON_SCOPECONTROL_MUTE,1,2,23,12,"Mute",U::Caption|U::Flat|U::Toggle|U::Tiny);
		key(BUTTON_SCOPECONTROL_SOLO,1,14,23,12,"Solo",U::Caption|U::Flat|U::Toggle|U::Tiny);
		key(BUTTON_SCOPECONTROL_REC,1,26,23,12,"Rec",U::Caption|U::Flat|U::Toggle|U::Tiny);
		key(MAINMENU_PLAY_SONG,1,38,23,12,"Play",U::Tiny);
		key(MAINMENU_STOP,1,50,23,12,"Stop",U::Tiny);
		ui.endPanel();
		panel(CONTAINER_LOWRES_MENUSWITCH,0,224,320,16);
		const char *names[]={"Main","Song","Ins.","Scopes","Jam"};
		for (int i=0;i<5;++i) key(BUTTON_0+i,2+i*55,1,55,13,names[i],U::Caption|U::Flat|U::Toggle);
		key(BUTTON_APP_EXIT,281,2,35,11,"Exit");
		ui.endPanel();
		ui.create({U::Pattern,PATTERN_EDITOR,0,0,320,TrackerPiano::InputTop,"",0});
		smallInput();
		extendedInput();
	}
public:
	void describe(int id)
	{
		if (id==CONTAINER_ORDERLIST) orders();
		else if (id==CONTAINER_SPEED) speed();
		else if (id==CONTAINER_INSTRUMENTLIST && small) smallInstruments();
	}
	EditorLayout(U &backend,int w,int h,bool c):ui(backend),width(w),height(h),classic(c || w==320),small(w==320) {}
	void build(int scopeHeight)
	{
		if (small) { smallEditor(); return; }
		title();
		orders();
		speed();
		pattern();
		transport();
		lists();
		const int header=TrackerPanelState::HeaderHeight;
		if (scopeHeight>0) ui.create({U::Scopes,SCOPES_CONTROL,0,header,width,scopeHeight,"",0});
		panel(CONTAINER_OPENREMOVETABS,0,height-16,32,16);
		key(BUTTON_TAB_OPEN,1,1,14,14,"+",U::Flat);
		key(BUTTON_TAB_CLOSE,16,1,14,14,"-",U::Flat);
		ui.endPanel();
		ui.create({U::Tabs,TABHEADER_CONTROL,32,height-16,width-32,16,"",0});
		ui.create({U::Pattern,PATTERN_EDITOR,0,header+scopeHeight,width,height-header-scopeHeight,"",0});
	}
};
}

void buildTrackerLayout(TrackerUI &ui,int width,int height,bool classic,int scopeHeight)
{
	EditorLayout(ui,width,height,classic).build(scopeHeight);
}

void TrackerPanelState::describe(TrackerUI &ui,int panel,int width,bool classic)
{
	EditorLayout(ui,width,0,classic).describe(panel);
}

TrackerUI::Item TrackerPanelState::resolve(int panel,TrackerUI::Item item) const
{
	if (panel==CONTAINER_INSTRUMENTLIST && samples) {
		switch (item.id) {
		case STATICTEXT_INSTRUMENTS_ALTERNATIVEHEADER: case STATICTEXT_INSTRUMENTS_ALTERNATIVEHEADER2:
		case LISTBOX_SAMPLES: item.style&=~TrackerUI::Hidden; break;
		case LISTBOX_INSTRUMENTS: case BUTTON_INSTRUMENT: case BUTTON_INSTRUMENTS_ROUNDROBIN:
		case BUTTON_INSTRUMENTS_PLUS: case BUTTON_INSTRUMENTS_MINUS:
			item.style|=TrackerUI::Hidden;
			break;
		}
	}
	if (panel==CONTAINER_ORDERLIST && extendedOrders) {
		switch (item.id) {
		case LISTBOX_ORDERLIST: item.height=60; break;
		case STATICTEXT_ORDERLIST_SONGLENGTH:
			item.style&=~TrackerUI::Hidden;
			item.x=94;
			item.y+=12;
			break;
		case 1: item.style&=~TrackerUI::Hidden; break;
		case 0: case 2: case STATICTEXT_ORDERLIST_REPEAT:
		case BUTTON_ORDERLIST_REPEAT_PLUS: case BUTTON_ORDERLIST_REPEAT_MINUS:
			item.style|=TrackerUI::Hidden;
			break;
		}
	}
	if (panel==CONTAINER_SPEED && flippedSpeed) {
		switch (item.id) {
		case STATICTEXT_SPEED_BPM: case STATICTEXT_SPEED_BPM_DESC:
		case STATICTEXT_SPEED_SPEED: case STATICTEXT_SPEED_SPEED_DESC:
		case BUTTON_BPM_PLUS: case BUTTON_BPM_MINUS: case BUTTON_SPEED_PLUS: case BUTTON_SPEED_MINUS:
			item.style|=TrackerUI::Hidden;
			break;
		case STATICTEXT_SPEED_OCTAVE: case STATICTEXT_SPEED_OCTAVE_DESC:
		case BUTTON_OCTAVE_PLUS: case BUTTON_OCTAVE_MINUS:
		case STATICTEXT_SPEED_MAINVOL: case STATICTEXT_SPEED_MAINVOL_DESC:
			item.style&=~TrackerUI::Hidden;
			break;
		case STATICTEXT_SPEED_PATTERNADD: case STATICTEXT_SPEED_PATTERNADD_DESC:
		case BUTTON_ADD_PLUS: case BUTTON_ADD_MINUS:
			item.y-=12;
			break;
		}
	}
	return item;
}
