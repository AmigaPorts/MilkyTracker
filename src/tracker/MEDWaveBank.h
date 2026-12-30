#ifndef MILKYTRACKER_MED_WAVE_BANK_H
#define MILKYTRACKER_MED_WAVE_BANK_H

#include "XModule.h"
#include <algorithm>
#include <new>

// Structural changes require stopped voices. Only wave zero is registered
// with XModule. The program owns the remaining padded samples directly.
enum class MEDWaveEdit { Insert, Erase, Resize, Transform, Reset };

class MEDWaveBank
{
	XModule &module;
	MEDProgram &program;
	TXMSample &base;

	TXMSample &wave(unsigned i) { return i ? program.extra[i-1] : base; }
public:
	static bool editable(const TXMSample &w)
	{
		return w.sample && (w.type&19)==1 && !w.loopstart && w.looplen==w.samplen &&
			w.samplen>=2 && w.samplen<=128 && !(w.samplen&1);
	}
private:
	static unsigned capacity(const TXMSample &w)
	{
		return std::min<unsigned>(128,TXMSample::getSampleSizeInBytes(reinterpret_cast<mp_ubyte *>(w.sample)));
	}
	static void release(TXMSample &w)
	{
		TXMSample::freePaddedMem(reinterpret_cast<mp_ubyte *>(w.sample));
	}
	static bool blank(TXMSample &w,unsigned size)
	{
		w.sample=reinterpret_cast<mp_sbyte *>(TXMSample::allocPaddedMem(128));
		if (!w.sample) return false;
		std::fill_n(w.sample,128,0);
		w.samplen=w.looplen=size;
		w.type=1;
		return true;
	}
	// Leave tuning, envelopes and instrument metadata on the mapped sample.
	void exchange(TXMSample &w,TXMSample &replacement)
	{
		if (&w==&base) {
			module.removeSamplePtr(reinterpret_cast<mp_ubyte *>(w.sample));
			module.insertSamplePtr(reinterpret_cast<mp_ubyte *>(replacement.sample));
			program.identity=replacement.sample;
		}
		std::swap(w.sample,replacement.sample);
		std::swap(w.samplen,replacement.samplen);
		std::swap(w.looplen,replacement.looplen);
	}
	bool expand(TXMSample &w)
	{
		if (capacity(w)==128) return true;
		TXMSample next={};
		if (!blank(next,w.samplen)) return false;
		w.restoreOriginalState();
		std::copy_n(w.sample,capacity(w),next.sample);
		exchange(w,next);
		release(next);
		w.postProcessSamples();
		return true;
	}
	static void readCycle(TXMSample &w,mp_sbyte *out)
	{
		w.restoreOriginalState();
		std::copy_n(w.sample,capacity(w),out);
		w.postProcessSamples();
	}
	MEDWaveBank(XModule &m,MEDProgram &p,TXMSample &s) : module(m),program(p),base(s) {}

	bool insert(unsigned pos,unsigned size)
	{
		if (program.count>=64 || size<2 || size>128 || (size&1)) return false;
		std::unique_ptr<TXMSample[]> next(new(std::nothrow) TXMSample[program.count]());
		if (!next) return false;
		const unsigned slot=pos ? pos-1 : 0;
		if (!blank(next[slot],size)) return false;
		next[slot].postProcessSamples();
		for (unsigned i=0;i+1<program.count;++i)
			next[i+(i>=slot)]=program.extra[i];
		if (!pos) exchange(base,next[0]);
		next.swap(program.extra);
		++program.count;
		return true;
	}
	bool erase(unsigned pos)
	{
		if (program.count<2) return false;
		if (!pos) exchange(base,program.extra[0]);
		unsigned slot=pos ? pos-1 : 0;
		release(program.extra[slot]);
		for (;slot+2<program.count;++slot)
			program.extra[slot]=program.extra[slot+1];
		program.extra[slot]={};
		--program.count;
		return true;
	}
	bool interpolate(unsigned a,unsigned b)
	{
		if (a>b) std::swap(a,b);
		if (b>=program.count || a+1>=b || (!a && program.hybrid)) return false;
		for (unsigned i=a;i<=b;++i)
			if (!editable(wave(i))) return false;
		// Reserve all destinations before writing any interpolation results.
		for (unsigned i=a+1;i<b;++i)
			if (!expand(wave(i))) return false;
		mp_sbyte first[128]={},last[128]={};
		readCycle(wave(a),first);
		readCycle(wave(b),last);
		for (unsigned i=a+1;i<b;++i) {
			auto &w=wave(i);
			w.restoreOriginalState();
			for (int j=0;j<128;++j)
				w.sample[j]=first[j]+(last[j]-first[j])*int(i-a)/int(b-a);
			w.postProcessSamples();
		}
		return true;
	}
public:
	static bool apply(XModule &m,unsigned instrument,TXMSample &s,MEDWaveEdit op,unsigned pos,unsigned arg)
	{
		if (!m.medBank || !m.medBank->find(instrument,s)) return false;
		auto &p=*m.medBank->programs[instrument-1];
		if (pos>p.count || (pos==p.count && op!=MEDWaveEdit::Insert) || (!pos && p.hybrid)) return false;
		MEDWaveBank bank(m,p,s);
		if (op==MEDWaveEdit::Transform) return bank.interpolate(pos,arg);
		if (!pos && !editable(s)) return false;
		switch (op) {
		case MEDWaveEdit::Insert: return bank.insert(pos,arg);
		case MEDWaveEdit::Erase: return bank.erase(pos);
		case MEDWaveEdit::Resize: {
			auto &w=bank.wave(pos);
			arg &= ~1u;
			if (!editable(w) || arg<2 || arg>128 || w.samplen==arg) return false;
			if (arg>capacity(w) && !bank.expand(w)) return false;
			w.restoreOriginalState();
			w.samplen=w.looplen=arg;
			w.postProcessSamples();
			return true;
		}
		case MEDWaveEdit::Reset:
			if (p.hybrid || !editable(s) || !bank.expand(s)) return false;
			while (p.count>1) bank.erase(p.count-1);
			p.extra.reset();
			s.restoreOriginalState();
			s.samplen=s.looplen=128;
			std::fill_n(s.sample,128,0);
			s.postProcessSamples();
			p.volume={2,3,{64,0xff}};
			p.waveform={2,3,{0,0xff}};
			return true;
		default: return false;
		}
	}
};
#endif
