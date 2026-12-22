#ifndef MILKYTRACKER_CLASSIC_PREFERENCES_H
#define MILKYTRACKER_CLASSIC_PREFERENCES_H

#include "MUIInterface.h"
#include <cstdio>

namespace MUIInterface {
// A private, versioned byte record. Never serialize a native struct, pointers,
// transient selection state, or the document's MED colour table.
namespace ClassicPreferences {
enum { Size=17 };

inline void encode(unsigned char *data,const ClassicOptions &o,const Preferences &p,const EditView &e,int spacing,const bool *effects)
{
	data[0]='M'; data[1]='T'; data[2]='C'; data[3]=1;
	data[4]=o.addPaths | o.removePaths<<1 | o.noteB<<2 | o.ptKeys<<3 |
	        o.eightColumns<<4 | o.mouseCursor<<5 | o.depthTwo<<6;
	data[5]=p.follow | p.wrap<<1 | p.medKeys<<2 | p.playback<<3;
	data[6]=p.octave;
	data[7]=p.step;
	data[8]=spacing;
	data[9]=e.instrumentPad | e.map2<<1 | e.spaceDelete<<2 | e.audition<<3;
	data[10]=e.vertical+1;
	data[11]=e.track+1;
	data[12]=e.field+1;
	for (int i=0;i<4;++i) data[13+i]=effects[i];
}

inline bool decode(const unsigned char *data,ClassicOptions &o,Preferences &p,EditView &e,int &spacing,bool *effects)
{
	if (data[0]!='M' || data[1]!='T' || data[2]!='C' || data[3]!=1 ||
	    data[4]>127 || (data[5]>>3)>4 || data[6]>9 || data[7]>16 ||
	    !data[8] || data[8]>16 || data[9]>15 ||
	    data[10]>2 || data[11]>2 || data[12]>2) return false;
	for (int i=0;i<4;++i) if (data[13+i]>1) return false;
	o.addPaths=data[4]&1; o.removePaths=data[4]&2; o.noteB=data[4]&4; o.ptKeys=data[4]&8;
	o.eightColumns=data[4]&16; o.mouseCursor=data[4]&32; o.depthTwo=data[4]&64;
	p.follow=data[5]&1; p.wrap=data[5]&2; p.medKeys=data[5]&4; p.playback=data[5]>>3;
	p.octave=data[6]; p.step=data[7]; spacing=data[8];
	e.instrumentPad=data[9]&1; e.map2=data[9]&2; e.spaceDelete=data[9]&4; e.audition=data[9]&8;
	e.vertical=data[10]-1; e.track=data[11]-1; e.field=data[12]-1;
	for (int i=0;i<4;++i) effects[i]=data[13+i];
	return true;
}

static const char path[]="ENVARC:milkytracker-classic.prefs";

inline bool save(const ClassicOptions &o,const Preferences &p,const EditView &e,int spacing,const bool *effects)
{
	unsigned char data[Size];
	encode(data,o,p,e,spacing,effects);
	FILE *f=fopen(path,"wb");
	if (!f) return false;
	bool ok=fwrite(data,1,Size,f)==Size;
	return fclose(f)==0 && ok;
}

inline void load(ClassicOptions &o,Preferences &p,EditView &e,int &spacing,bool *effects)
{
	unsigned char data[Size+1];
	FILE *f=fopen(path,"rb");
	if (!f) return;
	if (fread(data,1,sizeof(data),f)==Size) decode(data,o,p,e,spacing,effects);
	fclose(f);
}
}
}
#endif
