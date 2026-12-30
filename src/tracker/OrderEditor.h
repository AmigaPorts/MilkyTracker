#ifndef MILKYTRACKER_ORDER_EDITOR_H
#define MILKYTRACKER_ORDER_EDITOR_H

#include "XModule.h"
#include <algorithm>
#include <cstring>

namespace OrderEditor {
enum class Insert { Duplicate, Sequence, Clone };

inline bool insertAfter(XModule &m,int index,Insert operation)
{
	auto &h=m.header;
	if (index<0 || index>=h.ordnum || h.ordnum>=255) return false;
	const unsigned source=h.ord[index];
	unsigned target=source;
	if (operation!=Insert::Duplicate) {
		// Seq can bring an existing block back into the song. Clone must
		// always allocate beyond ALL stored blocks, even unsequenced ones.
		target=1u+*std::max_element(h.ord,h.ord+h.ordnum);
		if (operation==Insert::Clone) target=std::max<unsigned>(target,h.patnum);
		if (target>=MP_MAXPATTERNS) return false;
	}
	if (operation==Insert::Clone) {
		if (m.phead[target].patternData || !m.phead[target].copyFrom(m.phead[source])) return false;
		auto &marks=m.medHighlights;
		if (source<marks.size()) {
			if (target>=marks.size()) marks.resize(target+1);
			marks[target]=marks[source];
		} else m.clearHighlights(target);
		h.patnum=target+1;
	}
	std::memmove(h.ord+index+2,h.ord+index+1,h.ordnum-index-1);
	h.ord[index+1]=mp_ubyte(target);
	++h.ordnum;
	return true;
}

inline bool shorten(TXMHeader &h,int index)
{
	if (index<0 || index>=h.ordnum || h.ordnum<=1) return false;
	std::memmove(h.ord+index,h.ord+index+1,h.ordnum-index-1);
	--h.ordnum;
	if (h.restart>=h.ordnum) h.restart=h.ordnum-1;
	return true;
}
}
#endif
