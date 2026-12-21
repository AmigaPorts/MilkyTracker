// MED rectangular edits and cursor-based slide generators. Callers wrap
// each mutating operation in a single PatternEditor undo transaction.
#ifndef MILKYTRACKER_MED_RANGE_H
#define MILKYTRACKER_MED_RANGE_H

#include "BlockEditor.h"
#include "PlayerSTD.h"

namespace MEDRange {
struct Selection
{
	int left,top,right,bottom;
	bool valid(int tracks,int rows) const
	{
		return left>=0 && top>=0 && right>=left && bottom>=top && right<tracks && bottom<rows;
	}
};

inline mp_ubyte *cell(TXMPattern &p,int track,int row)
{
	return p.patternData+row*BlockEditor::stride(p)+track*BlockEditor::slotSize(p);
}

inline bool clear(TXMPattern &p,const Selection &s)
{
	if (!p.patternData || !s.valid(p.channum,p.rows)) return false;
	for (int y=s.top;y<=s.bottom;++y)
		memset(cell(p,s.left,y),0,(s.right+1-s.left)*BlockEditor::slotSize(p));
	return true;
}

// The destination advances on every row, including empty source rows.
inline bool spread(TXMPattern &p,const Selection &s,int tracks,int count)
{
	if (!p.patternData || tracks>p.channum || !s.valid(tracks,p.rows)) return false;
	count=std::min(count,tracks-s.left);
	if (count<2) return false;
	for (int y=s.top;y<=s.bottom;++y) {
		const int offset=(y-s.top)%count;
		if (!offset) continue;
		auto *src=cell(p,s.left,y);
		memcpy(cell(p,s.left+offset,y),src,BlockEditor::slotSize(p));
		memset(src,0,BlockEditor::slotSize(p));
	}
	return true;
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

inline bool echo(const XModule &m,TXMPattern &p,const Selection &s,int distance,int minimum)
{
	if (!p.patternData || !p.effnum || !s.valid(p.channum,p.rows) || distance<1 || minimum<1) return false;
	bool changed=false;
	for (int x=s.left;x<=s.right;++x)
	for (int y=s.top;y+distance<=s.bottom;++y) {
		const auto *src=cell(p,x,y);
		if (!src[0] || src[0]>XModule::NOTE_LAST) continue;
		int level=volume(p,src);
		if (level<0) {
			const auto *instrument=sample(m,src[1],src[0]);
			level=instrument ? (instrument->vol*64+127)/255 : 64;
		}
		// Each newly written note can produce the next repeat. An occupied
		// cell stops that chain, even if it contains only an effect.
		level/=2;
		if (level<minimum) continue;
		auto *dst=cell(p,x,y+distance);
		if (std::any_of(dst,dst+BlockEditor::slotSize(p),[](mp_ubyte b){ return b!=0; })) continue;
		dst[0]=src[0];
		dst[1]=src[1];
		setVolume(p,dst,level);
		changed=true;
	}
	return changed;
}

enum Slide { Tone, Pitch, Volume };

inline int period(const XModule &m,const mp_ubyte *slot,int current)
{
	const auto *s=sample(m,slot[1]?slot[1]:current,slot[0]);
	return PlayerSTD::slidePeriod(slot[0],s?s->relnote:0,s?s->finetune:0,m.header.freqtab&1);
}

inline bool slide(const XModule &m,TXMPattern &p,int track,int row,int current,Slide mode)
{
	if (!p.patternData || !p.effnum || track<0 || track>=p.channum || row<0 || row>=p.rows) return false;
	auto endpoint=[&](int r) {
		const auto *slot=cell(p,track,r);
		return mode==Volume ? volume(p,slot)>=0 : slot[0] && slot[0]<=XModule::NOTE_LAST;
	};
	int first=mode==Tone ? row-1 : row;
	int last=mode==Pitch ? row+1 : row;
	while (first>=0 && !endpoint(first)) --first;
	while (last<p.rows && !endpoint(last)) ++last;
	if (first<0 || last>=p.rows || first>=last) return false;
	const auto *src=cell(p,track,first);
	auto *dst=cell(p,track,last);
	if (mode==Volume) {
		const int start=volume(p,src),step=(volume(p,dst)-start)*100/(last-first);
		for (int r=first+1;r<last;++r)
			setVolume(p,cell(p,track,r),(start*100+(r-first)*step+50)/100);
		return last>first+1;
	}

	const int ticks=int(m.header.tempo)-(m.header.med.slideFirstTick?0:1);
	if (ticks<=0) return false;
	const int difference=period(m,src,current)-period(m,dst,current);
	if (!difference) return false;
	// Tone portamento moves the destination note to the first nonzero 3xx.
	// 1xx/2xx keep both endpoints. Accumulate in 8-bit fixed point so
	// rounding errors are redistributed over the following rows.
	const int end=mode==Pitch ? last-1 : last;
	const int step=std::abs(difference)*256/(end-row+1);
	const int tickSize=ticks*256;
	int moved=0;
	bool target=false;
	const mp_ubyte note=dst[0],id=dst[1];
	if (mode==Tone) dst[0]=dst[1]=0;
	for (int r=row;r<=end;++r) {
		const int remaining=(r-row+1)*step-moved;
		int rate=(remaining+tickSize/2)/tickSize;
		if (mode==Tone && r==end && remaining>0) rate=(remaining+tickSize-1)/tickSize;
		rate=std::min(255,std::max(0,rate));
		moved+=rate*tickSize;
		auto *slot=cell(p,track,r);
		if (mode==Tone && rate && !target) {
			slot[0]=note;
			slot[1]=id;
			target=true;
		}
		slot[2*p.effnum]=rate ? (mode==Tone ? 3 : difference>0 ? 1 : 2) : 0;
		slot[2*p.effnum+1]=rate;
	}
	return true;
}

inline int nextTrack(const MEDTrackMask &selected,int tracks,int current,int start)
{
	if (tracks<1 || unsigned(tracks)>selected.size()) return current;
	for (int n=1;n<=tracks;++n) {
		const int x=(current+n)%tracks;
		if (x==start || selected[x]) return x;
	}
	return current;
}
}
#endif
