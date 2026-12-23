// MED operations on whole blocks and tracks. Independent of selection and UI.
#ifndef MILKYTRACKER_BLOCK_EDITOR_H
#define MILKYTRACKER_BLOCK_EDITOR_H

#include "XModule.h"
#include "MEDTrackMask.h"
#include <algorithm>
#include <cstring>
#include <new>
#include <vector>

namespace BlockEditor {
enum { MaxRows=256, MaxBlocks=256 };
enum class Structure { Append, Insert, RemoveLast, Delete, Split, Join };
// Enlarging one block raises the song channel count. Other blocks
// retain their own width, even when their storage has room for more.
inline unsigned trackCount(const TXMPattern &p,unsigned songChannels)
{
	const unsigned available=std::min<unsigned>(p.channum,songChannels);
	return p.medTracks ? std::min<unsigned>(p.medTracks,available) : available;
}
inline unsigned slotSize(const TXMPattern &p) { return 2+2*p.effnum; }
inline unsigned stride(const TXMPattern &p) { return p.channum*slotSize(p); }

inline void highlight(XModule &m,unsigned index,unsigned start,unsigned interval)
{
	if (index>=m.header.patnum) return;
	if (!interval) { m.clearHighlights(index); return; }
	unsigned rows=m.phead[index].rows;
	if (start>=rows) return;
	if (m.medHighlights.size()<=index) m.medHighlights.resize(index+1);
	auto &mask=m.medHighlights[index];
	mask.resize((rows+31)/32);
	for (unsigned r=start;r<rows;r+=interval) mask[r/32]^=mp_uint32(1)<<(r%32);
	// V4 hunk 6+$293a calls +$28a6 when a word becomes zero. Drop
	// the optional BlockInfo mask only if the other words are empty too.
	if (!mask[start/32] && std::none_of(mask.begin(),mask.end(),[](mp_uint32 word) { return word!=0; }))
		XModule::MEDMask().swap(mask);
}

class Clipboard
{
	std::vector<mp_ubyte> data;
	unsigned rows=0, channels=0, bytes=0;

public:
	enum Mode { Copy, Cut, Paste, Swap };
	void clear() { std::vector<mp_ubyte>().swap(data); }
	bool empty() const { return data.empty(); }

	// Programmed keys can capture part of a pattern, independently of
	// the shared CUT/COPY buffer. Paste is clipped at both block edges.
	bool capture(const TXMPattern &p,unsigned channel,unsigned row,unsigned width,unsigned height)
	{
		if (!p.patternData || !width || !height || channel>=p.channum || row>=p.rows ||
		    width>p.channum-channel || height>p.rows-row) return false;
		bytes=slotSize(p);
		rows=height;
		channels=width;
		data.resize(rows*channels*bytes);
		for (unsigned r=0;r<rows;++r)
			memcpy(data.data()+r*channels*bytes,p.patternData+(row+r)*stride(p)+channel*bytes,channels*bytes);
		return true;
	}

	bool place(TXMPattern &p,unsigned channel,unsigned row,unsigned width,bool effectsOnly=false,const MEDTrackMask *selected=nullptr) const
	{
		if (empty() || !p.patternData || slotSize(p)!=bytes || channel>=width || width>p.channum ||
		    row>=p.rows) return false;
		unsigned span=std::min(width-channel,channels);
		for (unsigned r=0;r<rows && r+row<p.rows;++r) {
			auto dest=p.patternData+(row+r)*stride(p)+channel*bytes;
			auto src=data.data()+r*channels*bytes;
			if (selected) {
				unsigned c=0;
				for (unsigned i=channel;i<width && i<selected->size() && c<span;++i)
					if ((*selected)[i]) memcpy(dest+(i-channel)*bytes,src+c++*bytes,bytes);
			} else if (effectsOnly) {
				for (unsigned c=0;c<span;++c)
					memcpy(dest+c*bytes+2,src+c*bytes+2,bytes-2);
			} else memcpy(dest,src,bytes*span);
		}
		return true;
	}

	const mp_ubyte *singleCell(unsigned &effects) const
	{
		if (empty() || rows!=1 || channels!=1) return NULL;
		effects=bytes/2-1;
		return data.data();
	}

	bool transfer(TXMPattern &p,unsigned first,unsigned width,Mode mode)
	{
		const unsigned size=slotSize(p), line=stride(p);
		const bool write=mode==Paste || mode==Swap;
		if (!p.patternData || !width || first>=p.channum || width>p.channum-first ||
		    (write && (empty() || bytes!=size))) return false;
		if (!write) {
			data.resize(p.rows*width*size);
			rows=p.rows;
			channels=width;
			bytes=size;
		}
		// SWAP exchanges only the intersection. A track-sized destination
		// must leave the other columns of a copied block in the buffer.
		const unsigned span=std::min(width,channels)*size;
		for (unsigned r=0;r<p.rows && r<rows;++r) {
			mp_ubyte *dest=p.patternData+r*line+first*size;
			mp_ubyte *buffer=data.data()+r*channels*size;
			if (mode==Swap) std::swap_ranges(dest,dest+span,buffer);
			else if (mode==Paste) memcpy(dest,buffer,span);
			else {
				memcpy(buffer,dest,span);
				if (mode==Cut) memset(dest,0,span);
			}
		}
		return true;
	}
};

inline bool shiftTrack(TXMPattern &p,unsigned channel,unsigned width,bool insert)
{
	if (!p.patternData || channel>=width || width>p.channum) return false;
	const unsigned size=slotSize(p), tail=(width-channel-1)*size;
	for (unsigned r=0;r<p.rows;++r) {
		mp_ubyte *start=p.patternData+r*stride(p)+channel*size;
		if (insert) memmove(start+size,start,tail);
		else memmove(start,start+size,tail);
		memset(start+(insert?0:tail),0,size);
	}
	return true;
}

enum RowEdit { Resize, InsertRow, RemoveRow, ExpandRows, ShrinkRows };
inline bool changeRows(TXMPattern &p,RowEdit op,unsigned row,unsigned value)
{
	if (!p.patternData || row>=p.rows) return false;
	unsigned rows=value;
	switch (op) {
	case ExpandRows:
		if (value<2 || value>MaxRows/p.rows) return false;
		rows=p.rows*value;
		break;
	case ShrinkRows:
		if (value<2 || p.rows%value) return false;
		rows=p.rows/value;
		break;
	case InsertRow: rows=p.rows+1; break;
	case RemoveRow: rows=p.rows-1; break;
	case Resize: break;
	}
	if (!rows || rows>MaxRows || rows==p.rows) return false;
	unsigned line=stride(p);
	mp_ubyte *out=new(std::nothrow) mp_ubyte[rows*line]();
	if (!out) return false;
	for (unsigned i=0;i<rows;++i) {
		unsigned src=i;
		switch (op) {
		case ExpandRows: if (i%value) continue; src=i/value; break;
		case ShrinkRows: src=i*value; break;
		case InsertRow: if (i==row) continue; if (i>row) --src; break;
		case RemoveRow: if (i>=row) ++src; break;
		case Resize: if (i>=p.rows) continue; break;
		}
		memcpy(out+i*line,p.patternData+src*line,line);
	}
	delete[] p.patternData;
	p.patternData=out;
	p.rows=rows;
	return true;
}

// TXMPattern assignment copies the notes. Move descriptor ownership instead.
inline void exchange(TXMPattern &a,TXMPattern &b)
{
	using std::swap;
	swap(a.len,b.len); swap(a.ptype,b.ptype); swap(a.rows,b.rows);
	swap(a.effnum,b.effnum); swap(a.channum,b.channum); swap(a.medTracks,b.medTracks);
	swap(a.medPages,b.medPages);
	swap(a.patdata,b.patdata); swap(a.patternData,b.patternData);
}

inline bool insert(XModule &m,unsigned index,const TXMPattern &model,unsigned rows,unsigned width)
{
	auto &h=m.header;
	if (h.patnum>=MaxBlocks || index>h.patnum || !rows || rows>MaxRows ||
	    !width || width>model.channum || m.phead[h.patnum].patternData) return false;
	TXMPattern blank={};
	blank.channum=model.channum;
	blank.medTracks=width;
	blank.medPages=model.medPages;
	blank.effnum=model.effnum;
	blank.rows=rows;
	blank.patternData=new(std::nothrow) mp_ubyte[rows*stride(blank)]();
	if (!blank.patternData) return false;
	for (unsigned i=h.patnum;i>index;--i) exchange(m.phead[i],m.phead[i-1]);
	exchange(m.phead[index],blank);
	if (index<m.medHighlights.size())
		m.medHighlights.insert(m.medHighlights.begin()+index,XModule::MEDMask());
	for (unsigned i=0;i<h.ordnum;++i) if (h.ord[i]>=index && h.ord[i]<h.patnum) ++h.ord[i];
	++h.patnum;
	return true;
}

inline bool remove(XModule &m,unsigned index)
{
	auto &h=m.header;
	if (h.patnum<=1 || index>=h.patnum) return false;
	TXMPattern removed={};
	exchange(removed,m.phead[index]);
	delete[] removed.patternData;
	for (unsigned i=index;i+1<h.patnum;++i) exchange(m.phead[i],m.phead[i+1]);
	if (index<m.medHighlights.size()) m.medHighlights.erase(m.medHighlights.begin()+index);
	for (unsigned i=0;i<h.ordnum;++i) if (h.ord[i] && h.ord[i]>=index) --h.ord[i];
	--h.patnum;
	return true;
}

inline bool split(XModule &m,unsigned index,unsigned row)
{
	if (index>=m.header.patnum) return false;
	TXMPattern &first=m.phead[index];
	if (!first.patternData || !row || row>=first.rows || first.rows>MaxRows ||
	    !insert(m,index,first,row,first.medTracks?first.medTracks:m.header.channum)) return false;
	TXMPattern &second=m.phead[index+1];
	const unsigned bytes=row*stride(first);
	memcpy(first.patternData,second.patternData,bytes);
	second.rows-=row;
	memmove(second.patternData,second.patternData+bytes,second.rows*stride(second));
	m.clearHighlights(index+1);
	return true;
}

inline bool join(XModule &m,unsigned index)
{
	if (index>=m.header.patnum || index+1>=m.header.patnum) return false;
	TXMPattern &p=m.phead[index], &next=m.phead[index+1];
	const unsigned offset=p.rows*stride(p);
	if (!next.patternData || next.effnum!=p.effnum || next.channum!=p.channum ||
	    !changeRows(p,Resize,0,p.rows+next.rows)) return false;
	memcpy(p.patternData+offset,next.patternData,next.rows*stride(next));
	p.medPages=std::max(p.medPages,next.medPages);
	p.medTracks=p.medTracks && next.medTracks ? std::max(p.medTracks,next.medTracks) : 0;
	m.clearHighlights(index);
	return remove(m,index+1);
}
}
#endif
