#include "CompactTracker.h"
#include "MEDRangeOps.h"

using namespace TrackerActions;

namespace {
// Keep periods in their original MOD units and retain both instrument
// nibbles when replacing the single effect column.
struct MODCells {
	const CompactMOD &song;
	int order;
	CompactMOD::Cell cell(int x,int y) const { return song.cell(order,y,x); }
	MEDRange::Note note(int x,int y) const {
		const auto c=cell(x,y);
		return {int(c.period()),int(c.instrument())};
	}
	int period(MEDRange::Note n) const { return n.pitch; }
	int instrumentLevel(MEDRange::Note n) const {
		return n.instrument ? song.sample(n.instrument).volume : 64;
	}
	bool empty(int x,int y) const {
		auto p=cell(x,y).data;
		return !(p[0]|p[1]|p[2]|p[3]);
	}
	int volume(int x,int y) const {
		const auto c=cell(x,y);
		return c.effect()==12 ? int(std::min(64u,c.param())) : -1;
	}
	void setNote(int x,int y,MEDRange::Note n) const { cell(x,y).note(n.pitch,n.instrument); }
	void setVolume(int x,int y,int value) const { setEffect(x,y,12,value); }
	void setEffect(int x,int y,int command,int value) const {
		auto p=cell(x,y).data;
		p[2]=(p[2]&0xf0)|command;
		p[3]=value;
	}
};
}

bool CompactTracker::allocateClip(unsigned width,unsigned rows)
{
	// A failed allocation must preserve both the source and old clipboard.
	if (width*rows!=clipWidth*clipRows) {
		auto *buffer=static_cast<unsigned char *>(std::malloc(width*rows));
		if (!buffer) return false;
		clipboard.reset(buffer);
	}
	clipWidth=width;
	clipRows=rows;
	return true;
}

void CompactTracker::clearSelection()
{
	range.firstTrack=range.lastTrack=range.firstRow=range.lastRow=-1;
	anchorTrack=anchorRow=-1;
}

bool CompactTracker::point(int track,int line,bool extend)
{
	if (playing || track<0 || track>=channels() || line<0 || line>=rows(order)) return false;
	cancelChord();
	if (extend) {
		if (anchorTrack<0) { anchorTrack=channel; anchorRow=row; }
		range.firstTrack=std::min(anchorTrack,track);
		range.lastTrack=std::max(anchorTrack,track);
		range.firstRow=std::min(anchorRow,line);
		range.lastRow=std::max(anchorRow,line);
	} else anchorTrack=anchorRow=-1;
	channel=track;
	row=line;
	return true;
}

void CompactTracker::input(int note,int source)
{
	if (imported || !editing || playing || note<0 || note>=24) return;
	song.cell(order,row,channel).note(song.period(note+12*octave),instrument);
	dirty=true;
	if (range.chord && source>=0) {
		const int start=chordKeys.press(source,channel);
		channel=MEDRange::nextTrack(MEDTrackMask(range.selected),song.channels,channel,start);
	} else row=(row+step)%64;
}

bool CompactTracker::release(int source)
{
	const int first=chordKeys.release(source);
	if (first<0 || !editing || playing) return false;
	if (range.reset) channel=first;
	row=(row+step)%64;
	return true;
}

bool CompactTracker::rangeCommand(int id)
{
	return (id>=RangeTrack0 && id<=ChordReset) || id==ToggleChord;
}

const char *CompactTracker::editRange(Action a,int value)
{
	if (a>=RangeTrack0 && a<=RangeTrack15) {
		range.selected^=1u<<(a-RangeTrack0);
		return nullptr;
	}
	switch (a) {
	case RangeSet: range.selected=0xffff; return nullptr;
	case RangeClearTracks: range.selected=0; return nullptr;
	case ChordMode: case ToggleChord: cancelChord(); range.chord=!range.chord; return nullptr;
	case ChordReset: range.reset=!range.reset; return nullptr;
	case EchoDistance: range.distance=MEDRangeView::echoValue(a,value); return nullptr;
	case EchoMinimum: range.minimum=MEDRangeView::echoValue(a,value); return nullptr;
	case RangeCancel: clearSelection(); return nullptr;
	case RangeSelectTrack: case RangeSelectBlock:
		if (playing) return "Stop playback to select";
		anchorTrack=anchorRow=-1;
		range.firstTrack=a==RangeSelectTrack ? channel : 0;
		range.lastTrack=a==RangeSelectTrack ? channel : song.channels-1;
		range.firstRow=0;
		range.lastRow=63;
		return nullptr;
	default: break;
	}
	if (playing) return "Stop playback to edit";
	const bool slide=a>=RangeSlide1 && a<=RangeSlideVolume;
	if ((slide || a==RangeEcho) && !editing) return "Enable editing first";
	const unsigned stride=song.channels*4;
	const MODCells cells={song,order};
	using Region=BlockEditor::BlockTransfer;
	using Mode=BlockEditor::TransferMode;
	if (a==RangePaste || a==RangePasteSelected) {
		if (!clipboard) return "Buffer empty";
		Region dest={song.cell(order,row,channel).data,unsigned(64-row),stride-4*channel,stride};
		if (a==RangePasteSelected) {
			if (!dest.pasteSelected(clipboard.get(),clipRows,clipWidth,4,channel,MEDTrackMask(range.selected)))
				return "No selected destination";
		} else dest.transfer({clipboard.get(),clipRows,clipWidth,clipWidth},Mode::Paste);
	} else if (slide) {
		if (!MEDRange::slide(cells,channel,row,64,speed-1,MEDRange::Slide(a-RangeSlide1)))
			return "Check slide endpoints";
	} else {
		const MEDRange::Selection s={range.firstTrack,range.firstRow,range.lastTrack,range.lastRow};
		if (!s.valid(song.channels,64)) return "Select a track, block or range";
		Region region={song.cell(order,s.top,s.left).data,unsigned(s.bottom-s.top+1),
		               4u*(s.right-s.left+1),stride};
		switch (a) {
		case RangeCopy: case RangeCut:
			if (!allocateClip(region.width,region.rows)) return "No RAM for buffer";
			region.transfer({clipboard.get(),clipRows,clipWidth,clipWidth},a==RangeCut ? Mode::Cut : Mode::Copy);
			clearSelection();
			if (a==RangeCopy) return nullptr;
			break;
		case RangeClear: region.clear(); clearSelection(); break;
		case RangeSpread2: case RangeSpread3: case RangeSpread4:
			region.width=stride-4*s.left;
			if (!MEDRange::spread(region,4,2+a-RangeSpread2)) return "No track to the right";
			break;
		case RangeEcho:
			if (!MEDRange::echo(cells,s,range.distance,range.minimum)) return "No space for echo";
			break;
		default: return "Unknown range command";
		}
	}
	dirty=true;
	return nullptr;
}
