#include "MEDPageState.h"
#include "MEDStaffPrint.h"
#include "ModuleEditor.h"
#include "XMFile.h"

namespace {
// Keep module text out of the HTML markup and printer command stream.
void nameField(FILE *out,const char *text,bool html,int width=0)
{
	if (!*text) text="(unnamed)";
	int count=0;
	for (;*text && (!width || count<width);++text,++count) {
		const unsigned char c=*text;
		if (c<32 || (c>=127 && c<160)) fputc(' ',out);
		else if (html && (c=='&' || c=='<' || c=='>' || c>=160)) fprintf(out,"&#%u;",unsigned(c));
		else fputc(c,out);
	}
	while (count++<width) fputc(' ',out);
}

// Hunk 36+$1574..$193e. Use the first sample in a multisample instrument
// for the MED repeat, level and pitch fields without changing selection.
void header(FILE *out,ModuleEditor &doc,bool html)
{
	const auto &m=*doc.getModule();
	const auto &h=m.header;
	char title[ModuleEditor::MAX_TITLETEXT+1]={};
	doc.getTitle(title,ModuleEditor::MAX_TITLETEXT);
	if (html) fputs("<section><pre>",out);
	fputs("======= Song: ",out);
	nameField(out,title,html);
	fputs("\n\n#  Instrument name                    Repeat RepLen Mch Mpr Vol Trs Hold Dec\n",out);
	for (int i=0;i<doc.getNumInstruments();++i) {
		char name[ModuleEditor::MAX_INSTEXT+1]={};
		doc.getInstrumentName(i,name,ModuleEditor::MAX_INSTEXT);
		const auto *sample=doc.getNumSamples(i) ? doc.getSampleInfo(i,0) : nullptr;
		const MidiRoute route=i<63 ? h.med.midi[i] : MidiRoute{};
		if (!*name && (!sample || !sample->samplen) && !route.channel) continue;
		const bool loop=sample && (sample->type&3);
		const auto gate=i<63 ? h.med.sampleGate[i] : MEDHoldDecay{};
		const auto *program=m.medBank && sample ? m.medBank->find(i+1,*sample) : nullptr;
		fprintf(out,"%c%c ",i+1<32 ? ' ' : TrackerActions::instrumentDigit((i+1)>>5),
		        TrackerActions::instrumentDigit(i+1));
		nameField(out,name,html,34);
		fprintf(out," %06lu %06lu  %02u %03u  %02u %3d %02u  %02u\n",
		        loop ? (unsigned long)sample->loopstart : 0ul,loop ? (unsigned long)sample->looplen : 0ul,
		        unsigned(route.channel),unsigned(route.preset),
		        sample && sample->samplen ? unsigned(XModule::vol255to64(sample->vol)) : route.volume(),
		        sample ? int(sample->relnote) : 0,unsigned(program ? program->hold : gate.hold),
		        unsigned(program ? program->decay : gate.decay));
	}
	const unsigned tempo=h.med.spd ? h.med.rawSpeed : h.medBPM ? h.medBPM : h.speed;
	fprintf(out,"\nDefault tempo = %u/%u, Play transpose = %d\nMaster volume = %d, track volumes:\n",
	        tempo,unsigned(h.tempo),int(h.med.playTranspose),int(XModule::vol255to64(h.mainvol)));
	for (int i=0;i<4;++i)
		for (int j=i;j<16;j+=4) fprintf(out,"%2d:%3u%s",j,h.trackVolume(j),j>=12 ? "\n" : "   ");
	fprintf(out,"Play sequence list (length = %d):\n",doc.getNumOrders());
	for (int i=0;i<doc.getNumOrders();++i)
		fprintf(out,"%3d%c",int(h.ord[i]),(i+1)%16 ? ' ' : '\n');
	fputs("\n\n",out);
	if (html) fputs("</pre></section>\n",out);
}

// Hunk 36+$1948. Print blocks in numeric order, including unsequenced
// blocks. The editor's cells already translate effects and MED instruments.
void listing(FILE *out,const XModule &m,int index)
{
	const auto &p=m.phead[index];
	const auto &h=m.header;
	const unsigned tracks=BlockEditor::trackCount(p,h.channum);
	fprintf(out,"Block #%3d: %3u tracks, %3u lines\n=================================\n",index,tracks,unsigned(p.rows));
	for (int row=0;row<p.rows && !ferror(out);++row) {
		fprintf(out,"%3d ",row);
		for (unsigned ch=0;ch<tracks;++ch) {
			char text[11]="--- 00000";
			if (p.patternData) {
				const auto *slot=p.patternData+row*BlockEditor::stride(p)+ch*BlockEditor::slotSize(p);
				const bool med=(h.flags&XModule::MODULE_MEDTIMING)!=0;
				MEDPageState::cell(text,slot,p.effnum,true,med,h.med.decimalVolume);
				if (med) MEDScore::printEffect(text,slot,p.effnum,h.med.decimalVolume);
			}
			fputs(text,out);
		}
		fputc('\n',out);
	}
	fputs("\n\n",out);
}
}

MEDPageState::Result MEDPageState::printScore(ModuleEditor &doc,const std::string &name,bool approved) const
{
	const auto &m=*doc.getModule();
	const auto &options=score.print;
	const int count=m.header.patnum;
	if (!options.header && !options.notes && !options.text)
		return {nullptr,"Select HEADER, NOTES or TEXT."};
	if (!options.valid(count)) return {nullptr,"Invalid block range."};
	const auto path=options.destination(name);
	if (!options.toFile) {
#if defined(AMIGA_ARCH) || defined(MILKY_AMIGA_PPC)
		if (options.notes) return {nullptr,"Use >FILE for graphical notation."};
		if (!approved) return {"Send this listing to PRT:?",nullptr};
#else
		return {nullptr,"Use >FILE to export the score."};
#endif
	} else {
		if (name.empty()) return {nullptr,"Enter an output name in FILES first."};
		if (!approved && XMFile::exists(PPSystemString(path.c_str())))
			return {"Replace the existing print file?",nullptr};
	}
	FILE *out=fopen(path.c_str(),"wb");
	if (!out) return {nullptr,"Cannot open print output."};
	MEDScore::StaffPrint staff(out);
	if (options.notes) staff.begin(options.feed);
	if (options.header) {
		header(out,doc,options.notes);
		if (!options.notes && options.feed) fputc('\f',out);
	}
	if (options.text || options.notes) {
		const int last=options.all ? count-1 : options.last;
		for (int i=options.all ? 0 : options.first;i<=last && !ferror(out);++i) {
			if (options.notes) staff.block(score,m,i);
			else {
				listing(out,m,i);
				if (options.feed) fputc('\f',out);
			}
		}
	}
	const bool failed=ferror(out)!=0;
	if (fclose(out) || failed) return {nullptr,"Could not finish printing."};
	return {};
}
