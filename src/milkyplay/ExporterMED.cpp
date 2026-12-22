// MED sample, synth and hybrid export. Use the OctaMED Pro 4 layout for classic songs and the
// SoundStudio layout when mixing, wider samples or command pages are needed.
#include "XModule.h"
#include "MEDEffect.h"
#include <algorithm>
#include <vector>

namespace {
typedef mp_ubyte Byte;
struct Image : std::vector<Byte>
{
	unsigned reserveBytes(unsigned count)
	{
		unsigned off = size();
		resize(off+count+(count&1),0);
		return off;
	}
	void word(unsigned off,unsigned n) { (*this)[off]=n>>8; (*this)[off+1]=n; }
	void dword(unsigned off,unsigned n) { word(off,n>>16); word(off+2,n); }
	unsigned pointer(unsigned off,unsigned count)
	{
		unsigned dest = reserveBytes(count);
		dword(off,dest);
		return dest;
	}
};

unsigned tempoForRows(unsigned tempo,unsigned rows)
{
	return (tempo*4+rows/2)/rows;
}

unsigned volume(unsigned v) { return std::min(64u,(v*64+127)/255); }

bool encode(Byte *dest, unsigned cmd, unsigned arg)
{
	if (MEDEffect::stored(cmd)) {
		if (!MEDEffect::dual(cmd-MEDEffect::Base,arg)) return false;
		dest[0]=cmd-MEDEffect::Base;
		dest[1]=arg;
		return true;
	}
	switch (cmd)
	{
	case 0: case 1: case 2: case 3: case 5: case 6: case 7: case 11: break;
	case 4: cmd=0x14; break;
	case 8: cmd=0x2e; arg=(arg+4)/8-16; break;
	case 9: cmd=0x19; break;
	case 10: cmd=13; break;
	case 12: arg=volume(arg); break;
	case 13: cmd=0x1d; arg=(arg>>4)*10+(arg&15); break;
	case 15:
		if (!arg) arg=0xfe;
		else if (arg<32) cmd=9;
		else if (arg>0xf0) return false;
		break;
	case XModule::MEDTempo:
	case 0x16: if (!arg || arg>0xf0) return false; cmd=15; break;
	case 0x1c: if (!arg || arg>32) return false; cmd=9; break;
	case XModule::MEDSynthJump: cmd=0x0e; break;
	case 0x20: cmd=0; break;
	case 0x23: if (arg!=2) return false; cmd=0x20; arg=0; break;
	case 0x30: cmd=15; arg=arg ? 0xf8 : 0xf9; break;
	case 0x31: case 0x32: case 0x35: case 0x36: case 0x3a: case 0x3b: case 0x3e:
		cmd-=0x20; break;
	case 0x39: cmd=0x1f; break;
	case 0x3c: cmd=0x18; break;
	case 0x3d: cmd=0x1f; arg<<=4; break;
	default: return false;
	}
	dest[0]=cmd;
	dest[1]=arg;
	return true;
}

bool writeSample(XMFile &f, TXMSample &s, bool waveform)
{
	bool wide=s.type&16;
	unsigned len = waveform ? s.samplen/2 : s.samplen<<wide;
	Byte buf[1024];
	unsigned used=0;
	if (!waveform) { buf[used++]=len>>24; buf[used++]=len>>16; }
	buf[used++]=len>>8;
	buf[used++]=len;
	if (!waveform) { buf[used++]=0; buf[used++]=wide ? 16 : 0; }
	for (unsigned j=0; j<s.samplen; ++j)
	{
		int v=s.getSampleValue(j);
		if (wide) buf[used++]=v>>8;
		buf[used++]=v;
		if (used==sizeof(buf)) {
			if (f.write(buf,1,used)!=mp_sint32(used)) return false;
			used=0;
		}
	}
	if (used&1) buf[used++]=0;
	return !used || f.write(buf,1,used)==mp_sint32(used);
}

// Synth offsets are relative to the beginning of each instrument. The
// fixed length in OctaMED 4 excludes both the six-byte prefix and offsets.
unsigned synthHeader(Image &image, const MEDProgram &prog, const TXMSample &base)
{
	unsigned offset=image.reserveBytes(278+4*prog.count);
	image.dword(offset,272);
	image.word(offset+4,prog.hybrid ? 0xfffe : 0xffff);
	if (prog.hybrid)
	{
		image.word(offset+10,base.loopstart/2);
		image.word(offset+12,base.looplen/2);
	}
	image.word(offset+14,prog.volume.length);
	image.word(offset+16,prog.waveform.length);
	image[offset+18]=prog.volume.speed;
	image[offset+19]=prog.waveform.speed;
	image.word(offset+20,prog.count);
	memcpy(image.data()+offset+22,prog.volume.bytes,128);
	memcpy(image.data()+offset+150,prog.waveform.bytes,128);
	unsigned size=image.size()-offset;
	for (unsigned i=0; i<prog.count; ++i)
	{
		image.dword(offset+278+i*4,size);
		const TXMSample &s=*prog.wave(base,i);
		unsigned bytes=s.samplen << ((s.type&16)!=0);
		size+=(i==0 && prog.hybrid ? 6 : 2)+bytes+(bytes&1);
	}
	return size;
}
}

mp_sint32 XModule::saveMEDModule(const SYSCHAR *fileName, bool includeInfo, bool stripPaths)
{
	const TXMHeader &h = header;
	if (!h.channum || h.channum>64 || !h.patnum || h.patnum>256 ||
	    !h.ordnum || h.ordnum>256 || h.insnum>63 || h.smpnum>MP_MAXSAMPLES || h.restart ||
	    !h.tempo || h.tempo>32 || !h.speed) return MP_UNSUPPORTED;

	TXMSample *samples[63] = {};
	const MEDProgram *programs[63] = {};
	bool studio = h.channum>16 || (h.channum>4 && !h.med.channels);
	const bool split=h.med.channels>=5 && h.med.channels<=8;
	unsigned speed=h.med.rawSpeed;
	const bool spd=h.medSPD();
	if (spd && (!speed || h.medTempo(speed)!=h.speed)) {
		speed=h.medSpeedFor(h.speed);
		if (!speed) return MP_UNSUPPORTED;
	}
	unsigned widths[256];
	// Keep original beat grouping only when the header and every tempo
	// change can be expressed without changing the playback speed.
	unsigned beat=h.medRowsPerBeat ? h.medRowsPerBeat : 4;
	unsigned bpm=h.medBPM;
	if (!bpm || h.medTempo(bpm)!=h.speed) bpm=tempoForRows(h.speed,beat);
	if (!bpm || h.medTempo(bpm)!=h.speed) beat=4;
	int lowest = 120;
	unsigned pages[256] = {};
	for (unsigned i=0; i<h.insnum; ++i)
	{
		if (!instr[i].samp) continue;
		for (unsigned n=0; n<96; ++n)
		{
			int k=instr[i].snum[n];
			if (k<0 || k>=h.smpnum || !smp[k].sample || !smp[k].samplen) continue;
			if (samples[i] && samples[i]!=smp+k) return MP_UNSUPPORTED;
			samples[i]=smp+k;
		}
		if (!samples[i]) continue;
		const TXMSample &s = *samples[i];
		if (s.venvnum>numVEnvs || s.penvnum>numPEnvs ||
		    (s.penvnum && (penvs[s.penvnum-1].type&1))) return MP_UNSUPPORTED;
		if (medBank) programs[i]=medBank->find(i+1,s);
		if (programs[i])
		{
			if (!programs[i]->preview.matches(*this,s)) return MP_UNSUPPORTED;
			if (!programs[i]->hybrid && ((s.type&16) || s.samplen>131070 || (s.samplen&1) ||
			    (s.type&3)!=1 || s.loopstart || s.looplen!=s.samplen)) return MP_UNSUPPORTED;
		}
		else if (s.venvnum && (venvs[s.venvnum-1].type&1) &&
		         !h.med.sampleGate[i].matches(venvs[s.venvnum-1])) return MP_UNSUPPORTED;
		if ((s.type&18) || ((s.type&1) && ((s.loopstart|s.looplen)&1 ||
		    s.loopstart>131070 || s.looplen>131070 || s.looplen<4))) studio=true;
	}
	// Check representability before opening the destination. Never silently
	// discard an unsupported effect or replace a file with a partial export.
	for (unsigned i=0; i<h.patnum; ++i)
	{
		const TXMPattern &p=phead[i];
		widths[i]=p.medTracks ? std::min<unsigned>(p.medTracks,h.channum) : h.channum;
		if (p.rows>3200 || p.effnum>MP_NUMEFFECTS) return MP_UNSUPPORTED;
		if (!p.patternData) continue;
		if (!p.rows) return MP_UNSUPPORTED;
		if (p.rows>256) studio=true;
		for (unsigned row=0; row<p.rows; ++row)
		for (unsigned ch=0; ch<h.channum && ch<p.channum; ++ch)
		{
			const Byte *slot=p.patternData+(row*p.channum+ch)*(2+p.effnum*2);
			if (slot[1]>63) return MP_UNSUPPORTED;
			if (slot[0] && slot[0]<=120) lowest=std::min<int>(lowest,slot[0]);
			unsigned commands=0;
			for (unsigned e=0; e<p.effnum; ++e)
				{
					unsigned cmd=slot[2+2*e], arg=slot[3+2*e];
					if (cmd || arg) ++commands;
					if (!spd && beat!=4 && (cmd==0x16 || (cmd==15 && arg>=32))) {
						unsigned v=tempoForRows(arg,beat);
						if (v<7 || v>0xf0 || (v*beat+2)/4!=arg) beat=4;
					}
				}
			// Other editors can add notes past the original block width.
			if (slot[0] || slot[1] || commands) widths[i]=std::max(widths[i],ch+1);
			if (commands>1) { studio=true; pages[i]=std::max(pages[i],commands-1); }
		}
	}
	if (lowest<=36) studio=true;
	// MMD3 mixed mode gives the low SPD values different meanings.
	if (studio && spd && !split) return MP_UNSUPPORTED;
	if (studio && !spd && h.speed<7) return MP_UNSUPPORTED;
	const int base=studio ? 12 : 36;
	const int transpose=std::min(0,lowest-base-1);
	Image b;
	b.reserveBytes(52);
	memcpy(b.data(),studio ? "MMD3" : "MMD1",4);
	b.word(48,0xffff);
	unsigned song=b.pointer(8,788);
	b.word(song+504,h.patnum);
	b.word(song+506,studio ? 1 : h.ordnum);
	b.word(song+764,spd ? speed : beat==4 ? h.speed : bpm);
	// Low notes may require moving the pattern up to fit the file.
	// Compensate in the signed playback setting only once.
	if (transpose+h.med.playTranspose < -128) return MP_UNSUPPORTED;
	b[song+766]=transpose+h.med.playTranspose;
	b[song+767]=(split ? 0x40 : 0) | (h.med.slideFirstTick ? 0 : 0x20) |
		(h.med.decimalVolume ? 0 : 0x10) | (h.med.filterOn ? 1 : 0);
	b[song+768]=(studio ? 0x80 : 0) | (spd ? (h.med.savedBeat ? h.med.savedBeat-1 : 0) : 0x20|(beat-1));
	b[song+769]=h.tempo;
	b[song+786]=volume(h.mainvol);
	b[song+787]=h.insnum;
	unsigned tracks=song+770;
	if (studio)
	{
		unsigned table=b.pointer(song+508,4);
		b.pointer(song+512,2);
		tracks=b.pointer(song+516,h.channum);
		b.word(song+520,h.channum);
		b.word(song+522,1);
		unsigned pans=b.pointer(song+524,h.channum);
		b.dword(song+528,3);
		b.word(song+532,100);
		b.word(song+534,h.channum);
		for (unsigned c=0; c<h.channum; ++c) b[pans+c]=(h.pan[c]+4)/8-16;
		unsigned seq=b.pointer(table,42+2*h.ordnum);
		b.word(seq+40,h.ordnum);
		for (unsigned i=0; i<h.ordnum; ++i) b.word(seq+42+i*2,h.ord[i]);
	}
	else memcpy(b.data()+song+508,h.ord,h.ordnum);
	for (unsigned c=0; c<(studio ? h.channum : 16); ++c)
		b[tracks+c]=h.trackVolume(c);
	unsigned blocks=b.pointer(16,h.patnum*4);
	unsigned instruments=b.pointer(24,h.insnum*4);
	unsigned exp=b.pointer(32,84);
	// The message bank is part of playback even when song info is omitted.
	if (!medDumps.empty()) {
		if (medDumps.size()>65535) return MP_UNSUPPORTED;
		unsigned table=b.pointer(exp+52,8+4*medDumps.size());
		b.word(table,medDumps.size());
		for (unsigned i=0;i<medDumps.size();++i) {
			const auto &dump=medDumps[i];
			if (dump.extension.size()>65535 || dump.data.size()>0x7fffffff) return MP_UNSUPPORTED;
			if (dump.extension.empty() && dump.data.empty()) continue;
			unsigned entry=b.pointer(table+8+4*i,10+dump.extension.size());
			b.word(entry+8,dump.extension.size());
			if (!dump.extension.empty()) memcpy(b.data()+entry+10,dump.extension.data(),dump.extension.size());
			if (!dump.data.empty()) {
				b.dword(entry,dump.data.size());
				unsigned payload=b.pointer(entry+4,dump.data.size());
				memcpy(b.data()+payload,dump.data.data(),dump.data.size());
			}
		}
	}
	if (split) for (unsigned i=h.med.channels-4;i<4;++i) b[exp+36+i]=1;
	if (includeInfo && h.med.hasPalette) {
		unsigned rgb=b.pointer(exp+32,16);
		for (unsigned i=0;i<8;++i) b.word(rgb+2*i,h.med.colors[i]&0xfff);
	}
	if (includeInfo && h.med.notation.save) {
		unsigned notation=b.pointer(exp+40,MEDNotation::Bytes);
		memcpy(b.data()+notation,h.med.notation.data,MEDNotation::Bytes);
	}
	unsigned extSize=studio ? 18 : 10;
	unsigned ext=b.pointer(exp+4,h.insnum*extSize);
	b.word(exp+8,h.insnum); b.word(exp+10,extSize);
	unsigned names=0;
	if (includeInfo) {
		if (message && *message) {
			const unsigned bytes=strlen(message)+1;
			unsigned text=b.pointer(exp+12,bytes);
			b.dword(exp+16,bytes);
			memcpy(b.data()+text,message,bytes);
		}
		names=b.pointer(exp+20,h.insnum*42);
		b.word(exp+24,h.insnum); b.word(exp+26,42);
		unsigned title=b.pointer(exp+44,MP_MAXTEXT);
		unsigned len=0;
		while (len<MP_MAXTEXT-1 && h.name[len]) ++len;
		memcpy(b.data()+title,h.name,len);
		b.dword(exp+48,len+1);
	}

	for (unsigned i=0; i<h.patnum; ++i)
	{
		const TXMPattern &p=phead[i];
		unsigned rows=p.rows ? p.rows : 64;
		unsigned width=widths[i], cells=rows*width;
		unsigned block=b.pointer(blocks+i*4,8+cells*4);
		b.word(block,width); b.word(block+2,rows-1);
		if (!p.patternData) continue;
		unsigned extra[MP_NUMEFFECTS-1] = {};
		const bool marked=i<medHighlights.size() && !medHighlights[i].empty();
		const unsigned info=(marked || pages[i]) ? b.pointer(block+4,36) : 0;
		if (marked)
		{
			const auto &mask=medHighlights[i];
			unsigned count=(rows+31)/32, off=b.pointer(info,4*count);
			for (unsigned j=0; j<count && j<mask.size(); ++j) b.dword(off+4*j,mask[j]);
		}
		if (pages[i])
		{
			unsigned table=b.pointer(info+12,4+4*pages[i]);
			b.word(table,pages[i]);
			for (unsigned j=0; j<pages[i]; ++j) extra[j]=b.pointer(table+4+j*4,2*cells);
		}
		for (unsigned row=0; row<rows; ++row)
		for (unsigned ch=0; ch<width && ch<p.channum; ++ch)
		{
			const Byte *slot=p.patternData+(row*p.channum+ch)*(2+p.effnum*2);
			unsigned cell=row*width+ch;
			Byte *out=b.data()+block+8+cell*4;
			if (slot[0]) out[0]=slot[0]>120 ? 128 : slot[0]-base-transpose;
			out[1]=slot[1];
			unsigned page=0;
			for (unsigned e=0; e<p.effnum; ++e)
			{
				Byte cmd=slot[2+e*2], arg=slot[3+e*2];
				if (!cmd && !arg) continue;
				Byte *dest=page ? b.data()+extra[page-1]+cell*2 : out+2;
				if (!encode(dest,cmd,arg)) return MP_UNSUPPORTED;
				// Only Cxx uses packed decimal. Sample, track and master levels
				// remain binary, including on extra SoundStudio command pages.
				if (dest[0]==12 && h.med.decimalVolume) dest[1]=(dest[1]/10)*16+dest[1]%10;
				if (dest[0]==15 && dest[1]<=0xf0) {
					if (cmd==XModule::MEDTempo) {
						// A conventional tempo edit elsewhere may force beat=4.
						if (!spd && beat==4 && h.medRowsPerBeat && h.medRowsPerBeat!=4) {
							unsigned effective=h.medTempo(arg);
							if (effective>0xf0) return MP_UNSUPPORTED;
							dest[1]=effective;
						}
					} else if (spd) {
						dest[1]=h.medSpeedFor(dest[1]);
						if (!dest[1]) return MP_UNSUPPORTED;
					} else if (beat!=4) dest[1]=tempoForRows(dest[1],beat);
				}
				++page;
			}
			// V4 notation rests use the stop command. Retain the note-column
			// encoding when another command already occupies this cell.
			if (!studio && !page && slot[0]==XModule::NOTE_CUT) {
				out[0]=0;
				out[2]=0x0f;
				out[3]=0xff;
			}
		}
	}

	Image synths[63];
	unsigned length=b.size();
	for (unsigned i=0; i<h.insnum; ++i)
	{
		if (includeInfo) {
			// REM applies to the exported instrument names only. A fixed
			// width tracker name need not have a terminating NUL.
			const char *name=instr[i].name;
			unsigned start=0;
			if (stripPaths) for (unsigned j=0;j<MP_MAXTEXT && name[j];++j)
				if (name[j]==':' || name[j]=='/') start=j+1;
			memcpy(b.data()+names+42*i,name+start,MP_MAXTEXT-start);
		}
		unsigned meta=song+i*8, settings=ext+i*extSize;
		const auto &route=h.med.midi[i];
		b[meta+4]=route.channel;
		b[meta+5]=route.preset;
		b[settings+2]=route.suppressOff;
		if (!samples[i]) {
			if (route.channel) b[meta+6]=route.volume();
			continue;
		}
		const TXMSample &s=*samples[i];
		b[meta+6]=volume(s.vol);
		const MEDProgram *prog=programs[i];
		const bool synthetic=prog && !prog->hybrid;
		int transpose=s.relnote+(synthetic && !studio ? 24 : 0);
		if (transpose>127) return MP_UNSUPPORTED;
		b[meta+7]=transpose;
		b[settings+3]=(s.finetune/16)&15;
		if (prog) { b[settings]=prog->hold; b[settings+1]=prog->decay; }
		else if (s.venvnum && h.med.sampleGate[i].matches(venvs[s.venvnum-1])) {
			b[settings]=h.med.sampleGate[i].hold;
			b[settings+1]=h.med.sampleGate[i].decay;
		}
		if (!synthetic && (s.type&3))
		{
			b.word(meta,s.loopstart/2); b.word(meta+2,s.looplen/2);
			b[settings+5]=(s.type&2) ? 9 : 1;
			if (studio) {
				b.dword(settings+10,s.loopstart); b.dword(settings+14,s.looplen);
			}
		}
		b.dword(instruments+i*4,length);
		if (s.samplen>0x3fffffffu) return MP_UNSUPPORTED;
		unsigned bytes=s.samplen << ((s.type&16)!=0);
		unsigned size=prog ? synthHeader(synths[i],*prog,s) : 6+bytes+(bytes&1);
		if (size>0x7fffffffu-length) return MP_UNSUPPORTED;
		length+=size;
	}
	b.dword(4,length);
	XMFile f(fileName,true);
	if (!f.isOpenForWriting() || f.write(b.data(),1,b.size())!=mp_sint32(b.size())) return MP_DEVICE_ERROR;
	for (unsigned i=0; i<h.insnum; ++i)
	{
		if (!samples[i]) continue;
		const MEDProgram *prog=programs[i];
		if (prog && f.write(synths[i].data(),1,synths[i].size())!=mp_sint32(synths[i].size()))
			return MP_DEVICE_ERROR;
		if (!writeSample(f,*samples[i],prog && !prog->hybrid)) return MP_DEVICE_ERROR;
		if (prog)
			for (unsigned j=1; j<prog->count; ++j)
				if (!writeSample(f,prog->extra[j-1],true)) return MP_DEVICE_ERROR;
	}
	return MP_OK;
}
