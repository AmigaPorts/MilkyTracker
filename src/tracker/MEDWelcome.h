#ifndef TRACKER_MED_WELCOME_H
#define TRACKER_MED_WELCOME_H

#include "MEDPalette.h"

namespace MEDWelcome {
enum { Width=256, Height=108 };
unsigned pixel(int x,int y);

// Draw runs from the four-colour MilkyTracker artwork. The background
// belongs to the pattern control and has already been cleared.
template<class Fill>
void paint(Fill fill)
{
	static const MEDPalette::Pen pens[]={MEDPalette::Background,MEDPalette::Shadow,
	                                     MEDPalette::Face,MEDPalette::Text};
	for (int y=0;y<Height;++y) {
		int start=0;
		unsigned shade=0;
		for (int i=0;i<=Width;++i) {
			unsigned next=i==Width ? 0 : pixel(i,y);
			if (next==shade) continue;
			if (shade) fill(start,y,i-start,pens[shade]);
			start=i;
			shade=next;
		}
	}
}
}
#endif
