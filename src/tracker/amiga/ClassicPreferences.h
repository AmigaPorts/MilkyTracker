#ifndef MILKYTRACKER_CLASSIC_PREFERENCES_H
#define MILKYTRACKER_CLASSIC_PREFERENCES_H

#include "MUIInterface.h"
#include <cstdio>

namespace MUIInterface {
// A private, versioned byte record. Never serialize a native struct, pointers,
// transient selection state, or the document's MED colour table.
namespace ClassicPreferences {
using MEDPreferences::Layout;
enum { Size=8+MEDPreferences::EditorSize };

inline void encode(unsigned char *data,const ClassicOptions &o,const Preferences &p,const EditView &e,int spacing,const bool *effects,
                   Layout layout=Layout::Classic)
{
	data[0]='M'; data[1]='T'; data[2]=layout==Layout::Standard ? 'S' : 'C'; data[3]=1;
	MEDPreferences::encode(data[4],data+8,o,e,spacing,effects,layout);
	data[5]=p.follow | p.wrap<<1 | p.medKeys<<2 | p.playback<<3;
	data[6]=p.octave;
	data[7]=p.step;
}

inline bool decode(const unsigned char *data,ClassicOptions &o,Preferences &p,EditView &e,int &spacing,bool *effects,
                   Layout layout=Layout::Classic)
{
	if (data[0]!='M' || data[1]!='T' || data[2]!=(layout==Layout::Standard ? 'S' : 'C') || data[3]!=1 ||
	    (data[5]>>3)>4 || data[6]>9 || data[7]>16 ||
	    !MEDPreferences::decode(data[4],data+8,o,e,spacing,effects,layout)) return false;
	p.follow=data[5]&1; p.wrap=data[5]&2; p.medKeys=data[5]&4; p.playback=data[5]>>3;
	p.octave=data[6]; p.step=data[7];
	return true;
}

inline const char *path(Layout layout)
{
	return layout==Layout::Standard ? "ENVARC:milkytracker-standard.prefs" : "ENVARC:milkytracker-classic.prefs";
}

inline bool save(const ClassicOptions &o,const Preferences &p,const EditView &e,int spacing,const bool *effects,
                 Layout layout)
{
	unsigned char data[Size];
	encode(data,o,p,e,spacing,effects,layout);
	FILE *f=fopen(path(layout),"wb");
	if (!f) return false;
	bool ok=fwrite(data,1,Size,f)==Size;
	return fclose(f)==0 && ok;
}

inline void load(ClassicOptions &o,Preferences &p,EditView &e,int &spacing,bool *effects,
                 Layout layout)
{
	unsigned char data[Size+1];
	FILE *f=fopen(path(layout),"rb");
	if (!f) return;
	if (fread(data,1,sizeof(data),f)==Size) decode(data,o,p,e,spacing,effects,layout);
	fclose(f);
}
}
}
#endif
