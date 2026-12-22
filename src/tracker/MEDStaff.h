#ifndef TRACKER_MED_STAFF_H
#define TRACKER_MED_STAFF_H

#include "MEDScore.h"
#include "TrackerActions.h"
#include "TrackerUI.h"
#include <cstdio>

namespace MEDScore {
enum Face { TextFace, Music, Symbol };
static const unsigned short icon[4][7]={
	{6,5,4,4,28,60,24},{60,102,230,102,14,24,48},
	{36,126,36,36,126,36,36},{32,32,32,60,38,44,48}
};

inline void makeSymbols(unsigned short (&bits)[14][11])
{
	for (int i=0;i<5;++i) {
		for (int y=9;y<14;++y) {
			unsigned head=(y==9 || y==13)?0x3f00:(y==10 || y==12)?0x7f80:0xffc0;
			if (i<2 && y>9 && y<13) head&=~0x1e00;
			bits[y][i]=head;
		}
		if (i) for (int y=0;y<12;++y) bits[y][i]|=0x00c0;
		for (int flag=3;flag<=i;++flag)
			for (int y=0;y<6;++y) bits[y+4*(flag-3)][i]|=0xc0>>(y<4?y+1:4);
	}
	bits[6][5]=bits[8][6]=0xfff0;
	bits[7][5]=bits[8][5]=bits[6][6]=bits[7][6]=0x1f80;
	for (int y=2;y<12;++y) {
		bits[y][7]=0xe000>>((y-1)%4);
		bits[y][8]=bits[y][9]=0x0300<<((y-2)/2);
	}
	bits[3][8]|=0x7800;
	bits[3][9]|=bits[7][9]|=0x7800;
}

inline void update(TrackerUIUpdates &ui,const Settings &s,const Bar &bar,int instrument,
                   int row,bool controls,bool cursor)
{
	using namespace TrackerActions;
	const auto &n=s.notation;
	if (controls) {
		for (int ch=0;ch<16;++ch) {
			auto state=n.visibility(s.preset,ch);
			ui.select(ScoreShow+ch,state==MEDNotation::Shown);
			ui.select(ScoreGhost+ch,state==MEDNotation::Ghost);
			ui.select(ScoreSelect+ch,n.selected(s.preset)==ch);
		}
		for (int i=0;i<5;++i) ui.select(ScorePreset+i,i==s.preset);
		for (int i=0;i<10;++i) ui.select(ScoreValue+i,(i>=5)==s.rest && (s.duration&(16>>(i%5))));
		ui.select(ThreeFour,n.rows()==12);
		ui.select(FourFour,n.rows()==16);
		ui.select(Sharps,!n.flag(MEDNotation::Flats));
		ui.select(Flats,n.flag(MEDNotation::Flats));
		ui.select(ScoreHide,n.hidden(instrument));
		ui.select(ScoreSave,n.save);
		ui.select(ScoreNumbers,s.numbers);
		ui.select(ScoreInsert,s.tool==MEDScore::Insert);
		ui.select(ScoreDelete,s.tool==MEDScore::Delete);
		char str[12];
		snprintf(str,sizeof(str),"%d",n.signature());
		ui.setLabel(ScoreSigns,str);
		snprintf(str,sizeof(str),"%d",s.duration);
		ui.setLabel(ScoreLength,str);
		snprintf(str,sizeof(str),"%d",n.transpose(instrument));
		ui.setLabel(ScoreTranspose,str);
	}
	if (cursor) {
		int ch=n.selected(s.preset);
		int key=ch>=0 ? bar.notes[ch][row%n.rows()].note : 0;
		char str[8]="---";
		if (key && key<=63) snprintf(str,sizeof(str),"%.2s%d","C-C#D-D#E-F-F#G-G#A-A#B-"+2*((key-1)%12),(key-1)/12+1);
		ui.setLabel(ScoreNote,str);
	}
}

// Both drawing surfaces receive the same bar in 640x256 editor coordinates.
// The backend supplies line, glyph and rectangle primitives and the cursor.
template<class Line,class Type,class Fill,class Ghost>
void drawBar(const Settings &s,const Bar &bar,Line line,Type type,Fill fill,Ghost ghost)
{
	const auto &n=s.notation;
	for (int x:{12,13,626,627}) line(x,95,x,135);
	for (int i=0;i<5;++i) {
		line(13,95+4*i,626,95+4*i);
		line(13,119+4*i,626,119+4*i);
	}
	char label[12];
	snprintf(label,sizeof(label),"%03d",bar.first);
	type(TextFace,16,85,label);
	type(Music,20,131,"B");
	// Treble clef with its loop centred on the G line.
	const short clef[]={27,116,29,116,32,113,26,97,26,94,29,90,31,93,30,96,21,104,20,108,
	                  23,111,31,111,34,109,34,106,32,104,27,104,24,106,25,108,27,109};
	for (unsigned i=2;i<sizeof(clef)/sizeof(short);i+=2)
		line(clef[i-2],clef[i-1],clef[i],clef[i+1]);
	const bool flats=n.flag(MEDNotation::Flats);
	static const int sy[2][6]={{95,101,93,99,105,97},{103,97,105,99,107,101}};
	for (int i=0;i<n.signature();++i)
		for (int j=0;j<2;++j) type(Music,37+9*i,sy[flats][i]+(j?31:3),flats?"D":"C");
	const int origin=n.rows()==12?144:112;
	for (int y:{101,125}) {
		type(TextFace,origin-15,y,n.rows()==12?"3":"4");
		type(TextFace,origin-15,y+8,"4");
	}
	if (bar.count<n.rows()) line(origin+32*bar.count+2,95,origin+32*bar.count+2,135);
	MEDScore::Accidentals accidentals(n);
	int lastInstrument=0;
	for (int j=0;j<bar.count;++j) {
		for (auto state:{MEDNotation::Ghost,MEDNotation::Shown}) {
			ghost(state==MEDNotation::Ghost);
			for (int ch=0;ch<16;++ch) {
				if (n.visibility(s.preset,ch)!=state) continue;
				const auto &event=bar.notes[ch][j];
				if (!event.note) continue;
				const int x=origin+32*j+8;
				if (s.numbers && ch==n.selected(s.preset) && event.instrument!=lastInstrument) {
					snprintf(label,sizeof(label),"%02d",event.instrument);
					type(TextFace,x,85,label);
					lastInstrument=event.instrument;
				}
				const int a=event.length;
				const int glyph=a>=16?0:a>=8?1:a>=4?2:a>=2?3:4;
				if (event.note==XModule::NOTE_CUT) {
					label[0]='F'+glyph;
					label[1]=0;
					type(Symbol,x,110,label);
					continue;
				}
				const int y=MEDScore::ordinate(event.note,flats);
				if (y<85 || y>143) continue;
				for (int l=91;l>=y;l-=4) line(x-3,l,x+12,l);
				for (int l=139;l<=y;l+=4) line(x-3,l,x+12,l);
				if (y==115) line(x-3,y,x+12,y);
				switch (accidentals.apply(event.note)) {
				case MEDScore::Accidentals::Natural:
					line(x-9,y-4,x-9,y+2);
					line(x-4,y-2,x-4,y+4);
					line(x-9,y-1,x-4,y-2);
					line(x-9,y+2,x-4,y+1);
					break;
				case MEDScore::Accidentals::Flat: type(Music,x-12,y+3,"D"); break;
				case MEDScore::Accidentals::Sharp: type(Music,x-12,y+3,"C"); break;
				default: break;
				}
				label[0]='A'+glyph;
				label[1]=0;
				// Low pitches use ascending stems. Near the upper edge
				// use descending stems so no glyph crosses the bitmap.
				if (y>=89) type(Symbol,x,y+2,label);
				else {
					fill(x,y-1,x+8,y+1);
					if (glyph) line(x,y,x,y+11);
				}
				if (a==3 || a==6 || a==12) fill(x+13,y-1,x+14,y);
			}
		}
	}
}
}
#endif
