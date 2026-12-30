#include "CompactTracker.h"
#include "ControlIDs.h"
#include "BlockTransfer.h"
#include "PatternCellDisplay.h"
#include <cstdio>

using namespace TrackerActions;

unsigned CompactTracker::orders() const { return imported ? imported->header.ordnum : song.orders(); }
unsigned CompactTracker::block(int position) const { return imported ? imported->header.ord[position] : song.block(position); }
int CompactTracker::rows(int position) const { return imported ? imported->phead[block(position)].rows : 64; }
int CompactTracker::channels() const { return imported ? imported->header.channum : song.channels; }
int CompactTracker::instruments() const { return imported ? std::max(1,int(imported->header.insnum)) : 31; }
const char *CompactTracker::instrumentName(int i) const
{
	if (!imported) return reinterpret_cast<const char *>(song.name(i));
	return i>0 && i<=imported->header.insnum ? imported->instr[i-1].name : "";
}

// The byte editor only writes MOD. Other modules use their native
// MilkyPlay data for playback and display and must never be saved as MOD.
bool CompactTracker::allows(Action a) const
{
	if (!imported) return true;
	if (a>=Mute0 && a<=Mute15) return a-Mute0<channels();
	if (a>=VolumeTrack0 && a<=MasterUp10) return true;
	switch (a) {
	case Open: case FilePage: case SelectEntry: case SelectVolume: case Directory:
	case Parent: case Rescan: case AcceptFile: case Settings: case OpenSection:
	case ClearSong: case About: case Quit: case Play: case PlayBlock: case Stop:
	case ContinueSong: case ContinueBlock: case PlayPage: case VolumePage:
	case FirstOrder: case PrevOrder: case NextOrder: case LastOrder: case SetOrder:
	case SetRow: case CursorUp: case CursorDown: case CursorLeft: case CursorRight:
	case FirstInstrument: case LastInstrument: case PrevInstrument: case NextInstrument:
	case SetInstrument: case Decimal: case Hex: case SetBPM: case SetTicks:
	case Faster: case Slower: case FewerTicks: case MoreTicks: return true;
	default: return false;
	}
}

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

void CompactTracker::build(TrackerUI &ui,const char *title) const
{
	if (palPage()) MEDPALScreen::build(ui,title,pages.active,pages.lower);
	else buildTrackerLayout(ui,Width,Height,layout==Classic,trackerScopeHeight(Height));
}

bool CompactTracker::navigate(Action target)
{
	if (!allows(target) || !pages.navigate(target)) return false;
	if (pages.active!=TransposePage) transpose.picking=0;
	cancelChord();
	if (showingSample()) sample.refresh(song,instrument);
	return true;
}

Action CompactTracker::command(int id,int &input,bool shift)
{
	if (palPage())
		return options.resolve(Action(id),input,status());
	switch (id) {
	case LISTBOX_ORDERLIST: return SetOrder;
	case LISTBOX_SONGTITLE: return SetTitle;
	case LISTBOX_INSTRUMENTS: case LISTBOX_SAMPLES: ++input; return SetInstrument;
	default: break;
	}
	Action key=standardCommand(id,shift,input);
	if (key==OpenSection) {
		if (input==int(TrackerSection::Block)) return BlockPage;
		if (input==int(TrackerSection::Transpose)) return TransposePage;
		if (input==int(TrackerSection::Sample)) return SamplePage;
		if (input==int(TrackerSection::Instrument)) return InstrumentPage;
	}
	return key;
}

// Keep unsupported commands in their layout slots. The 68000 profile
// must never route them to a different tool just because it fits in RAM.
bool CompactTracker::supports(int id) const
{
	if (palPage()) {
		if (id>=VolumeTrack0 && id<=MasterUp10) return true;
		if (blockCommand(id) || rangeCommand(id) || id==RangePage) return true;
		if (id==TransposePage || (id>=AffectSong && id<=CancelNotePick)) return true;
		if (id>=PCMGraph && id<=PCMFromLoop) return showingSample() && CompactSample::supports(id);
		if (id>=Mute0 && id<=Mute15) return id<Mute0+channels();
		if (id>=OrderAbove2 && id<=OrderBelow2) return true;
		switch (id) {
		case BlockPage: case VolumePage: case SelectEntry: case SelectVolume: case FilePage: case PlayPage: case PatternPage: case SamplePage: case InstrumentPage: case Settings:
		case Open: case Save: case Parent: case Rescan: case Directory: case AcceptFile:
		case Play: case PlayBlock: case Stop: case ContinueSong: case ContinueBlock:
		case FirstOrder: case PrevOrder: case NextOrder: case LastOrder:
		case InsertAdvance: case InsertOrder: case DeleteOrder: case IncBlock: case DecBlock:
		case SetBPM: case SetTicks: case Slower: case Faster: case FewerTicks: case MoreTicks: case History: case FromRow:
		case CycleOctave: case ToggleEntry: case AutoSpace: case PrevInstrument: case NextInstrument:
		case FirstInstrument: case LastInstrument: case LastUsedInstrument: case InstrumentName:
		case SampleLevel: case LevelDown: case LevelUp: return true;
		case LoopStart: case LoopLength: return song.sample(instrument).words!=0;
		default: return false;
		}
	}
	if (id==BUTTON_ORDERLIST_EXTENT || id==BUTTON_SPEEDCONTAINERFLIP || id==LISTBOX_SONGTITLE ||
	    id==LISTBOX_ORDERLIST || id==LISTBOX_INSTRUMENTS || id==LISTBOX_SAMPLES)
		return true;
	int input=0;
	switch (standardCommand(id,false,input)) {
	case OpenSection:
		return input==int(TrackerSection::Transpose) || input==int(TrackerSection::Block) ||
		       input==int(TrackerSection::Help) || input==int(TrackerSection::Instrument) ||
		       input==int(TrackerSection::Sample) || input==int(TrackerSection::Configuration);
	case Open: case Save: case ClearSong: case About: case Quit: case ToggleEntry:
	case Play: case PlayBlock: case Stop: case ContinueSong: case DuplicateOrder:
	case IncBlock: case DecBlock: case DeleteOrder: case Longer: case Shorter:
	case IncRepeat: case DecRepeat: case Slower: case Faster: case FewerTicks: case MoreTicks:
	case MoreStep: case LessStep: case NextOctave: case PrevOctave: return true;
	default: return false;
	}
}

MEDInstrumentView CompactTracker::instrumentView(char (&name)[23]) const
{
	std::memcpy(name,song.name(instrument),22);
	name[22]=0;
	const auto &s=song.sample(instrument);
	int fine=song.name(instrument)[24]&15;
	if (fine>=8) fine-=16;
	return {instrument,name,{s.words*2,s.loop*2,s.repeat*2,0,fine,int(s.volume),0,0,InstrumentView::Sample}};
}

bool CompactTracker::changeLoop(const char *start,const char *length)
{
	char name[23];
	int offset,count;
	if (instrumentView(name).validateLoop(start,length,offset,count) || ((offset|count)&1)) return false;
	song.setLoop(instrument,offset/2,count/2);
	if (showingSample()) sample.refresh(song,instrument);
	dirty=true;
	return true;
}

void CompactTracker::renameInstrument(const char *text)
{
	std::strncpy((char *)song.bytes+20+(instrument-1)*30,text,22);
	dirty=true;
}

bool CompactTracker::blockCommand(int id)
{
	return (id>=CutTrack && id<=PasteBlock) || (id>=SwapTrack && id<=DeleteTrack) ||
	       (id>=Mark1 && id<=MarkRow);
}

bool CompactTracker::highlighted(int position,int line) const
{
	if (!marks || line<0 || line>=64) return false;
	return marks.get()[song.block(position)*2+line/32] & (1u<<(line%32));
}

bool CompactTracker::editBlock(Action a)
{
	using Mode=BlockEditor::TransferMode;
	if (a==FreeBuffer) {
		clipboard.reset();
		clipWidth=clipRows=0;
		return true;
	}
	const bool copy=a==CopyTrack || a==CopyBlock;
	if (playing && !copy) return false;
	if (a>=Mark1 && a<=MarkRow) {
		// MOD has no highlight chunk. Allocate eight bytes per pattern
		// only when needed. Repeated orders share the same pattern mask.
		if (!marks) {
			if (a==ClearMarks) return true;
			marks.reset(static_cast<unsigned *>(std::calloc(song.highest()+1,2*sizeof(unsigned))));
			if (!marks) return false;
		}
		auto mask=marks.get()+2*song.block(order);
		if (a==ClearMarks) mask[0]=mask[1]=0;
		else if (a==MarkRow) BlockEditor::toggleMarks(mask,64,row,64);
		else BlockEditor::toggleMarks(mask,64,0,MEDBlockMenu::interval(a));
		return true;
	}
	const unsigned stride=song.channels*4;
	const bool shift=a==InsertTrack || a==DeleteTrack;
	const bool track=(a>=CutTrack && a<=PasteTrack) || a==SwapTrack;
	const unsigned first=track || shift ? channel : 0;
	const unsigned width=track ? 4 : stride-first*4;
	BlockEditor::BlockTransfer region={song.cell(order,0,first).data,64,width,stride};
	if (shift) region.shiftTrack(4,a==InsertTrack);
	else {
		const bool cut=a==CutTrack || a==CutBlock;
		if (copy || cut) {
			if (!allocateClip(width,64)) return false;
		} else if (!clipboard) return false;
		const bool swap=a==SwapTrack || a==SwapBlock;
		region.transfer({clipboard.get(),clipRows,clipWidth,clipWidth},
		                copy ? Mode::Copy : cut ? Mode::Cut : swap ? Mode::Swap : Mode::Paste);
	}
	if (!copy) dirty=true;
	return true;
}

bool CompactTracker::action(Action a,int input)
{
	if (!allows(a)) return false;
	if (blockCommand(a)) return editBlock(a);
	if (rangeCommand(a)) return !editRange(a,input);
	if (a>=AffectSong && a<=CancelNotePick) return !editTranspose(a,input);
	if (a>=VolumeTrack0 && a<=MasterUp10) {
		if (a<=VolumeTrack15) volume.selected=a-VolumeTrack0;
		else if (a>=MasterDown10) volume.master=MEDVolumeView::adjusted(volume.master,a,input);
		else {
			auto &level=volume.levels[volume.selected];
			level=MEDVolumeView::adjusted(level,a,input);
		}
		return true;
	}
	const int previousInstrument=instrument;
	if (a>=Mute0 && a<=Mute15 && a<Mute0+channels()) {
		muted ^= 1u<<(a-Mute0);
		return true;
	}
	switch (a) {
	case Play: case PlayBlock: case ContinueSong: case ContinueBlock:
		cancelChord();
		clearSelection();
		playing=true;
		loop=a==PlayBlock || a==ContinueBlock;
		if (a==Play) order=0;
		if (a==Play || a==PlayBlock) row=0;
		break;
	case SetBPM: bpm=input<32?32:input>255?255:input; break;
	case SetTicks: speed=input<1?1:input>31?31:input; break;
	case FirstInstrument: instrument=1; break;
	case LastInstrument: instrument=instruments(); break;
	case LastUsedInstrument:
		instrument=31;
		while (instrument>1 && !song.sample(instrument).words) --instrument;
		break;
	case LevelUp: case LevelDown: case SampleLevel:
		if (a!=SampleLevel) input=int(song.sample(instrument).volume)+(a==LevelUp?1:-1);
		if (input<0 || input>64) return false;
		song.setVolume(instrument,input);
		dirty=true;
		break;
	case SetInstrument:
		if (input<1 || input>instruments()) return false;
		instrument=input;
		break;
	case CycleOctave: octave^=1; break;
	case Decimal: case Hex: decimal=a==Decimal; break;
	case MoreStep: case LessStep: step=adjustStep(step,a); break;
	case AutoSpace: step=step?0:1; break;
	case Stop: playing=false; break;
	case ToggleEntry: cancelChord(); editing=!editing; break;
	case Faster: if (bpm<255) ++bpm; break;
	case Slower: if (bpm>32) --bpm; break;
	case PrevOctave: octave=0; break;
	case NextOctave: octave=1; break;
	case MoreTicks: if (speed<31) ++speed; break;
	case FewerTicks: if (speed>1) --speed; break;
	case NextInstrument: instrument=instrument==instruments() ? 1 : instrument+1; break;
	case PrevInstrument: instrument=instrument==1 ? instruments() : instrument-1; break;
	case Octave12: octave=0; break;
	case Octave23: octave=1; break;
	default:
		if (playing) return false;
		const int before=order;
		const unsigned previousBlock=block(order);
		switch (a) {
		case FirstOrder: order=row=0; break;
		case LastOrder: order=orders()-1; row=0; break;
		case SetOrder:
			if (input<0 || unsigned(input)>=orders()) return false;
			order=input;
			row=0;
			break;
		case SetRow: if (input<0 || input>=rows(order)) return false; row=input; break;
		case InsertAdvance: case InsertOrder: case DuplicateOrder: case Longer:
		case Shorter: case DeleteOrder: case IncBlock: case DecBlock:
		case IncRepeat: case DecRepeat:
			if (!editOrder(a)) return false;
			dirty=true;
			break;
		case PrevOrder: if (order) --order; row=0; break;
		case NextOrder: if (unsigned(order+1)<orders()) ++order; row=0; break;
		case CursorUp: row=(row+rows(order)-1)%rows(order); break;
		case CursorDown: row=(row+1)%rows(order); break;
		case CursorLeft: channel=(channel+channels()-1)%channels(); break;
		case CursorRight: channel=(channel+1)%channels(); break;
		case DeleteCell: std::memset(song.cell(order,row,channel).data,0,4); dirty=true; break;
		default: return false;
		}
		if (order!=before || previousBlock!=block(order)) {
			cancelChord();
			clearSelection();
		}
	}
	if (instrument!=previousInstrument && showingSample()) sample.refresh(song,instrument);
	return true;
}

// A MOD has no pattern count field. Changing the highest reference
// without moving the sample data would corrupt the saved file.
bool CompactTracker::editOrder(Action a)
{
	auto *seq=song.bytes+952;
	int count=song.orders();
	const int highest=song.highest();
	if (a==IncRepeat || a==DecRepeat) {
		int repeat=song.bytes[951]<count ? song.bytes[951] : 0;
		repeat+=a==IncRepeat?1:-1;
		if (repeat<0 || repeat>=count) return false;
		song.bytes[951]=repeat;
		return true;
	}
	unsigned char copy[128];
	std::memcpy(copy,seq,128);
	if (a==IncBlock || a==DecBlock) {
		int n=copy[order]+(a==IncBlock?1:-1);
		if (n<0 || n>highest) return false;
		copy[order]=n;
	} else if (a==DeleteOrder || a==Shorter) {
		if (count<=1) return false;
		int pos=a==Shorter ? count-1 : order;
		std::memmove(copy+pos,copy+pos+1,count-pos-1);
		copy[--count]=0;
	} else {
		if (count>=128) return false;
		int pos=a==Longer ? count : order+1;
		std::memmove(copy+pos+1,copy+pos,count-pos);
		copy[pos]=a==Longer ? 0 : copy[order];
		++count;
	}
	int i=0;
	while (i<128 && copy[i]!=highest) ++i;
	if (i==128) return false;
	std::memcpy(seq,copy,128);
	song.bytes[950]=count;
	if (order>=count) order=count-1;
	if (a==InsertAdvance) ++order;
	return true;
}

void CompactTracker::noteName(char *p,int n)
{
	static const char names[]="C-C#D-D#E-F-F#G-G#A-A#B-";
	p[0]=n<0 ? '-' : names[n%12*2];
	p[1]=n<0 ? '-' : names[n%12*2+1];
	p[2]=n<0 ? '-' : '1'+n/12;
}

void CompactTracker::format(int index,char *line,int first,int position) const
{
	static const char hex[]="0123456789ABCDEF";
	const bool med=palPage();
	const int stride=med?9:TrackerGrid::Stride, start=med?4:TrackerGrid::Left;
	std::memset(line,' ',80);
	line[80]=0;
	if (position<0) position=order;
	if (index<0 || unsigned(position)>=orders() || index>=rows(position)) return;
	if (imported) {
		const auto &pattern=imported->phead[block(position)];
		line[0]='0'+index/100%10;
		line[1]='0'+index/10%10;
		line[2]='0'+index%10;
		if (!pattern.patternData) return;
		const unsigned size=2+2*pattern.effnum;
		for (int c=first;c<pattern.channum && c-first<(med?8:TrackerGrid::Tracks);++c) {
			char text[10];
			PatternCellDisplay::cell(text,pattern.patternData+(index*pattern.channum+c)*size,
			                         pattern.effnum,med,imported->header.flags&XModule::MODULE_MEDTIMING,decimal);
			std::memcpy(line+start+(c-first)*stride+(med?0:1),text,med?9:10);
		}
		return;
	}
	line[0]='0';
	line[1]='0'+index/10;
	line[2]='0'+index%10;
	for (int c=first;c<song.channels && c-first<(med?8:TrackerGrid::Tracks);++c) {
		auto cell=song.cell(position,index,c);
		int n=song.pitch(cell.period());
		char *p=line+start+(c-first)*stride;
		if (!med) ++p;
		noteName(p,n);
		if (med) p[4]=instrumentDigit(cell.instrument());
		else {
			p[3]=hex[cell.instrument()>>4];
			p[4]=hex[cell.instrument()&15];
			p[5]='.';
			++p;
		}
		p[5]=hex[cell.effect()];
		p[6]=hex[cell.param()>>4];
		p[7]=hex[cell.param()&15];
	}
}

MEDStatusView CompactTracker::status() const
{
	MEDStatusView v={};
	v.order=order;
	v.orderCount=orders();
	std::memcpy(v.orders,imported ? imported->header.ord : song.bytes+952,v.orderCount);
	v.block=block(order);
	v.blockCount=imported ? imported->header.patnum : song.highest()+1;
	v.ins=instrument;
	std::strncpy(v.instrument,instrumentName(instrument),22);
	v.octave=octave+1;
	v.step=step;
	v.entry=editing;
	v.chord=range.chord;
	v.songNumber=v.songCount=1;
	v.soundMode=channels();
	v.bpm=bpm;
	v.ticks=speed;
	v.playing=playing;
	v.patternPlay=loop;
	v.decimal=decimal;
	return v;
}

void CompactTracker::updateTempo(TrackerUIUpdates &ui,int previousBPM,int previousSpeed) const
{
	if (palPage()) {
		if (pages.active!=PlayPage) return;
		const auto view=status();
		MEDPlayView old=view;
		old.bpm=previousBPM;
		old.ticks=previousSpeed;
		updateMEDPlayLayout(ui,options,view,&old);
		return;
	}
	char text[16];
	if (previousSpeed!=speed) {
		std::sprintf(text,"%02d",speed);
		ui.setLabel(STATICTEXT_SPEED_SPEED,text);
	}
	if (previousBPM!=bpm) {
		std::sprintf(text,"%02d",bpm);
		ui.setLabel(STATICTEXT_SPEED_BPM,text);
	}
}

void CompactTracker::update(TrackerUIUpdates &ui,unsigned long freeChip) const
{
	char s[32];
	std::sprintf(s,"%.20s",imported ? imported->header.name : reinterpret_cast<const char *>(song.bytes));
	if (palPage()) {
		auto v=status();
		const auto page=pages.active;
		if (page==PlayPage) updateMEDPlayLayout(ui,options,v,nullptr);
		updateMEDStatusLayout(ui,v,nullptr);
		if (page==RangePage) range.update(ui);
		if (page==TransposePage) transposeView().update(ui);
		if (page==VolumePage) volume.update(ui);
		if (page==BlockPage) {
			ui.setLabel(SetBlockRows,"64");
			ui.select(Width4,channels()==4);
			ui.select(Width8,channels()==8);
		}
		if (page==FilePage) files.update(ui);
		if (page==InstrumentPage) {
			char name[23];
			instrumentView(name).update(ui);
			ui.setEnabled(LoopStart,supports(LoopStart));
			ui.setEnabled(LoopLength,supports(LoopLength));
		}
		ui.select(page,true);
		if (showingSample()) {
			ui.select(SamplePage,true);
			sample.update(ui);
		}
		ui.setLabel(SongTitleValue,s);
		std::sprintf(s,"Mem %lu",freeChip);
		ui.setLabel(MemoryValue,s);
		ui.setLabel(ModeText,editing?"EDT":"NRM");
		for (int i=0;i<16;++i) {
			ui.setEnabled(Mute0+i,i<channels());
			ui.select(Mute0+i,i<channels() && !(muted&(1<<i)));
		}
		return;
	}
	ui.setLabel(LISTBOX_SONGTITLE,s);
	auto number=[&](int id,int n) {
		std::sprintf(s,"%02d",n);
		ui.setLabel(id,s);
	};
	number(STATICTEXT_ORDERLIST_SONGLENGTH,orders());
	number(STATICTEXT_ORDERLIST_REPEAT,imported ? imported->header.restart : song.bytes[951]<orders()?song.bytes[951]:0);
	updateTempo(ui,-1,-1);
	number(STATICTEXT_SPEED_OCTAVE,octave+1);
	number(STATICTEXT_SPEED_PATTERNADD,step);
	number(STATICTEXT_PATTERN_INDEX,block(order));
	number(STATICTEXT_PATTERN_LENGTH,rows(order));
	ui.select(MAINMENU_EDIT,editing);
	ui.setValue(LISTBOX_ORDERLIST,order,orders());
	ui.setValue(LISTBOX_INSTRUMENTS,instrument-1,instruments());
	ui.setValue(LISTBOX_SAMPLES,instrument-1,instruments());
}
