#ifndef TRACKER_MED_STAFF_PRINT_H
#define TRACKER_MED_STAFF_PRINT_H

#include "MEDStaff.h"
#include "MEDPatternEffect.h"

namespace MEDScore {

// V4 +$1a3c..$1b38 prints a single MED command pair. Prefer the
// original encoding where the editor uses a different effect number.
inline void printEffect(char *text,const mp_ubyte *slot,int effects,bool decimal)
{
	for (int i=effects-1;i>=0;--i) {
		const auto *fx=slot+2+2*i;
		if (!fx[0] && !fx[1]) continue;
		mp_ubyte raw[2];
		if (!MEDPatternEffect::encode(raw,fx[0],fx[1])) return;
		if (raw[0]==12 && decimal) raw[1]=(raw[1]/10)*16+raw[1]%10;
		snprintf(text+5,5,"%02X%02X",unsigned(raw[0]),unsigned(raw[1]));
		return;
	}
	// The importer folds FFF into the note column.
	if (slot[0]==XModule::NOTE_CUT) {
		memcpy(text,slot[1] ? "-|-" : "---",3);
		memcpy(text+5,"0FFF",4);
	}
}

// The 68k routine sends each bar to printer.device. For a portable file
// keep the same bar geometry and reference one set of strikes throughout
// the document. There is no screen capture, cursor or font dependency
// for the musical symbols.
class StaffPrint {
	FILE *out;
	void strike(int id,const SymbolBits &bits,int glyph)
	{
		fprintf(out,"<path id=\"g%d\" d=\"",id);
		for (int y=0;y<14;++y) {
			for (int x=0;x<symbolWidth(glyph);) {
				if (!(bits[y][glyph]&(0x8000>>x))) { ++x; continue; }
				const int start=x++;
				while (x<symbolWidth(glyph) && (bits[y][glyph]&(0x8000>>x))) ++x;
				fprintf(out,"M%d %dh%dv1H%dz",start,y,x-start,start);
			}
		}
		fputs("\"/>\n",out);
	}
public:
	explicit StaffPrint(FILE *file):out(file) {}
	void begin(bool feed)
	{
		fputs("<!doctype html><meta charset=\"utf-8\"><title>MilkyTracker score</title>\n"
		      "<style>body{font:12px monospace}pre{white-space:pre-wrap}"
		      "svg{display:block;width:100%;break-inside:avoid}h2{break-after:avoid}"
		      "text{font:8px monospace}",out);
		if (feed) fputs("section+section{break-before:page}",out);
		fputs("</style>\n<svg height=\"0\"><defs>\n",out);
		SymbolBits ink={},ghost={};
		makeSymbols(ink);
		makeGhostSymbols(ghost,ink);
		for (int i=0;i<GlyphCount;++i) {
			strike(i,ink,i);
			strike(i+GlyphCount,ghost,i);
		}
		for (int y=0;y<7;++y) ink[y][0]=icon[1][y]<<6;
		for (int y=7;y<14;++y) ink[y][0]=0;
		strike(2*GlyphCount,ink,0);
		fputs("</defs></svg>\n",out);
	}
	void block(const Settings &settings,const XModule &module,int index)
	{
		const auto &p=module.phead[index];
		const int tracks=BlockEditor::trackCount(p,module.header.channum);
		fprintf(out,"<section><h2>Block #%d</h2>\n",index);
		Bar bar;
		for (int row=0;row<p.rows && !ferror(out);row+=settings.notation.rows()) {
			read(bar,settings,p,row,tracks,module);
			fputs("<svg viewBox=\"0 77 640 76\">\n",out);
			bool ghost=false;
			auto fill=[&](int x,int y,int r,int b) {
				fprintf(out,"<path d=\"M%d %dh%dv%dH%dz\"/>",x,y,r-x+1,b-y+1,x);
			};
			auto line=[&](int x,int y,int r,int b) {
				fprintf(out,"<path fill=\"none\" stroke=\"black\" %sd=\"M%d.5 %d.5L%d.5 %d.5\"/>",
				        ghost ? "stroke-dasharray=\"1 1\" " : "",x,y,r,b);
			};
			auto type=[&](Face face,int x,int y,const char *label) {
				// TextFace contains only generated decimal labels.
				if (face==TextFace) fprintf(out,"<text x=\"%d\" y=\"%d\">%s</text>",x,y,label);
				else {
					int id=face==Music ? 2*GlyphCount : *label-'A'+(ghost ? GlyphCount : 0);
					fprintf(out,"<use href=\"#g%d\" x=\"%d\" y=\"%d\"/>",id,x,y-(face==Music ? 6 : 13));
				}
			};
			drawBar(settings,bar,line,type,fill,[&](bool on){ ghost=on; });
			fputs("</svg>\n",out);
		}
		fputs("</section>\n",out);
	}
};
}
#endif
