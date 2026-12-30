/*
 * OctaMED / MED SoundStudio MMD0-MMD3 and MMDC import.
 * File layout: T. Kinnunen, FileFormat.doc (1992) and MMD documentation 6.
 * Tempo, octave mapping and effects adapted from OpenMPT soundlib/Load_med.cpp
 * (84ca94216d4b). See docs/OpenMPT-LICENSE.txt for copyright and BSD terms.
 */
#include "Loaders.h"
#include "MEDSongList.h"
#include <cstdio>
#include "MEDPatternEffect.h"
#include "MEDMidiTags.h"
#include <algorithm>
#include <memory>
#include <new>

namespace {
typedef mp_ubyte Byte;
typedef mp_uint32 Offset;

// No native struct overlays: MMD longs are only word-aligned, even on 68k.
unsigned word(const Byte *p) { return p[0] * 256u + p[1]; }
Offset dword(const Byte *p) { return (Offset(word(p)) << 16) | word(p + 2); }
int signedByte(int b) { return b < 128 ? b : b - 256; }
int clamp(int n, int lo, int hi) { return n < lo ? lo : n > hi ? hi : n; }
int pan(int n) { return clamp(128 + signedByte(n) * 8, 0, 255); }

// MED Packer encodes MMD0 block bytes in runs that can span both cell
// and row boundaries. Keep only the current cell on 68k.
struct MMDCReader
{
	const Byte *next, *end;
	unsigned remaining;
	bool literal;

	bool read(Byte (&cell)[3])
	{
		for (Byte &b : cell)
		{
			if (!remaining)
			{
				if (next >= end) return false;
				int control = signedByte(*next++);
				literal = control >= 0;
				remaining = literal ? control+1 : -control;
				if (literal && remaining > unsigned(end-next)) return false;
			}
			b = literal ? *next++ : 0;
			--remaining;
		}
		return true;
	}
};

// The chooser reads only headers, expansion records and names. Repeat the
// walk on the actual module bytes at load time, without trusting UI offsets.
// All links are file-relative and must advance within the primary modlen.
template<class Read, class Visit>
void walkSongs(const Byte *first, Offset size, Read read, Visit visit)
{
	if (memcmp(first,"MMD",3) || first[3]<'0' || first[3]>'3' || !first[51]) return;
	Byte continuation[52], exp[52];
	const Byte *header=first;
	Offset offset=0;
	for (unsigned i=0; i<=first[51]; ++i) {
		const Offset song=dword(header+8), expansion=dword(header+32);
		if (!song || song>size || size-song<788) return;
		if (expansion && (expansion>size || size-expansion<52 || !read(expansion,exp,52))) return;
		if (!visit(i,offset,header,expansion ? exp : NULL) || !expansion || i==first[51]) return;

		const Offset next=dword(exp);
		if (next<offset+52 || next>size || size-next<52 || !read(next,continuation,52)) return;
		header=continuation;
		// OctaMED v4 writes MCNT for MMD0, MCN1 for MMD1. Some
		// writers repeat the regular MMD signature for every song.
		if (memcmp(header,"MCNT",4) &&
		    ((memcmp(header,"MCN",3) && memcmp(header,"MMD",3)) || header[3]<'0' || header[3]>'3'))
			return;
		offset=next;
	}
}

struct MED
{
	const Byte *data;
	Offset size;
	XModule &mod;
	TXMHeader &h;
	const bool packed;
	const int version;
	const Byte *header, *primarySong, *song, *expansion, *songExpansion;
	bool eight, mixed, bpm, hexVolume, midi=false;
	int rowsPerBeat;
	Offset waveBytes = 0;

	MED(const Byte *bytes, Offset length, XModule &module, Offset selected)
		: data(bytes), size(length), mod(module), h(module.header),
		  packed(bytes[3]=='C'), version(packed || bytes[selected+3]=='T' ? 0 : bytes[selected+3]-'0'),
		  header(bytes+selected), primarySong(at(dword(bytes+8),788)),
		  song(at(dword(header+8),788)), expansion(at(dword(bytes+32),52)),
		  songExpansion(at(dword(header+32),52)) {}

	// MMD uses file-relative pointers. Zero denotes an absent structure.
	const Byte *at(Offset off, Offset count) const
	{
		return off && off <= size && count <= size-off ? data+off : NULL;
	}

	const Byte *entry(unsigned field, unsigned index, unsigned required) const
	{
		if (!expansion) return NULL;
		const Byte *table = expansion + field;
		unsigned stride = word(table+6);
		if (index >= word(table+4) || stride < required) return NULL;
		const Byte *base = at(dword(table), (index+1)*stride);
		return base ? base + index*stride : NULL;
	}

	// FileFormat.doc, MMD0exp.dumps. The count is a word but 10xx
	// addresses only the first 256 entries. Preserve later slots on save.
	bool readDumps()
	{
		if (!expansion || !at(dword(data+32),56)) return true;
		Offset offset=dword(expansion+52);
		if (!offset) return true;
		const Byte *table=at(offset,8);
		if (!table) return false;
		unsigned count=word(table);
		if (!at(offset,8+4*count)) return false;
		// Avoid expanding aliased offsets into more payload than the file.
		Offset remaining=size;
		mod.medDumps.resize(count);
		for (unsigned i=0;i<count;++i) {
			Offset entryOffset=dword(table+8+4*i);
			if (!entryOffset) continue;
			const Byte *entry=at(entryOffset,10);
			if (!entry) return false;
			unsigned ext=word(entry+8);
			Offset length=dword(entry);
			if (!at(entryOffset,10+ext) || ext>remaining || length>remaining-ext) return false;
			remaining-=ext+length;
			auto &dump=mod.medDumps[i];
			dump.extension.assign(entry+10,entry+10+ext);
			if (length) {
				const Byte *payload=at(dword(entry+4),length);
				if (!payload) return false;
				dump.data.assign(payload,payload+length);
			}
		}
		return true;
	}

	int tempo(unsigned value) const
	{
		if (h.med.spd) return h.medTempo(value);
		if (bpm) return value < 7 ? 112 : (value*rowsPerBeat+2)/4;
		if (mixed && value < 8) return 158;
		if (value && value <= 10) return (734 + value/2)/value;
		return value ? (value*125+16)/33 : 125;
	}

	bool order(unsigned pat)
	{
		if (pat >= h.patnum || h.ordnum >= MP_MAXORDERS) return false;
		h.ord[h.ordnum++] = pat;
		return true;
	}

	bool sequence(const Byte *seq)
	{
		unsigned count = word(seq+40);
		const Byte *blocks = at(Offset(seq-data)+42, count*2);
		if (!blocks || count > MP_MAXORDERS) return false;
		int op[MP_MAXORDERS], visited[MP_MAXORDERS];
		for (unsigned i=0; i<count; ++i)
		{
			op[i] = -1;
			visited[i] = -1;
		}
		Offset offset = dword(seq+32);
		while (offset)
		{
			const Byte *cmd = at(offset, 2);
			if (!cmd) return false;
			unsigned pos = word(cmd);
			if (pos == 0xffff) break;
			if (pos >= count || !at(offset,4) || !at(offset,4+cmd[3])) return false;
			if (cmd[2] == 1) op[pos] = -2;
			if (cmd[2] == 2)
			{
				if (cmd[3] < 2 || word(cmd+4) >= count) return false;
				op[pos] = word(cmd+4);
			}
			offset += 4+cmd[3];
		}
		for (unsigned i=0; i<count; )
		{
			if (visited[i] >= 0)
			{
				if (visited[i] >= h.ordnum) return false;
				h.restart = visited[i];
				break;
			}
			visited[i] = h.ordnum;
			if (op[i] == -2) break;
			if (op[i] >= 0) { i = op[i]; continue; }
			unsigned pat = word(blocks+2*i++);
			if (pat < 0x8000 && !order(pat)) return false;
		}
		return true;
	}

	bool orders()
	{
		unsigned count = word(song+506);
		if (!count || count > MP_MAXORDERS) return false;
		if (version < 2)
		{
			for (unsigned i=0; i<count; ++i)
				if (!order(song[508+i])) return false;
			return true;
		}
		unsigned tracks = word(song+520), sequences = word(song+522);
		if (!tracks || tracks > 64 || !sequences) return false;
		h.channum = tracks;
		const Byte *table = at(dword(song+508), sequences*4);
		const Byte *sections = at(dword(song+512), count*2);
		if (!table || !sections) return false;
		for (unsigned i=0; i<count; ++i)
		{
			unsigned index = word(sections+2*i);
			if (index >= sequences) return false;
			const Byte *seq = at(dword(table+4*index),42);
			if (!seq || !sequence(seq)) return false;
		}
		return h.ordnum != 0;
	}

	void effect(Byte *note, Byte *out, int cmd, int arg, bool sevenBit) const
	{
		int legacyTempo=0;
		if (cmd==15 && arg && arg<=0xf0 && !h.medSPD() && !h.medRowsPerBeat)
			legacyTempo=!eight && arg<3 ? 112 : clamp(tempo(arg),1,255);
		MEDPatternEffect::decode(note,out,cmd,arg,h,midi,sevenBit,legacyTempo);
	}

	// Compressed blocks have no stored byte count. Stop at the next
	// structure in file order, even when the block table is out of order.
	Offset packedEnd(Offset offset, const Byte *blocks, const Byte *samples) const
	{
		Offset end = size;
		auto limit = [&](Offset p) { if (p>offset && p<end) end=p; };
		for (unsigned field : {8u,16u,24u,32u}) limit(dword(data+field));
		if (expansion)
		{
			for (unsigned field : {0u,4u,12u,20u,32u,40u,44u}) limit(dword(expansion+field));
			if (at(dword(data+32),56)) limit(dword(expansion+52));
		}
		for (unsigned i=0; i<h.patnum; ++i) limit(dword(blocks+4*i));
		for (unsigned i=0; i<h.insnum; ++i) limit(dword(samples+4*i));
		return end;
	}

	mp_sint32 pattern(unsigned index, Offset offset, Offset end)
	{
		const unsigned head = version ? 8 : 2;
		const Byte *block = at(offset,head);
		if (!block) return MP_LOADER_FAILED;
		unsigned tracks = version ? word(block) : block[0];
		unsigned rows = 1 + (version ? word(block+2) : block[1]);
		if (!tracks || tracks > 64 || rows > 3200) return MP_LOADER_FAILED;
		const unsigned cells = rows*tracks;
		const unsigned cellBytes = version ? 4 : 3;
		const Byte *body = at(offset+head,packed ? 0 : cells*cellBytes);
		if (!body) return MP_LOADER_FAILED;
		MMDCReader reader = {body,data+end,0,false};
		const Byte *pages[MP_NUMEFFECTS-1] = {};
		unsigned extra = 0;
		bool sevenBit = false;
		if (version && dword(block+4))
		{
			const Byte *info = at(dword(block+4),20);
			if (!info) return MP_LOADER_FAILED;
			if (dword(info))
			{
				const unsigned count=(rows+31)/32;
				const Byte *mask=at(dword(info),count*4);
				if (!mask) return MP_LOADER_FAILED;
				if (mod.medHighlights.size()<=index) mod.medHighlights.resize(index+1);
				auto &words=mod.medHighlights[index];
				words.resize(count);
				for (unsigned j=0; j<count; ++j) words[j]=dword(mask+j*4);
			}
			const Byte *ext = at(dword(info+16),4);
			sevenBit = ext && dword(ext);
			if (dword(info+12))
			{
				const Byte *table = at(dword(info+12),4);
				if (!table) return MP_LOADER_FAILED;
				extra = std::min<unsigned>(word(table),MP_NUMEFFECTS-1);
				if (!at(dword(info+12),4+4*extra)) return MP_LOADER_FAILED;
				for (unsigned i=0; i<extra; ++i)
				{
					pages[i] = at(dword(table+4+i*4),cells*2);
					if (!pages[i]) return MP_LOADER_FAILED;
				}
			}
		}
		TXMPattern &pat = mod.phead[index];
		pat.rows = rows;
		pat.channum = tracks;
		pat.medTracks = tracks;
		pat.medPages = extra;
		pat.effnum = extra+1;
		h.channum = std::max<unsigned>(h.channum,tracks);
		unsigned stride = 2+pat.effnum*2;
		pat.patternData = new(std::nothrow) Byte[cells*stride]();
		if (!pat.patternData) return MP_OUT_OF_MEMORY;
		const int transpose = h.med.noteOffset;
		for (unsigned i=0; i<cells; ++i)
		{
			Byte cell[3];
			if (packed && !reader.read(cell)) return MP_LOADER_FAILED;
			const Byte *src = packed ? cell : body+i*cellBytes;
			Byte *slot = pat.patternData+i*stride;
			int n = src[0] & (version ? 127 : 63);
			if (n)
			{
				n += transpose;
				while (n > 120) n -= 12;
				slot[0] = std::max(1,n);
			}
			else if (version && src[0] == 128) slot[0] = XModule::NOTE_CUT;
			if (version)
			{
				slot[1] = src[1]&63;
				effect(slot,slot+2,src[2],src[3],sevenBit);
			}
			else
			{
				slot[1] = (src[1]>>4) | ((src[0]&128)>>3) | ((src[0]&64)>>1);
				effect(slot,slot+2,src[1]&15,src[2],false);
			}
			for (unsigned j=0; j<extra; ++j)
				effect(slot,slot+4+j*2,pages[j][2*i],pages[j][2*i+1],sevenBit);
		}
		return reader.remaining ? MP_LOADER_FAILED : MP_OK;
	}

	// All waveform offsets are relative to the synth header. Wave zero in a
	// hybrid instrument has a six-byte PCM header instead of a word count.
	const Byte *synthWave(const Byte *synth, unsigned index) const
	{
		Offset base = synth-data;
		if (index >= word(synth+20) || !at(base,278+4*(index+1))) return NULL;
		Offset relative = dword(synth+278+4*index);
		if (relative < 278+4*word(synth+20) || relative > size-base) return NULL;
		return at(base+relative,2);
	}

	// EN1/EN2 treat a waveform as 128 signed volume values. Approximate
	// it with the editor's twelve points, retaining the largest bends.
	bool waveEnvelope(const Byte *synth, unsigned index, bool loop, TEnvelope &env)
	{
		const Byte *wave = synthWave(synth,index);
		if (!wave) return false;
		bool pcm = !index && word(synth+4)==0xfffe;
		if (pcm && (!at(wave-data,6) || word(wave+4)!=0)) return false;
		unsigned bytes = pcm ? dword(wave) : 2*word(wave);
		const Byte *values = at(wave-data+(pcm ? 6 : 2),bytes);
		if (!values || bytes<128) return false;
		const unsigned speed = std::max<unsigned>(1,synth[18]);
		unsigned positions[12] = {0,127};
		env.num = 2;
		while (env.num<12)
		{
			int largest = 0;
			unsigned insert = 0, pos = 0;
			for (unsigned j=1; j<env.num; ++j)
			{
				int a=positions[j-1], b=positions[j];
				int first=signedByte(values[a]), last=signedByte(values[b]);
				for (int k=a+1; k<b; ++k)
				{
					int estimate = first+(last-first)*(k-a)/(b-a);
					int error = signedByte(values[k])-estimate;
					if (error<0) error=-error;
					if (error>largest) { largest=error; insert=j; pos=k; }
				}
			}
			if (!largest) break;
			for (unsigned j=env.num; j>insert; --j) positions[j]=positions[j-1];
			positions[insert]=pos;
			++env.num;
		}
		for (unsigned j=0; j<env.num; ++j)
		{
			env.env[j][0] = positions[j]*speed;
			env.env[j][1] = signedByte(values[positions[j]])+128;
		}
		if (loop) { env.type |= 4; env.loope=env.num-1; }
		return true;
	}

	// Retain a vibrato approximation when exporting to XM.
	void initialWave(const Byte *synth, unsigned &depth, unsigned &rate)
	{
		const Byte *table=synth+150;
		unsigned count=std::min<unsigned>(word(synth+16),128);
		for (unsigned i=0; i<count; )
		{
			unsigned op=table[i++];
			if (op<0x80) break;
			if (i>=count || op<0xf0 || op>0xf5) break;
			unsigned value=table[i++];
			if (op==0xf4) depth=value;
			if (op==0xf5) rate=(value+1)/2; // MED cycle 512, XM cycle 256
		}
	}

	// Provide an editable approximation for XM export and sample preview.
	mp_sint32 envelope(const Byte *synth, TXMSample &sample)
	{
		TEnvelope env = {};
		unsigned speed = std::max<unsigned>(1,synth[18]), tick = 0, volume = 64;
		unsigned count = std::min<unsigned>(word(synth+14),128);
		const Byte *table = synth+22;
		for (unsigned i=0; i<count && env.num<12 && tick < 65535; )
		{
			unsigned op = table[i++];
			if (op <= 64)
			{
				volume = op;
				env.env[env.num][0] = tick;
				env.env[env.num++][1] = volume*4;
				tick += speed;
				continue;
			}
			if (i >= count) break;
			unsigned value = table[i++];
			if ((op == 0xf4 || op == 0xf5) && !env.num && !tick)
			{
				if (!waveEnvelope(synth,value,op==0xf5,env)) return MP_LOADER_FAILED;
				break;
			}
			if (op == 0xf0) speed = std::max(1u,value);
			else if (op == 0xf1) tick += value*speed;
			else if (op == 0xf2 && value && env.num)
			{
				tick += ((volume+value-1)/value)*speed;
				env.env[env.num++][0] = std::min(tick,65535u);
				break;
			}
			else break;
		}
		if (env.num < 2) return MP_OK;
		env.type |= 1;
		if (!mod.addVolumeEnvelope(env)) return MP_OUT_OF_MEMORY;
		sample.venvnum = ++h.volenvnum;
		return MP_OK;
	}

	mp_sint32 loadProgram(unsigned index, const Byte *synth)
	{
		if (!mod.medBank)
		{
			mod.medBank.reset(new(std::nothrow) MEDBank);
			if (!mod.medBank) return MP_OUT_OF_MEMORY;
		}
		auto &prog = mod.medBank->programs[index];
		prog.reset(new(std::nothrow) MEDProgram);
		if (!prog) return MP_OUT_OF_MEMORY;
		prog->count = word(synth+20);
		prog->hybrid = word(synth+4)==0xfffe;
		const Byte *hold = entry(4,index,2);
		prog->hold = hold ? hold[0] : 0;
		prog->decay = hold ? hold[1] : 0;
		prog->volume.length = std::min<unsigned>(word(synth+14),128);
		prog->waveform.length = std::min<unsigned>(word(synth+16),128);
		prog->volume.speed = synth[18];
		prog->waveform.speed = synth[19];
		memcpy(prog->volume.bytes,synth+22,128);
		memcpy(prog->waveform.bytes,synth+150,128);

		if (prog->count==1) return MP_OK;
		prog->extra.reset(new(std::nothrow) TXMSample[prog->count-1]());
		if (!prog->extra) return MP_OUT_OF_MEMORY;
		for (unsigned i=1; i<prog->count; ++i)
		{
			const Byte *wave = synthWave(synth,i);
			if (!wave) return MP_LOADER_FAILED;
			unsigned length = 2*word(wave);
			// Limit allocations even when the file repeats a waveform pointer.
			if (!length || length>size-waveBytes || !at(wave-data+2,length)) return MP_LOADER_FAILED;
			waveBytes+=length;
			TXMSample &s = prog->extra[i-1];
			s.type = 1;
			s.samplen = s.looplen = length;
			s.sample = reinterpret_cast<mp_sbyte *>(TXMSample::allocPaddedMem(length));
			if (!s.sample) return MP_OUT_OF_MEMORY;
			memcpy(s.sample,wave+2,length);
			s.postProcessSamples();
		}
		return MP_OK;
	}

	mp_sint32 instrument(unsigned index, Offset offset)
	{
		TXMInstrument &ins = mod.instr[index];
		const Byte *meta = primarySong + index*8;
		const Byte *name = entry(20,index,1);
		if (name) memcpy(ins.name,name,std::min<unsigned>(MP_MAXTEXT-1,word(expansion+26)));
		const Byte *ext=entry(4,index,3);
		h.med.midi[index]={meta[4],meta[5],Byte(ext ? ext[2] : 0),0,!offset && meta[4]!=0};
		if (!offset) {
			if (meta[4]) h.med.midi[index].volumePlusOne=1+std::min<unsigned>(64,meta[6]);
			return MP_OK;
		}
		const Byte *header = at(offset,6);
		if (!header) return MP_LOADER_FAILED;
		unsigned type = word(header+4);
		Offset bytes = dword(header);
		const Byte *synth = NULL;
		bool waveform = type == 0xffff;
		unsigned depth=0, rate=0;
		if (waveform || type == 0xfffe)
		{
			synth = at(offset,282);
			if (!synth || word(synth+20)>64) return MP_LOADER_FAILED;
			if (!word(synth+20)) return MP_OK;
			mp_sint32 result=loadProgram(index,synth);
			if (result!=MP_OK) return result;
			initialWave(synth,depth,rate);
			const Byte *wave=synthWave(synth,0);
			if (!wave) return MP_LOADER_FAILED;
			offset = wave-data;
			if (!waveform && !at(offset,6)) return MP_LOADER_FAILED;
			bytes = waveform ? 2*word(wave) : dword(wave);
			type = waveform ? 0 : word(wave+4);
		}
		if (type == 0x18) type = 0x10;
		if ((type & ~0x77u) || !bytes) return bytes ? MP_LOADER_FAILED : MP_OK;
		const bool wide = type&16, stereo = type&32, delta = type&64;
		// MED Packer's TTUNE declares the entire final record length.
		// Accept that convention only for a plain sample ending at EOF.
		if (packed && !synth && !type && index+1==h.insnum && bytes==size-offset && bytes>6)
			bytes-=6;
		const Byte *pcm = at(offset+(waveform ? 2 : 6),bytes);
		if (!pcm || (wide && (bytes&1))) return MP_LOADER_FAILED;
		if (stereo && bytes > (size-Offset(pcm-data))/2) return MP_LOADER_FAILED;
		static const Byte octaves[] = {1,5,3,2,4,6,7,1};
		unsigned count = octaves[type&7];
		if (h.smpnum+count > MP_MAXSAMPLES) return MP_LOADER_FAILED;
		if (h.smpnum+count > mod.sampleCapacity() &&
		    !mod.reserveTables(h.insnum,std::min<unsigned>(MP_MAXSAMPLES,
		        std::max<unsigned>(h.smpnum+count,mod.sampleCapacity()*2))))
			return MP_OUT_OF_MEMORY;
		unsigned length = (bytes >> wide) / ((1u<<count)-1);
		if (!length) return MP_LOADER_FAILED;
		const Byte *fine = entry(4,index,4);
		const Byte *flags = entry(4,index,6);
		const Byte *loop = entry(4,index,18);
		Offset start = loop ? dword(loop+10) : 2*word(meta);
		Offset repeat = loop ? dword(loop+14) : 2*word(meta+2);
		bool looping = loop ? (flags[5]&1) : word(meta+2)>1;
		const Byte *hold = entry(4,index,2);
		unsigned envelopeIndex = 0;
		MEDHoldDecay &gate=h.med.sampleGate[index];
		if (hold && !synth) gate={hold[0],hold[1]};
		if (gate.hold)
		{
			TEnvelope env;
			gate.apply(env);
			if (!mod.addVolumeEnvelope(env)) return MP_OUT_OF_MEMORY;
			envelopeIndex = ++h.volenvnum;
		}
		ins.samp = count;
		// In IFFOCT, the lowest note range selects the longest waveform.
		static const Byte octaveMap[][8] = {
			{1,1,0,0,0,0,0,0}, {2,2,1,1,0,0,0,0}, {3,3,2,2,1,0,0,0},
			{4,3,2,1,1,0,0,0}, {5,4,3,2,1,0,0,0}, {6,5,4,3,2,1,0,0}
		};
		for (int n=0; n<120; ++n)
		{
			int oct = clamp((n+signedByte(meta[7]))/12-3,0,7);
			ins.snum[n] = h.smpnum + (count > 1 ? octaveMap[count-2][oct] : 0);
		}
		for (unsigned k=0; k<count; ++k)
		{
			TXMSample &s = mod.smp[h.smpnum++];
			memcpy(s.name,ins.name,sizeof(s.name));
			s.flags = 1;
			s.vol = flags && (flags[5]&4) ? 0 : XModule::vol64to255(meta[6]);
			s.finetune = fine ? XModule::modfinetunes[fine[3]&15] : 0;
			int shift = (type&7)==7 || (waveform && version<3) ? -24 : 0;
			if (count > 1) shift += (int(k)-int(count)+1+(count>=5))*12;
			s.relnote = clamp(signedByte(meta[7])+shift,-96,95);
			s.samplen = length;
			s.type = wide ? 16 : 0;
			if (waveform)
			{
				s.type |= 1;
				s.looplen = length;
			}
			else if (looping && start < length && repeat)
			{
				s.loopstart = start;
				s.looplen = std::min(repeat,length-start);
				s.type |= flags && (flags[5]&8) ? 2 : 1;
			}
			s.venvnum = envelopeIndex;
			if (synth)
			{
				s.vibdepth = depth;
				s.vibrate = rate;
				mp_sint32 result = envelope(synth,s);
				if (result != MP_OK) return result;
			}
			s.sample = reinterpret_cast<mp_sbyte *>(mod.allocSampleMem(length<<wide));
			if (!s.sample) return MP_OUT_OF_MEMORY;
			// MED stereo is planar, with the length specified per channel.
			int prev[2] = {};
			for (unsigned j=0; j<length; ++j, pcm += wide ? 2 : 1)
			{
				int sum = 0;
				for (int ch=0; ch<=(stereo ? 1 : 0); ++ch)
				{
					const Byte *p = pcm+ch*bytes;
					int v = (wide ? word(p) : *p) + (delta ? prev[ch] : 0);
					prev[ch] = wide ? mp_sword(v) : mp_sbyte(v);
					sum += prev[ch];
				}
				if (stereo) sum /= 2;
				if (wide) reinterpret_cast<mp_sword *>(s.sample)[j] = sum;
				else s.sample[j] = sum;
			}
			length *= 2;
			start *= 2;
			repeat *= 2;
		}
		return MP_OK;
	}

	mp_sint32 read()
	{
		if (!primarySong || !song || (dword(data+32) && !expansion) || !readDumps()) return MP_LOADER_FAILED;
		h.patnum = word(song+504);
		h.insnum = primarySong[787];
		if (!h.patnum || h.patnum > MP_MAXPATTERNS || h.insnum > 63 || !orders())
			return MP_LOADER_FAILED;
		if (!mod.reserveTables(h.insnum,h.insnum)) return MP_OUT_OF_MEMORY;
		const Byte *blocks = at(dword(header+16),h.patnum*4);
		// A block can inherit a MIDI instrument from a previous block.
		for (unsigned i=0;i<h.insnum;++i)
			if (primarySong[8*i+4] && primarySong[8*i+4]<=16) midi=true;
		const Byte *samples = at(dword(data+24),h.insnum*4);
		if (!blocks || (!samples && h.insnum)) return MP_LOADER_FAILED;
		eight = song[767]&64;
		if (eight) {
			h.med.channels=5;
			while (h.med.channels<8 && (!expansion || !expansion[36+h.med.channels-4]))
				++h.med.channels;
		} else if (version<2) h.med.channels=4;
		if (h.med.channels) h.med.rawSpeed=std::min<unsigned>(word(song+764),240);
		if (expansion && dword(expansion+32)) {
			const Byte *rgb=at(dword(expansion+32),16);
			if (!rgb) return MP_LOADER_FAILED;
			for (unsigned i=0;i<8;++i) h.med.colors[i]=word(rgb+2*i)&0xfff;
			h.med.hasPalette=true;
		}
		if (expansion && dword(expansion+40)) {
			const Byte *notation=at(dword(expansion+40),MEDNotation::Bytes);
			if (!notation) return MP_LOADER_FAILED;
			h.med.notation.read(notation);
		}
		mixed = song[768]&128;
		bpm = song[768]&32;
		hexVolume = song[767]&16;
		h.med.noteOffset = version==3 ? 12 : 36;
		h.med.playTranspose = signedByte(song[766]);
		h.med.filterOn = (song[767]&1)!=0;
		h.med.decimalVolume = !hexVolume;
		h.med.slideFirstTick = !(song[767]&32);
		rowsPerBeat = (song[768]&31)+1;
		h.med.spd=!bpm && (eight || (version<2 && !mixed && word(song+764) && word(song+764)<=240));
		if (h.med.spd) h.med.savedBeat=rowsPerBeat;
		h.flags |= XModule::MODULE_MEDTIMING;
		h.speed = clamp(tempo(word(song+764)),1,XModule::MED_MAX_BPM);
		h.tempo = clamp(song[769],1,32);
		if (bpm && (word(song+764)>=7 || (h.med.channels && word(song+764)))) {
			h.medBPM=word(song+764);
			h.medRowsPerBeat=rowsPerBeat;
			if (h.med.channels) h.speed=h.medTempo(h.medBPM);
		}
		h.mainvol = song[786] ? XModule::vol64to255(song[786]) : 255;
		strcpy(h.tracker, version < 2 ? "OctaMED" : "MED SoundStudio");
		memcpy(h.sig,data,4);
		// FileFormat.doc shares the first expansion except nextmod and songname.
		if (songExpansion)
		{
			Offset len = std::min<Offset>(MP_MAXTEXT-1,dword(songExpansion+48));
			const Byte *name = at(dword(songExpansion+44),len);
			if (name) memcpy(h.name,name,len);
		}
		if (expansion)
		{
			const Offset length=dword(expansion+16);
			const Byte *annotation=at(dword(expansion+12),length);
			if (annotation && length) {
				mod.allocateSongMessage(length+1);
				if (!mod.message) return MP_OUT_OF_MEMORY;
				memcpy(mod.message,annotation,length);
			}
		}
		for (unsigned i=0; i<h.patnum; ++i)
		{
			const Offset offset = dword(blocks+4*i);
			mp_sint32 result = pattern(i,offset,packed ? packedEnd(offset,blocks,samples) : size);
			if (result != MP_OK) return result;
		}
		if (h.med.spd && h.ordnum && h.ord[0]<h.patnum)
			h.med.detectedRows=mod.phead[h.ord[0]].regularPulse();
		const bool freePan = version==3 || (version==2 && mixed && (dword(song+528)&2));
		const Byte *pans = freePan ? at(dword(song+524),h.channum) : NULL;
		const Byte *volumes = version>=2 ? at(dword(song+516),h.channum) : song+770;
		if (version>=2 && dword(song+516) && !volumes) return MP_LOADER_FAILED;
		for (unsigned i=0; i<h.channum; ++i)
			h.pan[i] = pans ? pan(pans[i]) : ((i+1)&2 ? 255 : 0);
		// The v4 VOL page edits all sixteen entries, even if no block
		// uses the upper tracks. SoundStudio stores a variable-size table.
		if (volumes) for (unsigned i=0; i<(version>=2 ? h.channum : 16); ++i)
			h.trackGain[i] = 1+std::min<unsigned>(volumes[i],64);
		for (unsigned i=0; i<h.insnum; ++i)
		{
			mp_sint32 result = instrument(i,dword(samples+4*i));
			if (result != MP_OK) return result;
		}
		// Only interpret our own complete tag pair. Older expansion
		// structures may end before the tag list starts.
		if (expansion && at(dword(data+32),MEDMidiTags::Offset+16)) {
			const auto *tag=expansion+MEDMidiTags::Offset;
			if (dword(tag)==MEDMidiTags::Low && dword(tag+8)==MEDMidiTags::High) {
				for (unsigned i=0;i<h.insnum;++i)
					if (dword(tag+4+8*(i/32)) & (1u<<(i%32))) h.med.midi[i].midiOnly=true;
			}
		}
		mod.postLoadAnalyser();
		mod.postProcessSamples();
		if (mod.medBank) mod.medBank->bindSamples(mod);
		return MP_OK;
	}
};
}

// Keep the other songs independent of the source file (which can be a
// decompressor's temporary file). Collect only reachable song data, never
// another copy of the PCM/synth bank. Offsets are relative to each record
// until the writer knows the final positions in the new module.
struct MEDCollection::Reader
{
	XMFile &file;
	Offset size, remaining;
	Record &record;

	bool read(Offset pos,void *out,Offset count)
	{
		if (!pos || pos>size || count>size-pos) return false;
		file.seekWithBaseOffset(pos);
		return file.read(out,1,count)==mp_sint32(count);
	}

	Offset source(unsigned field) const { return dword(record.bytes.data()+field); }
	unsigned number(unsigned field) const { return word(record.bytes.data()+field); }

	bool append(Offset pos,Offset count)
	{
		const Offset length=count+(count&1);
		if (!count || length<count || length>remaining || pos>size || count>size-pos) return false;
		remaining-=length;
		unsigned start=record.bytes.size();
		record.bytes.resize(start+length);
		return read(pos,record.bytes.data()+start,count);
	}

	bool follow(unsigned field,Offset count)
	{
		const unsigned start=record.bytes.size();
		if (!append(source(field),count)) return false;
		record.links.push_back({field,start});
		return true;
	}

	bool sequences()
	{
		const unsigned tracks=number(520), count=number(522), sections=number(506);
		if (!tracks || tracks>64 || !count || !sections) return false;
		if (!follow(512,2*sections) || (source(516) && !follow(516,tracks)) ||
		    (source(524) && !follow(524,tracks))) return false;
		const unsigned table=record.bytes.size();
		if (!follow(508,4*count)) return false;
		for (unsigned i=0; i<count; ++i) {
			const unsigned seq=record.bytes.size();
			if (!follow(table+4*i,42)) return false;
			const unsigned length=number(seq+40);
			if (length && !append(source(table+4*i)+42,length*2)) return false;
			Offset cmd=source(seq+32);
			if (!cmd) continue;
			record.links.push_back({seq+32,unsigned(record.bytes.size())});
			// Commands are variable length, with a final $ffff position.
			// Do not insert alignment padding between them.
			const Offset begin=cmd;
			for (;;) {
				Byte head[4];
				if (!read(cmd,head,2)) return false;
				if (word(head)==0xffff) { cmd+=2; break; }
				if (!read(cmd,head,4) || cmd-begin>remaining) return false;
				cmd+=4+head[3];
			}
			if (!append(begin,cmd-begin)) return false;
		}
		return true;
	}

	bool block(unsigned field,bool mmd0)
	{
		const unsigned start=record.bytes.size();
		if (mmd0) {
			Byte head[2];
			if (!read(source(field),head,2) || !head[0] || head[0]>64) return false;
			unsigned cells=head[0]*(head[1]+1);
			if (8+4*cells>remaining) return false;
			remaining-=8+4*cells;
			record.bytes.resize(start+8+4*cells);
			record.links.push_back({field,start});
			Byte *out=record.bytes.data()+start;
			out[1]=head[0];
			out[3]=head[1];
			// Expand backwards in the final buffer. Keep original MED
			// effects, including commands the editor cannot represent.
			out+=8;
			if (!read(source(field)+2,out,3*cells)) return false;
			while (cells--) {
				const Byte *in=out+3*cells;
				Byte *dest=out+4*cells;
				dest[3]=in[2];
				dest[2]=in[1]&15;
				dest[1]=(in[1]>>4) | ((in[0]&128)>>3) | ((in[0]&64)>>1);
				dest[0]=in[0]&63;
			}
			return true;
		}
		if (!follow(field,8)) return false;
		unsigned tracks=number(start), rows=number(start+2)+1;
		if (!tracks || tracks>64 || rows>3200) return false;
		unsigned cells=tracks*rows;
		if (!append(source(field)+8,4*cells)) return false;
		if (!source(start+4)) return true;
		const unsigned info=record.bytes.size();
		if (!follow(start+4,36)) return false;
		if (source(info) && !follow(info,4*((rows+31)/32))) return false;
		if (source(info+4) && !follow(info+4,source(info+8))) return false;
		unsigned pages=0;
		if (source(info+12)) {
			const unsigned table=record.bytes.size();
			if (!follow(info+12,4)) return false;
			pages=number(table);
			if (pages && !append(source(info+12)+4,4*pages)) return false;
			for (unsigned i=0; i<pages; ++i)
				if (!follow(table+4+4*i,2*cells)) return false;
		}
		if (source(info+16)) {
			const unsigned table=record.bytes.size();
			if (!follow(info+16,4)) return false;
			if (source(table) && (cells>remaining/(1+pages) || !follow(table,cells*(1+pages)))) return false;
		}
		return true;
	}

	bool capture(const Byte *header,const Byte *exp,unsigned version)
	{
		if (!append(dword(header+8),788)) return false;
		const unsigned count=number(504);
		if (!count || !append(dword(header+16),4*count)) return false;
		if (version>=2 && !sequences()) return false;
		for (unsigned i=0; i<count; ++i)
			if (!block(788+4*i,version==0)) return false;
		if (exp && dword(exp+44) && dword(exp+48)) {
			const Offset length=dword(exp+48);
			if (length>remaining || length>size || dword(exp+44)>size-length) return false;
			remaining-=length;
			record.title.resize(length);
			if (!read(dword(exp+44),record.title.data(),length)) return false;
		}
		// Followed pointers can be nested. Write them in field order so
		// export never has to seek backwards or copy a whole pattern bank.
		std::sort(record.links.begin(),record.links.end(),[](const Link &a,const Link &b) {
			return a.field<b.field;
		});
		return true;
	}
};

bool MEDCollection::capture(const SYSCHAR *path,unsigned selected)
{
	clear();
	linked=true;
	XMFile file(path);
	Byte first[52];
	if (!file.isOpen() || file.read(first,1,52)!=52 || !first[51] || selected>first[51]) return false;
	const Offset size=dword(first+4);
	if (size<52 || size>0x7fffffff || size>file.sizeWithBaseOffset()) return false;
	// Bound duplicate references even if many songs alias the same blocks.
	Offset remaining=std::min<Offset>(size,0x3fffffff)*2;
	unsigned count=0;
	version=first[3]-'0';
	current=selected;
	songs.resize(first[51]+1);
	auto read=[&](Offset pos,void *out,Offset bytes) {
		file.seekWithBaseOffset(pos);
		return file.read(out,1,bytes)==mp_sint32(bytes);
	};
	walkSongs(first,size,read,[&](unsigned i,Offset,const Byte *header,const Byte *exp) {
		if (header[3]!=first[3] && !(version==0 && header[3]=='T')) return false;
		if (!i && exp) memcpy(channelSplit,exp+36,sizeof(channelSplit));
		if (i!=current) {
			Reader reader={file,size,remaining,songs[i]};
			if (!reader.capture(header,exp,version)) return false;
			remaining=reader.remaining;
		}
		++count;
		return true;
	});
	if (count!=songs.size()) songs.clear();
	return available();
}

MEDSongList::MEDSongList(const SYSCHAR *path)
{
	XMFile file(path);
	Byte first[52];
	if (!file.isOpen() || file.read(first,1,52)!=52 || !first[51]) return;
	const Offset size=dword(first+4);
	if (size<52 || size>0x7fffffff || size>file.sizeWithBaseOffset()) return;
	auto read=[&](Offset pos,void *out,Offset count) {
		file.seekWithBaseOffset(pos);
		return file.read(out,1,count)==mp_sint32(count);
	};
	walkSongs(first,size,read,[&](unsigned i,Offset,const Byte *,const Byte *exp) {
		char prefix[8], title[MP_MAXTEXT]={};
		std::snprintf(prefix,sizeof(prefix),"%u. ",i+1);
		if (exp) {
			const Offset name=dword(exp+44), length=std::min<Offset>(sizeof(title)-1,dword(exp+48));
			if (name && name<=size && length && length<=size-name && read(name,title,length)) {
				// Keep file data out of MUI's escape sequences.
				for (char *p=title; *p; ++p) if (Byte(*p)<32) *p=' ';
			} else title[0]=0;
		}
		labels.push_back(std::string(prefix)+(title[0]?title:"Untitled"));
		return true;
	});
}

const char *LoaderMED::identifyModule(const mp_ubyte *bytes)
{
	return !memcmp(bytes,"MMD",3) && (bytes[3]=='C' || (bytes[3]>='0' && bytes[3]<='3')) ? "MED" : NULL;
}

mp_sint32 LoaderMED::load(XMFileBase &file, XModule *module)
{
	module->cleanUp();
	if (!module->phead) return MP_OUT_OF_MEMORY;
	Byte header[52];
	file.seekWithBaseOffset(0);
	if (file.read(header,1,52)!=52 || !identifyModule(header)) return MP_LOADER_FAILED;
	Offset size = dword(header+4);
	if (size<52 || size>file.sizeWithBaseOffset() || size>0x7fffffff) return MP_LOADER_FAILED;
	std::unique_ptr<Byte[]> bytes(new(std::nothrow) Byte[size]);
	if (!bytes) return MP_OUT_OF_MEMORY;
	memcpy(bytes.get(),header,52);
	if (file.read(bytes.get()+52,1,size-52)!=mp_sint32(size-52)) return MP_LOADER_FAILED;
	Offset offset=0;
	if (songIndex) {
		walkSongs(header,size,[&](Offset pos,void *out,Offset count) {
			memcpy(out,bytes.get()+pos,count);
			return true;
		},[&](unsigned i,Offset pos,const Byte *,const Byte *) {
			if (i!=songIndex) return true;
			offset=pos;
			return false;
		});
		if (!offset) return MP_LOADER_FAILED;
	}
	return MED(bytes.get(),size,*module,offset).read();
}

bool XModule::prepareMEDEditor(unsigned channels)
{
	if (getType()!=ModuleType_MED || channels<header.channum || channels>64 ||
	    header.insnum*16>MP_MAXSAMPLES || !reserveTables(256,MP_MAXSAMPLES)) return false;

	// The MED loader packs each instrument's samples consecutively. Move
	// descriptors backwards into the editor's 16 slots per instrument. PCM
	// stays in the sample pool, including wave zero of live synth programs.
	unsigned count=0;
	for (unsigned i=0;i<header.insnum;++i) count+=instr[i].samp;
	if (count!=header.smpnum) return false;
	for (unsigned i=header.insnum;i-- > 0;) {
		auto &ins=instr[i];
		const unsigned base=i*16;
		count-=ins.samp;
		for (unsigned j=ins.samp;j-- > 0;) smp[base+j]=smp[count+j];
		for (unsigned j=ins.samp;j<16;++j) smp[base+j]=TXMSample();
		for (auto &index : ins.snum)
			index=ins.samp ? base+(index-count) : base;
	}
	header.smpnum=header.insnum*16;

	// With Hold off the file needs no envelope. The editor still needs a
	// separate one per instrument so enabling Hold cannot affect a neighbour.
	// Keep existing synth previews and share a gate across IFFOCT octaves.
	for (unsigned i=0;i<header.insnum;++i) {
		if (!instr[i].samp || smp[i*16].venvnum) continue;
		TEnvelope env;
		MEDHoldDecay{}.apply(env);
		if (!addVolumeEnvelope(env)) return false;
		header.volenvnum=numVEnvs;
		for (unsigned j=0;j<instr[i].samp;++j) smp[i*16+j].venvnum=numVEnvs;
	}

	// Widen tracks and single-command cells together. The tracker expects
	// a volume pair followed by an effect pair. A block with command pages
	// already has at least two pairs and their execution order matters.
	for (unsigned i=0;i<header.patnum;++i) {
		auto &p=phead[i];
		if (p.channum==channels && p.effnum>=2) continue;
		const unsigned in=2+2*p.effnum, out=std::max(6u,in);
		auto *data=new(std::nothrow) Byte[p.rows*channels*out]();
		if (!data) return false;
		const Byte *src=p.patternData;
		for (unsigned row=0;row<p.rows;++row) {
			Byte *dst=data+row*channels*out;
			if (in==out) {
				memcpy(dst,src,p.channum*in);
				src+=p.channum*in;
				continue;
			}
			for (unsigned c=0;c<p.channum;++c,src+=in,dst+=out) {
				dst[0]=src[0]; dst[1]=src[1];
				Byte *fx=dst+(src[2]==0x0c ? 2 : 4);
				fx[0]=src[2]; fx[1]=src[3];
			}
		}
		delete[] p.patternData;
		p.patternData=data;
		p.channum=channels;
		p.effnum=(out-2)/2;
	}
	return true;
}
