#ifndef MILKYTRACKER_MEDPALETTE_H
#define MILKYTRACKER_MEDPALETTE_H

// OctaMED's eight RGB4 entries have fixed roles. Keep the original words
// in the document even on a public screen with fewer available colours.
namespace MEDPalette {
static const unsigned short defaults[]={0x000,0xccc,0x667,0x99a,0xf00,0xf88,0xfaa,0xfcc};

inline void setComponent(unsigned short &color,int component,unsigned level)
{
	const int shift=8-4*component;
	color=(color&~(15<<shift))|((level&15)<<shift);
}

enum Pen { Background, Text, Shadow, Face, Record, Accent, Highlight, Light };

static const unsigned short standardDefaults[]={0x000,0xeee,0x445,0x99a,0xfc8,0xadf,0x9ec,0xeee};
static const Pen standardRoles[]={Face,Background,Text,Shadow,Accent,Record,Highlight,Background,
                                  Face,Text,Light,Shadow,Background,Background,Background,Accent};

inline int standardPen(int role)
{
	for (int i=0;i<16;++i) if (standardRoles[i]==role) return i;
	return 0;
}

inline void standardPens(unsigned short *out,const unsigned short *song)
{
	// MUI standard uses different pen numbers for screen chrome, the
	// grid and scopes. Keep the trace pair at 7 and 15 for planar blits.
	if (!song) song=standardDefaults;
	for (int i=0;i<16;++i) out[i]=song[standardRoles[i]];
}
}
#endif
