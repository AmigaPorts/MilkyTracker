#ifndef TRACKER_MED_STAFF_H
#define TRACKER_MED_STAFF_H

#include "MEDScore.h"
#include "MEDScoreSymbols.h"
#include "TrackerActions.h"
#include "TrackerUI.h"
#include <cstdio>

namespace MEDScore {
enum Face { TextFace, Music, Symbol };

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
		const auto &print=s.print;
		ui.select(ScoreHeader,print.header);
		ui.select(ScoreNotesOut,print.notes);
		ui.select(ScoreTextOut,print.text);
		ui.select(ScoreToFile,print.toFile);
		ui.select(ScoreFeed,print.feed);
		ui.select(ScoreAll,print.all);
		snprintf(str,sizeof(str),"%d",print.first);
		ui.setLabel(ScoreFirst,str);
		snprintf(str,sizeof(str),"%d",print.last);
		ui.setLabel(ScoreEnd,str);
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

// Hunk 36+$f8 takes the longest figure that fits, then repeats
// with the remainder. The nine lengths are at A4+15440.
struct Figure { int rows, glyph, dots; };
inline Figure figure(int remaining)
{
	static const Figure figures[]={
		{16,0,0},{12,1,1},{8,1,0},{7,2,2},{6,2,1},{4,2,0},{3,3,1},{2,3,0},{1,4,0}
	};
	for (const auto &f:figures) if (f.rows<=remaining) return f;
	return {};
}

inline bool downwardStem(int key)
{
	return (key>=15 && key<=24) || key>=36;
}

// Hunk 36+$c40 sorts the pitch/track pairs via 41+$3240, then
// visits them backwards. Rests follow pitched events on the same row.
template<class Emit>
void visitVoices(const Settings &s,const Bar &bar,Emit emit)
{
	bool seenDownward=false;
	for (int j=0;j<bar.count;++j) {
		int order[MEDNotation::Tracks],count=0;
		for (int ch=0;ch<MEDNotation::Tracks;++ch) {
			const auto &e=bar.notes[ch][j];
			if (!e.length) continue;
			int k=count++;
			while (k && bar.notes[order[k-1]][j].sourceNote<=e.sourceNote) {
				order[k]=order[k-1];
				--k;
			}
			order[k]=ch;
		}
		const Event *higher=nullptr;
		bool higherGhost=false;
		for (int k=0;k<count;++k) {
			const int ch=order[k];
			const auto &event=bar.notes[ch][j];
			const bool ghost=s.notation.visibility(s.preset,ch)==MEDNotation::Ghost;
			Event written=event;
			if (event.sourceNote) {
				// +$d0e..$d7a suppresses a clashing flag by drawing a
				// quarter. Only the displayed copy changes. The stem
				// latch lasts for the bar, the neighbour for this row.
				if (!seenDownward && higher && higherGhost==ghost &&
				    higher->sourceNote-event.sourceNote<7 &&
				    higher->shorterThanQuarter && event.shorterThanQuarter) {
					written.length=std::min(4,bar.count-j);
					if (written.length<4) written.ties|=Event::TieOut;
				}
				if (downwardStem(event.note)) seenDownward=true;
				higher=&event;
				higherGhost=ghost;
			}
			emit(j,ch,written,ghost);
		}
	}
}

// Map the standard editor staff back to the original 640-wide score.
// The v4 hit area starts eight pixels after the cursor strip.
struct Window {
	int rows,row;
	bool compact;
	int first() const { return compact ? (row%rows)/4*4 : 0; }
	int columns() const { return compact ? 4 : rows; }
	int origin() const { return rows==12 ? 144 : 112; }
	int left() const { return compact ? 140 : origin()-10; }
	int cursor() const { return left()+32*(row%rows-first()); }
	int point(int x,int y) const
	{
		int cell=x-left();
		if (cell<0 || cell>=columns()*32 || y<0 || y>=76) return -1;
		return origin()+8+32*first()+cell+((y+77)<<10);
	}
};

// Both drawing surfaces receive the same bar in 640x256 editor coordinates.
// The backend supplies line, glyph and rectangle primitives and the cursor.
template<class Line,class Type,class Fill,class Ghost>
void drawBar(const Settings &s,const Bar &bar,Line line,Type type,Fill fill,Ghost ghost,const Window *view=nullptr)
{
	const auto &n=s.notation;
	const int offset=view ? -10 : 0;
	const int edge=view ? (view->compact ? 274 : 616) : 626;
	for (int x:{12+offset,13+offset,edge,edge+1}) line(x,95,x,135);
	for (int i=0;i<5;++i) {
		line(13+offset,95+4*i,edge,95+4*i);
		line(13+offset,119+4*i,edge,119+4*i);
	}
	char label[12];
	snprintf(label,sizeof(label),"%03d",bar.first);
	type(TextFace,16+offset,85,label);
	type(Music,20+offset,131,"B");
	// Treble clef with its loop centred on the G line.
	const short clef[]={27,116,29,116,32,113,26,97,26,94,29,90,31,93,30,96,21,104,20,108,
	                  23,111,31,111,34,109,34,106,32,104,27,104,24,106,25,108,27,109};
	for (unsigned i=2;i<sizeof(clef)/sizeof(short);i+=2)
		line(clef[i-2]+offset,clef[i-1],clef[i]+offset,clef[i+1]);
	const bool flats=n.flag(MEDNotation::Flats);
	// Hunk 36+$838 and the four signature rows at A4+15487.
	static const int sy[2][2][6]={
		{{95,101,93,99,105,97},{123,129,121,127,119,125}},
		{{103,97,105,99,107,101},{131,125,133,127,135,129}}
	};
	auto sign=[&](int glyph,int x,int y) {
		const char mark[]={char('A'+glyph),0};
		type(Symbol,x,y+8,mark);
	};
	for (int i=0;i<n.signature();++i)
		for (int j=0;j<2;++j) sign(flats?FlatGlyph:SharpGlyph,32+offset+11*i,sy[flats][j][i]);
	const int origin=view ? view->left() : (n.rows()==12 ? 144 : 112);
	const int first=view ? view->first() : 0;
	const int limit=first+(view ? view->columns() : n.rows());
	for (int y:{101,125}) {
		type(TextFace,origin-15,y,n.rows()==12?"3":"4");
		type(TextFace,origin-15,y+8,"4");
	}
	if (bar.count>=first && bar.count<limit) {
		const int stop=origin+32*(bar.count-first)+2;
		line(stop,95,stop,135);
	}
	// Process earlier cells for accidental state and ties even when the
	// four-column window starts partway through the bar.
	auto tie=[&](int a,int y,int b) {
		if (view) { a=std::max(origin,a); b=std::min(edge-2,b); }
		if (a<=b) line(a,y,b,y);
	};
	MEDScore::Accidentals accidentals(n);
	int lastInstrument=0;
	visitVoices(s,bar,[&](int j,int ch,const Event &event,bool shaded) {
		ghost(shaded);
		if (j>=limit) return;
		const int column=origin+32*(j-first);
		if (s.numbers && ch==n.selected(s.preset) && event.instrument!=lastInstrument) {
			snprintf(label,sizeof(label),"%02d",event.instrument);
			if (j>=first) type(TextFace,column+8,85,label);
			lastInstrument=event.instrument;
		}
		const bool rest=!event.note || event.note==XModule::NOTE_CUT;
		const int y=rest ? 0 : ordinate(event.note,flats);
		if (!rest && (y<83 || y>143)) return;
		const bool down=downwardStem(event.note);
		// +$508..$5cc draws horizontal ties, including the fixed
		// staff endpoints shared by 3/4 and 4/4.
		if (event.ties&Event::TieIn) tie(view ? origin : 112,y+3,column+20);
		int left=column;
		for (int remaining=event.length;remaining>0;) {
			const Figure f=figure(remaining);
			const int x=left+16;
			if (view && left>=origin+32*view->columns()) break;
			if (!rest) {
				if (remaining>f.rows) tie(left+22,y+3,left+32*f.rows+20);
				else if (event.ties&Event::TieOut) tie(left+22,y+3,edge-2);
			}
			if (left<origin) {
				if (!rest) accidentals.apply(event.note);
				remaining-=f.rows;
				left+=32*f.rows;
				continue;
			}
			int center=y;
			if (rest) {
				static const int restY[]={100,102,106,105,105};
				center=restY[f.glyph];
				label[0]='F'+f.glyph;
				label[1]=0;
				type(Symbol,x,center+6,label);
			} else {
				for (int l=91;l>=y;l-=4) line(x-3,l,x+12,l);
				for (int l=139;l<=y;l+=4) line(x-3,l,x+12,l);
				if (y==115) line(x-3,y,x+12,y);
				switch (accidentals.apply(event.note)) {
				case Accidentals::Natural: sign(NaturalGlyph,left,y); break;
				case Accidentals::Flat: sign(FlatGlyph,left,y); break;
				case Accidentals::Sharp: sign(SharpGlyph,left,y); break;
				default: break;
				}
				const bool stemDown=down && f.glyph;
				label[0]='A'+f.glyph+(stemDown?9:0);
				label[1]=0;
				type(Symbol,x,y+(stemDown?11:2),label);
			}
			for (int d=0;d<f.dots;++d) {
				const int dot=x+11+3*d;
				if (shaded) {
					fill(dot,center,dot,center);
					fill(dot+1,center+1,dot+1,center+1);
				} else fill(dot,center,dot+1,center+1);
			}
			remaining-=f.rows;
			left+=32*f.rows;
		}
	});
}

}
#endif
