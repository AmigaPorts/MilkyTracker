// One bar of the MED notation editor. Pitch and visibility here are for
// display only. All writes go through the pattern editor's undo transaction.
#ifndef MILKYTRACKER_MEDSCORE_H
#define MILKYTRACKER_MEDSCORE_H

#include "BlockEditor.h"
#include <string>

namespace MEDScore {
enum Tool { Replace, Insert, Delete };
struct PrintOptions {
	bool header,notes,text,toFile,feed,all;
	int first,last;
	bool valid(int blocks) const {
		if (!notes && !text) return header;
		return blocks>0 && (all || (first>=0 && first<=last && last<blocks));
	}
	std::string destination(const std::string &name) const {
		if (!toFile) return "PRT:";
		if (name.empty()) return {};
		const std::string suffix=notes ? ".html" : ".txt";
		if (name.size()>=suffix.size()) {
			std::string end=name.substr(name.size()-suffix.size());
			for (char &c:end) if (c>='A' && c<='Z') c+='a'-'A';
			if (end==suffix) return name;
		}
		return name+suffix;
	}
};
struct Settings {
	PrintOptions print;
	MEDNotation notation;
	int preset, duration;
	bool numbers, rest;
	Tool tool;
};
struct Event {
	enum { TieIn=1, TieOut=2 };
	unsigned char note, instrument, length, ties;
	// Sort on the played pitch before notation transpose and octave folding.
	unsigned char sourceNote;
	bool shorterThanQuarter;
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
		if (note<1 || note>52) return None;
		// Spelling a top D sharp as E flat puts it above the mouse
		// entry range. Index by natural pitch, independent of clipping.
		const bool change=ordinate(note,false)!=ordinate(note,true);
		const int natural=change ? note+(flats ? 1 : -1) : note;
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
// A Hold instrument requires an instrument number on each additional
// row. Both a live synth and a sample with a MED envelope can use Hold.
inline bool hasHold(const XModule &m,unsigned instrument)
{
	if (!instrument || instrument>63 || instrument>m.header.insnum) return false;
	const int i=m.instr[instrument-1].snum[0];
	if (i<0 || i>=m.header.smpnum) return false;
	const auto &sample=m.smp[i];
	if (m.medBank)
		if (const auto *program=m.medBank->find(instrument,sample)) return program->hold!=0;
	const auto &gate=m.header.med.sampleGate[instrument-1];
	return gate.hold && sample.venvnum && sample.venvnum<=m.numVEnvs &&
	       gate.matches(m.venvs[sample.venvnum-1]);
}

inline void read(Bar &bar,const Settings &settings,const TXMPattern &p,int row,int tracks,const XModule &m)
{
	const auto &n=settings.notation;
	bar={};
	if (!p.patternData || row<0 || row>=p.rows) return;
	bar.first=row/n.rows()*n.rows();
	bar.count=std::min(n.rows(),p.rows-bar.first);
	const int stride=BlockEditor::stride(p);
	const int end=bar.first+bar.count;
	for (int ch=0;ch<MEDNotation::Tracks && ch<tracks && ch<p.channum;++ch) {
		if (n.visibility(settings.preset,ch)==MEDNotation::Hidden) continue;
		auto cell=[&](int r) { return p.patternData+r*stride+ch*BlockEditor::slotSize(p); };
		for (int r=bar.first;r<end;) {
			const auto *slot=cell(r);
			const auto *source=slot;
			// Hunk 36+$676 looks back within this block only. A cut,
			// hidden note or released Hold must not resurrect an older note.
			if (r==bar.first && !slot[0] && !n.hidden(slot[1])) {
				for (int prev=r-1;prev>=0;--prev) {
					const auto *candidate=cell(prev);
					if (!candidate[0]) continue;
					if (candidate[0]<XModule::NOTE_OFF &&
					    (slot[1] || !hasHold(m,candidate[1]))) source=candidate;
					break;
				}
			}
			auto &event=bar.notes[ch][r-bar.first];
			event.instrument=slot[1];
			if (source[0] && source[0]<XModule::NOTE_OFF && !n.hidden(source[1])) {
				event.sourceNote=source[0];
				int key=source[0]-base(m.header)+n.transpose(source[1]);
				// Display outlying pitches in the nearest visible octave.
				while (key>52) key-=12;
				while (key<1) key+=12;
				event.note=key;
				if (source!=slot) event.ties=Event::TieIn;
			} else if (slot[0]>=XModule::NOTE_OFF) event.note=XModule::NOTE_CUT;

			// +$5f4 counts to the next attack or FFF. At a bar line
			// distinguish an actual short note from the tail of a long one.
			const bool hold=hasHold(m,slot[1]);
			int next=r+1;
			const int limit=std::min(int(p.rows),std::max(end+1,r+4));
			while (next<limit) {
				const auto *following=cell(next);
				if (following[0] || (hold && !following[1])) break;
				++next;
			}
			if (next>end && event.note && event.note<XModule::NOTE_OFF) event.ties|=Event::TieOut;
			event.shorterThanQuarter=next-r<4;
			event.length=std::min(next,end)-r;
			r=next;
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
