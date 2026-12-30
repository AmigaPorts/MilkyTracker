#include "CompactTracker.h"
#include "ControlIDs.h"
#include <cstdio>

using namespace TrackerActions;

unsigned CompactMOD::period(int note)
{
	static const unsigned short table[]={
		856,808,762,720,678,640,604,570,538,508,480,453,
		428,404,381,360,339,320,302,285,269,254,240,226,
		214,202,190,180,170,160,151,143,135,127,120,113
	};
	return note>=0 && note<36 ? table[note] : 0;
}

int CompactMOD::pitch(unsigned value)
{
	if (!value) return -1;
	int n=0;
	while (n<35 && 2*value<period(n)+period(n+1)) ++n;
	return n;
}

void CompactTracker::layout(TrackerUI &ui)
{
	using U=TrackerUI;
	ui.create({U::Panel,CONTAINER_ORDERLIST,0,0,Width,Height,"",0});
	auto button=[&](int id,int x,int y,int w,const char *label) {
		ui.create({U::Button,id,x,y,w,14,label,0});
	};
	auto text=[&](int id,int x,int y,int w) {
		ui.create({U::Label,id,x,y,w,10,"",0});
	};
	text(EditorTitle,6,2,624);
	button(MAINMENU_LOAD,4,16,76,"Load");
	button(MAINMENU_SAVEAS,82,16,86,"Save as");
	button(MAINMENU_PLAY_SONG,170,16,114,"Play song");
	button(MAINMENU_PLAY_PATTERN,286,16,122,"Play block");
	button(MAINMENU_STOP,410,16,72,"Stop");
	button(MAINMENU_EDIT,484,16,78,"Edit");
	button(BUTTON_APP_EXIT,564,16,72,"Quit");
	const int prev[]={BUTTON_JAMMENU_PREVORDERLIST,BUTTON_JAMMENU_PREVINSTRUMENT,
	                  BUTTON_SPEED_MINUS,BUTTON_BPM_MINUS,BUTTON_OCTAVE_MINUS};
	const int next[]={BUTTON_JAMMENU_NEXTORDERLIST,BUTTON_JAMMENU_NEXTINSTRUMENT,
	                  BUTTON_SPEED_PLUS,BUTTON_BPM_PLUS,BUTTON_OCTAVE_PLUS};
	const int fields[]={STATICTEXT_JAMMENU_CURORDER,STATICTEXT_JAMMENU_CURINSTRUMENT,
	                    STATICTEXT_SPEED_SPEED,STATICTEXT_SPEED_BPM,STATICTEXT_SPEED_OCTAVE};
	for (int i=0;i<5;i++) {
		button(prev[i],4+i*128,33,20,"-");
		text(fields[i],28+i*128,35,80);
		button(next[i],104+i*128,33,20,"+");
	}
	text(NameFrame,6,51,624);
	for (int c=0;c<8;c++) {
		static const char *names[]={"Ch 1","Ch 2","Ch 3","Ch 4","Ch 5","Ch 6","Ch 7","Ch 8"};
		ui.create({U::Button,Mute0+c,Left+c*Column,66,Column-2,14,names[c],U::Toggle});
	}
	ui.create({U::Pattern,PATTERN_EDITOR,0,PatternTop,Width,Rows*8,"",0});
	text(PositionFrame,6,222,624);
	text(StatusPanel,6,240,336);
	ui.create({U::Entry,DiskName,384,239,248,10,"File",0});
	ui.endPanel();
}

Action CompactTracker::command(int id)
{
	if (id>=Mute0 && id<=Mute7) return Action(id);
	switch (id) {
	case MAINMENU_LOAD: return Open;
	case MAINMENU_SAVEAS: return Save;
	case MAINMENU_STOP: return Stop;
	case MAINMENU_EDIT: return ToggleEntry;
	case BUTTON_APP_EXIT: return Quit;
	}
	Action play=playButtonAction(id,false);
	return play!=None ? play : editorAction(id);
}

bool CompactTracker::action(Action a)
{
	if (a>=Mute0 && a<Mute0+song.channels) {
		muted ^= 1u<<(a-Mute0);
		return true;
	}
	switch (a) {
	case Play: case PlayBlock: case ContinueSong:
		playing=true;
		loop=a==PlayBlock;
		if (a==Play) order=0;
		if (a!=ContinueSong) row=0;
		nextOrder=nextRow=-1;
		break;
	case Stop: playing=false; break;
	case ToggleEntry: editing=!editing; break;
	case Faster: if (bpm<255) ++bpm; break;
	case Slower: if (bpm>32) --bpm; break;
	case PrevOctave: octave=0; break;
	case NextOctave: octave=1; break;
	case MoreTicks: if (speed<31) ++speed; break;
	case FewerTicks: if (speed>1) --speed; break;
	case NextInstrument: instrument=instrument==31 ? 1 : instrument+1; break;
	case PrevInstrument: instrument=instrument==1 ? 31 : instrument-1; break;
	case Octave12: octave=0; break;
	case Octave23: octave=1; break;
	default:
		if (playing) return false;
		switch (a) {
		case PrevOrder: if (order) --order; row=0; break;
		case NextOrder: if (unsigned(order+1)<song.orders()) ++order; row=0; break;
		case CursorUp: row=(row+63)%64; break;
		case CursorDown: row=(row+1)%64; break;
		case CursorLeft: channel=(channel+song.channels-1)%song.channels; break;
		case CursorRight: channel=(channel+1)%song.channels; break;
		case DeleteCell: std::memset(song.cell(order,row,channel).data,0,4); dirty=true; break;
		default: return false;
		}
	}
	return true;
}

bool CompactTracker::point(int x,int y)
{
	if (playing || x<Left || x>=Left+song.channels*Column || y<PatternTop || y>=PatternTop+Rows*8) return false;
	channel=(x-Left)/Column;
	row=row/Rows*Rows+(y-PatternTop)/8;
	return true;
}

void CompactTracker::input(int note)
{
	if (!editing || playing || note<0 || note>=24) return;
	song.cell(order,row,channel).note(song.period(note+12*octave),instrument);
	dirty=true;
	action(CursorDown);
}

void CompactTracker::advance()
{
	if (nextOrder>=0 || nextRow>=0 || row==63) {
		if (!loop) order=nextOrder>=0 && unsigned(nextOrder)<song.orders() ? nextOrder : (order+1)%song.orders();
		row=nextRow>=0 && nextRow<64 ? nextRow : 0;
	} else ++row;
	nextOrder=nextRow=-1;
}

void CompactTracker::format(int index,char *line,int position) const
{
	static const char hex[]="0123456789ABCDEF";
	static const char names[]="C-C#D-D#E-F-F#G-G#A-A#B-";
	line[0]='0'+index/10;
	line[1]='0'+index%10;
	line[2]=line[3]=' ';
	std::memset(line+4,' ',76);
	for (int c=0;c<song.channels;c++) {
		auto cell=song.cell(position<0 ? order : position,index,c);
		int n=song.pitch(cell.period());
		char *p=line+4+c*9;
		p[0]=n<0 ? '-' : names[n%12*2];
		p[1]=n<0 ? '-' : names[n%12*2+1];
		p[2]=n<0 ? '-' : '1'+n/12;
		p[3]=hex[cell.instrument()>>4];
		p[4]=hex[cell.instrument()&15];
		p[5]=hex[cell.effect()];
		p[6]=hex[cell.param()>>4];
		p[7]=hex[cell.param()&15];
		p[8]=' ';
	}
	line[80]=0;
}

void CompactTracker::effect(unsigned command,unsigned value)
{
	switch (command) {
	case 11: nextOrder=value; break;
	case 13: nextRow=(value>>4)*10+(value&15); break;
	case 15:
		if (!value) playing=false;
		else if (value<32) speed=value;
		else bpm=value;
		break;
	}
}

void CompactTracker::update(TrackerUIUpdates &ui,const char *version,unsigned long freeChip) const
{
	char s[96];
	std::sprintf(s,"%.20s     %.20s      %s",version,song.bytes,
	             song.channels==4 ? "Paula DMA" : "Paula split");
	ui.setLabel(EditorTitle,s);
	std::sprintf(s,"Pos %03d",order);
	ui.setLabel(STATICTEXT_JAMMENU_CURORDER,s);
	std::sprintf(s,"Ins %02X",instrument);
	ui.setLabel(STATICTEXT_JAMMENU_CURINSTRUMENT,s);
	std::sprintf(s,"Speed %02d",speed);
	ui.setLabel(STATICTEXT_SPEED_SPEED,s);
	std::sprintf(s,"BPM %03d",bpm);
	ui.setLabel(STATICTEXT_SPEED_BPM,s);
	std::sprintf(s,"Oct %d-%d",octave+1,octave+2);
	ui.setLabel(STATICTEXT_SPEED_OCTAVE,s);
	std::sprintf(s,"Sample %02X   %-22.22s   %6u bytes     %lu bytes chip free",
	             instrument,song.name(instrument),2*song.sample(instrument).words,freeChip);
	ui.setLabel(NameFrame,s);
	for (int i=0;i<8;i++) {
		ui.setEnabled(Mute0+i,i<song.channels);
		ui.select(Mute0+i,i<song.channels && !(muted&(1<<i)));
	}
}

void CompactTracker::updatePosition(TrackerUIUpdates &ui) const
{
	const int page=row/Rows;
	char s[96];
	std::sprintf(s,"%-8s   Order %03d/%03u    Block %02X    Rows %02d-%02d    Track %d/%d    %s",
	             playing ? (loop?"Block":"Playing") : editing?"Edit":"Stopped",
	             order+1,song.orders(),song.block(order),page*Rows,(page+1)*Rows-1,
	             channel+1,song.channels,dirty?"Modified":"");
	ui.setLabel(PositionFrame,s);
}
