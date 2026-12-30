// MED rectangular edits and cursor-based slide generators. Callers wrap
// each mutating operation in a single PatternEditor undo transaction.
#ifndef MILKYTRACKER_MED_RANGE_H
#define MILKYTRACKER_MED_RANGE_H

#include "BlockEditor.h"
#include "PlayerSTD.h"
#include "MEDRangeOps.h"

namespace MEDRange {
inline mp_ubyte *cell(TXMPattern &p,int track,int row)
{
	return p.patternData+row*BlockEditor::stride(p)+track*BlockEditor::slotSize(p);
}

inline bool clear(TXMPattern &p,const Selection &s)
{
	if (!p.patternData || !s.valid(p.channum,p.rows)) return false;
	BlockEditor::BlockTransfer region={cell(p,s.left,s.top),unsigned(s.bottom+1-s.top),
	                                   (s.right+1-s.left)*BlockEditor::slotSize(p),BlockEditor::stride(p)};
	region.clear();
	return true;
}

inline bool spread(TXMPattern &p,const Selection &s,int tracks,int count)
{
	if (!p.patternData || tracks>p.channum || !s.valid(tracks,p.rows)) return false;
	const unsigned bytes=BlockEditor::slotSize(p);
	return spread({cell(p,s.left,s.top),unsigned(s.bottom+1-s.top),(tracks-s.left)*bytes,
	               BlockEditor::stride(p)},bytes,count);
}

inline const TXMSample *sample(const XModule &m,int id,int note)
{
	if (id<1 || id>m.header.insnum || !m.instr[id-1].samp) return nullptr;
	const unsigned index=m.instr[id-1].snum[std::min(95,std::max(0,note-1))];
	return index<m.header.smpnum ? &m.smp[index] : nullptr;
}

inline int volume(const TXMPattern &p,const mp_ubyte *slot)
{
	for (int i=0;i<p.effnum;++i)
		if (slot[2+2*i]==12) return (slot[3+2*i]*64+127)/255;
	return -1;
}

inline void setVolume(const TXMPattern &p,mp_ubyte *slot,int value)
{
	int index=2*p.effnum;
	for (int i=0;i<p.effnum;++i)
		if (slot[2+2*i]==12) { index=2+2*i; break; }
	slot[index]=12;
	slot[index+1]=XModule::vol64to255(value);
}

struct EditorCells {
	const XModule &m;
	TXMPattern &p;
	int current;

	Note note(int x,int y) const {
		const auto *slot=cell(p,x,y);
		return {slot[0]<=XModule::NOTE_LAST ? slot[0] : 0,slot[1]};
	}
	int period(Note n) const {
		const auto *s=sample(m,n.instrument?n.instrument:current,n.pitch);
		return PlayerSTD::slidePeriod(n.pitch,s?s->relnote:0,s?s->finetune:0,m.header.freqtab&1);
	}
	int instrumentLevel(Note n) const {
		const auto *s=sample(m,n.instrument,n.pitch);
		return s ? (s->vol*64+127)/255 : 64;
	}
	bool empty(int x,int y) const {
		const auto *slot=cell(p,x,y);
		return std::none_of(slot,slot+BlockEditor::slotSize(p),[](mp_ubyte b){ return b!=0; });
	}
	int volume(int x,int y) const { return MEDRange::volume(p,cell(p,x,y)); }
	void setVolume(int x,int y,int value) const { MEDRange::setVolume(p,cell(p,x,y),value); }
	void setNote(int x,int y,Note n) const {
		auto *slot=cell(p,x,y);
		slot[0]=n.pitch;
		slot[1]=n.instrument;
	}
	void setEffect(int x,int y,int command,int value) const {
		auto *effect=cell(p,x,y)+2*p.effnum;
		effect[0]=command;
		effect[1]=value;
	}
};

inline bool echo(const XModule &m,TXMPattern &p,const Selection &s,int distance,int minimum)
{
	if (!p.patternData || !p.effnum || !s.valid(p.channum,p.rows)) return false;
	return echo(EditorCells{m,p,0},s,distance,minimum);
}

inline bool slide(const XModule &m,TXMPattern &p,int track,int row,int current,Slide mode)
{
	if (!p.patternData || !p.effnum || track<0 || track>=p.channum || row<0 || row>=p.rows) return false;
	const int ticks=int(m.header.tempo)-(m.header.med.slideFirstTick?0:1);
	return slide(EditorCells{m,p,current},track,row,p.rows,ticks,mode);
}
}
#endif
