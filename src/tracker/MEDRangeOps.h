#ifndef MILKYTRACKER_MED_RANGE_OPS_H
#define MILKYTRACKER_MED_RANGE_OPS_H

#include "BlockTransfer.h"
#include "MEDTrackMask.h"
#include <algorithm>
#include <cstdlib>

namespace MEDRange {
struct Selection {
	int left,top,right,bottom;
	bool valid(int tracks,int rows) const {
		return left>=0 && top>=0 && right>=left && bottom>=top && right<tracks && bottom<rows;
	}
};

inline int nextTrack(const MEDTrackMask &selected,int tracks,int current,int start)
{
	if (tracks<1 || unsigned(tracks)>selected.size()) return current;
	for (int n=1;n<=tracks;++n) {
		const int x=(current+n)%tracks;
		if (x==start || selected[x]) return x;
	}
	return current;
}

// A raw cell is four bytes in a MOD and can have several effect columns
// in the full editor. Copy whole cells when distributing a track.
inline bool spread(BlockEditor::BlockTransfer region,unsigned bytes,int count)
{
	count=std::min(count,int(region.width/bytes));
	if (count<2) return false;
	for (unsigned r=0;r<region.rows;++r) {
		const unsigned offset=r%count;
		if (!offset) continue;
		auto *src=region.start+r*region.stride;
		std::memcpy(src+offset*bytes,src,bytes);
		std::memset(src,0,bytes);
	}
	return true;
}

struct Note { int pitch,instrument; };
enum Slide { Tone, Pitch, Volume };

// The storage adapter supplies the note representation, period and effect
// columns. Both editors use the same cursor rules and rounding.
template<class Cells>
bool echo(const Cells &cells,const Selection &s,int distance,int minimum)
{
	if (distance<1 || minimum<1 || distance>s.bottom-s.top) return false;
	bool changed=false;
	for (int x=s.left;x<=s.right;++x)
	for (int y=s.top;y+distance<=s.bottom;++y) {
		auto note=cells.note(x,y);
		if (!note.pitch) continue;
		int level=cells.volume(x,y);
		if (level<0) level=cells.instrumentLevel(note);
		// New repeats become sources. Even an effect alone blocks a repeat.
		level/=2;
		if (level<minimum || !cells.empty(x,y+distance)) continue;
		cells.setNote(x,y+distance,note);
		cells.setVolume(x,y+distance,level);
		changed=true;
	}
	return changed;
}

template<class Cells>
bool slide(const Cells &cells,int track,int row,int rows,int ticks,Slide mode)
{
	auto endpoint=[&](int r) {
		return mode==Volume ? cells.volume(track,r)>=0 : cells.note(track,r).pitch!=0;
	};
	int first=mode==Tone ? row-1 : row;
	int last=mode==Pitch ? row+1 : row;
	while (first>=0 && !endpoint(first)) --first;
	while (last<rows && !endpoint(last)) ++last;
	if (first<0 || last>=rows || first>=last) return false;
	if (mode==Volume) {
		const int start=cells.volume(track,first),step=(cells.volume(track,last)-start)*100/(last-first);
		for (int r=first+1;r<last;++r)
			cells.setVolume(track,r,(start*100+(r-first)*step+50)/100);
		return last>first+1;
	}

	if (ticks<=0) return false;
	const auto dst=cells.note(track,last);
	const int difference=cells.period(cells.note(track,first))-cells.period(dst);
	if (!difference) return false;
	// Tone portamento moves the destination note to the first nonzero 3xx.
	// 1xx/2xx keep both endpoints. Accumulate in 8-bit fixed point so
	// rounding errors are redistributed over the following rows.
	const int end=mode==Pitch ? last-1 : last;
	const int step=std::abs(difference)*256/(end-row+1);
	const int tickSize=ticks*256;
	int moved=0;
	bool target=false;
	if (mode==Tone) cells.setNote(track,last,{0,0});
	for (int r=row;r<=end;++r) {
		const int remaining=(r-row+1)*step-moved;
		int rate=(remaining+tickSize/2)/tickSize;
		if (mode==Tone && r==end && remaining>0) rate=(remaining+tickSize-1)/tickSize;
		rate=std::min(255,std::max(0,rate));
		moved+=rate*tickSize;
		if (mode==Tone && rate && !target) {
			cells.setNote(track,r,dst);
			target=true;
		}
		cells.setEffect(track,r,rate ? (mode==Tone ? 3 : difference>0 ? 1 : 2) : 0,rate);
	}
	return true;
}
}
#endif
