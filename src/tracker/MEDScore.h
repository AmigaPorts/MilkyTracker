// One bar of the MED notation editor. Pitch and visibility here are for
// display only. All writes go through the pattern editor's undo transaction.
#ifndef MILKYTRACKER_MEDSCORE_H
#define MILKYTRACKER_MEDSCORE_H

#include "BlockEditor.h"

namespace MEDScore {
enum Tool { Replace, Insert, Delete };
struct Settings {
	MEDNotation notation;
	int preset, duration;
	bool numbers, rest;
	Tool tool;
};
struct Event {
	unsigned char note, instrument, length;
};
struct Bar {
	Event notes[MEDNotation::Tracks][16];
	int first, count;
};
inline int base(const TXMHeader &header)
{
	return header.med.noteOffset ? header.med.noteOffset : 36;
}
inline int column(int rows,int x)
{
	x-=120+(rows==12?32:0);
	return x<0 || x>=32*rows ? -1 : x/32;
}
inline int pitch(int y)
{
	if (y<85 || y>143) return 0;
	static const int notes[]={0,2,4,5,7,9,11};
	int delta=143-y, step=delta/2;
	return 1+(step/7)*12+notes[step%7]+(delta&1);
}
inline int ordinate(int note,bool flats)
{
	static const int positions[]={0,0,1,1,2,3,3,4,4,5,5,6};
	if (note<1 || note>63) return -1;
	--note;
	int n=note%12;
	int step=positions[n]+7*(note/12);
	if (flats && n && positions[n]==positions[n-1]) ++step;
	return 143-2*step;
}
// One accidental state per written pitch, shared across parts. The
// signature initializes each octave again at the start of a measure.
class Accidentals
{
	bool altered[64];
	bool flats;
public:
	enum Mark { None, Natural, Sharp, Flat };
	explicit Accidentals(const MEDNotation &n) : altered{},flats(n.flag(MEDNotation::Flats))
	{
		static const int order[2][6]={{5,0,7,2,9,4},{11,4,9,2,7,0}};
		for (int i=0;i<n.signature();++i)
			for (int k=order[flats][i];k<64;k+=12) altered[k]=true;
	}
	Mark apply(int note)
	{
		int y=ordinate(note,flats);
		if (y<85 || y>143) return None;
		int natural=pitch(y);
		bool change=natural!=note;
		if (altered[natural-1]==change) return None;
		altered[natural-1]=change;
		return change ? (flats ? Flat : Sharp) : Natural;
	}
};
inline int duration(const TXMPattern &p,int channel,int row)
{
	const int stride=BlockEditor::stride(p);
	auto *slot=p.patternData+stride*row+channel*BlockEditor::slotSize(p);
	int length=1;
	while (row+length<p.rows && !slot[length*stride]) ++length;
	return length;
}
inline void read(Bar &bar,const Settings &settings,const TXMPattern &p,int row,int tracks,int offset)
{
	const auto &n=settings.notation;
	bar={};
	bar.first=row/n.rows()*n.rows();
	bar.count=std::min(n.rows(),p.rows-bar.first);
	if (!p.patternData) return;
	for (int ch=0;ch<MEDNotation::Tracks && ch<tracks && ch<p.channum;++ch) {
		if (n.visibility(settings.preset,ch)==MEDNotation::Hidden) continue;
		for (int j=0;j<bar.count;++j) {
			auto *slot=p.patternData+(bar.first+j)*BlockEditor::stride(p)+ch*BlockEditor::slotSize(p);
			if (!slot[0] || n.hidden(slot[1])) continue;
			int key=slot[0]>120 ? XModule::NOTE_CUT : slot[0]-offset+n.transpose(slot[1]);
			if (key<1 || (key>63 && key!=XModule::NOTE_CUT)) continue;
			auto &event=bar.notes[ch][j];
			event.note=key;
			event.instrument=slot[1];
			event.length=std::min(bar.count-j,duration(p,ch,bar.first+j));
		}
	}
}

// Insert and delete shift only the selected part. Leave other tracks and
// effects outside the affected rows in their original positions.
inline bool write(TXMPattern &p,int row,int ch,int key,int instrument,int length,Tool tool)
{
	if (!p.patternData || ch<0 || ch>=p.channum || row<0 || row>=p.rows ||
	    length<1 || length>31 || key<1 || key>XModule::NOTE_CUT || instrument<0 || instrument>255)
		return false;
	const int stride=BlockEditor::stride(p), bytes=BlockEditor::slotSize(p);
	auto *slot=p.patternData+row*stride+ch*bytes;
	const int remaining=p.rows-row;
	if (tool==Delete) {
		length=duration(p,ch,row);
		for (int i=0;i<remaining;++i) {
			if (i+length<remaining) memcpy(slot+i*stride,slot+(i+length)*stride,bytes);
			else memset(slot+i*stride,0,bytes);
		}
		if (!slot[0]) slot[0]=XModule::NOTE_CUT;
		return true;
	}
	if (tool==Insert) {
		for (int i=remaining-1;i>=length;--i)
			memcpy(slot+i*stride,slot+(i-length)*stride,bytes);
		for (int i=0;i<std::min(length,remaining);++i) memset(slot+i*stride,0,bytes);
	}
	// V4 hunk 36+$136a. A rest ends the preceding sound and runs
	// up to the next pitched event. Avoid redundant stops in a rest.
	if (key==XModule::NOTE_CUT) {
		bool stopped=false;
		for (int i=1;i<=row;++i) {
			auto *prev=slot-i*stride;
			if (prev[0] && prev[0]<=120) break;
			if (prev[0] || prev[1]) { stopped=true; break; }
		}
		slot[0]=stopped ? 0 : XModule::NOTE_CUT;
		slot[1]=0;
		for (int i=1;i<remaining;++i) {
			auto *next=slot+i*stride;
			if (next[0] && next[0]<=120) break;
			next[0]=next[1]=0;
		}
		return true;
	}
	// +$13ba..1442 replaces the whole span, preserving other commands.
	// MED FFF is represented by NOTE_CUT in the editor's note column.
	slot[0]=key;
	slot[1]=instrument;
	for (int i=1;i<std::min(length,remaining);++i) {
		auto *next=slot+i*stride;
		next[0]=next[1]=0;
	}
	if (length<remaining && !slot[length*stride]) slot[length*stride]=XModule::NOTE_CUT;
	return true;
}
}
#endif
