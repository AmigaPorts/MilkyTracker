// OctaMED synth playback. Table semantics follow the MMD specification and
// OpenMPT InstrumentSynth.cpp (84ca94216d4b), see docs/OpenMPT-LICENSE.txt.
#include "MEDSynth.h"
#include "XModule.h"
#include <algorithm>

void MEDHoldDecay::apply(TEnvelope &env) const
{
	env={};
	env.type=hold ? 1 : 0;
	env.num=2;
	env.env[0][1]=256;
	if (!hold) {
		env.env[1][0]=32;
		env.env[1][1]=256;
		return;
	}
	if (hold>1) {
		env.env[1][0]=hold-1;
		env.env[1][1]=256;
		++env.num;
	}
	env.env[env.num-1][0]=hold+(decay ? 64/decay : 0);
}

bool MEDHoldDecay::matches(const TEnvelope &env) const
{
	if (!(env.type&1)) return !hold;
	if (!hold || env.type!=1 || env.num!=(hold>1 ? 3 : 2)) return false;
	if (env.env[0][0] || env.env[0][1]!=256) return false;
	if (hold>1 && (env.env[1][0]!=hold-1 || env.env[1][1]!=256)) return false;
	return env.env[env.num-1][0]==hold+(decay ? 64/decay : 0) && !env.env[env.num-1][1];
}

MEDProgram::MEDProgram() : volume(), waveform(), hold(0), decay(0), count(0),
                           hybrid(false), identity(NULL), preview() {}

MEDProgram::~MEDProgram()
{
	if (extra)
		for (unsigned i=1; i<count; ++i)
			TXMSample::freePaddedMem(reinterpret_cast<mp_ubyte *>(extra[i-1].sample));
}

const TXMSample *MEDProgram::wave(const TXMSample &base, unsigned index) const
{
	if (index >= count) return NULL;
	return index ? &extra[index-1] : &base;
}

void MEDProgram::Preview::capture(const XModule &module, const TXMSample &s)
{
	rate=s.vibrate;
	depth=s.vibdepth;
	type=points=start=end=0;
	if (!s.venvnum || s.venvnum>module.numVEnvs) return;
	const TEnvelope &env=module.venvs[s.venvnum-1];
	if (!(env.type&1)) return;
	type=env.type;
	points=std::min<unsigned>(env.num,12);
	start=env.loops;
	end=env.loope;
	memcpy(values,env.env,points*sizeof(values[0]));
}

bool MEDProgram::Preview::matches(const XModule &module, const TXMSample &s) const
{
	if (s.vibtype || s.vibsweep) return false;
	Preview current;
	current.capture(module,s);
	return rate==current.rate && depth==current.depth && type==current.type &&
	       points==current.points && start==current.start && end==current.end &&
	       !memcmp(values,current.values,points*sizeof(values[0]));
}

void MEDBank::bindSamples(const XModule &module)
{
	for (unsigned i=0; i<63; ++i)
	{
		if (!programs[i]) continue;
		int n = i < module.header.insnum ? module.instr[i].snum[0] : -1;
		programs[i]->identity = n>=0 && n<module.header.smpnum ? module.smp[n].sample : NULL;
		if (programs[i]->identity) programs[i]->preview.capture(module,module.smp[n]);
	}
}

const MEDProgram *MEDBank::find(unsigned instrument, const TXMSample &base) const
{
	if (!instrument || instrument>63 || !base.sample) return NULL;
	const MEDProgram *prog = programs[instrument-1].get();
	return prog && prog->identity == base.sample ? prog : NULL;
}

void MEDBank::detach(const mp_ubyte *sample)
{
	for (auto &p : programs)
		if (p && p->identity == reinterpret_cast<const mp_sbyte *>(sample))
			p->identity = NULL;
}

void MEDVoice::Cursor::jump(unsigned offset)
{
	pc = offset;
	remaining = wait = 0;
}

void MEDVoice::start(unsigned number, const MEDProgram &program)
{
	*this = MEDVoice();
	instrument = number;
	firstTick = true;
	volume = 256;
	volumeTable.speed = program.volume.speed;
	waveTable.speed = program.waveform.speed;
	hold = program.hold ? program.hold+1 : 0;
	envelope = vibratoWave = 0xff;
}

static int waveValue(const MEDProgram &program, const TXMSample &base, unsigned index, unsigned pos)
{
	const TXMSample *s = program.wave(base,index);
	return s && !(s->type&16) && pos<s->samplen ? s->sample[pos] : 0;
}

void MEDVoice::step(const MEDProgram &program, const TXMSample &base, bool isVolume)
{
	const MEDProgram::Table &table = isVolume ? program.volume : program.waveform;
	Cursor &cursor = isVolume ? volumeTable : waveTable;
	if (!cursor.speed) return;
	if (cursor.remaining) { --cursor.remaining; return; }
	// The current step is scheduled before SPD takes effect. Slides and
	// envelopes continue during waits and after the instruction stream ends.
	cursor.remaining = cursor.speed-1;
	if (isVolume)
	{
		volume = std::max(0,std::min(256,int(volume)+volumeStep));
		if (envelope != 0xff)
		{
			volume = waveValue(program,base,envelope,envPosition)+128;
			if (envPosition<127) ++envPosition;
			else if (loopEnvelope) envPosition=0;
		}
	}
	else slide = std::max(-32768,std::min(32767,slide-pitchStep));

	if (cursor.wait) { --cursor.wait; return; }
	// A JMP may target itself or another JMP. Bound work per audio tick.
	for (unsigned budget=128; budget && cursor.pc<table.length; --budget)
	{
		unsigned op = table.bytes[cursor.pc++];
		if (op<128)
		{
			if (isVolume && op<=64) volume = op*4;
			if (!isVolume && op<program.count) waveform = op;
			return;
		}
		if (op==0xff || op==0xfb) break;
		if (op==0xf6) { if (!isVolume) slide=0; continue; }
		if (op==0xfd) continue;
		if (op==0xfc && !isVolume)
		{
			arpStart = cursor.pc;
			while (cursor.pc<table.length && table.bytes[cursor.pc]<128) ++cursor.pc;
			arpLength = cursor.pc-arpStart;
			arpPosition = 0;
			if (cursor.pc<table.length && table.bytes[cursor.pc]==0xfd) ++cursor.pc;
			return;
		}
		if (cursor.pc>=table.length) break;
		unsigned arg = table.bytes[cursor.pc++];
		switch (op)
		{
			case 0xf0: cursor.speed=arg; break;
			case 0xf1: cursor.wait=arg ? arg-1 : 0; return;
			case 0xf2: case 0xf3:
				if (isVolume) volumeStep = (op==0xf2 ? -4 : 4)*int(arg);
				else pitchStep = (op==0xf2 ? -4 : 4)*int(arg);
				break;
			case 0xf4: case 0xf5:
				if (isVolume)
				{
					envelope = arg<program.count ? arg : 0xff;
					envPosition = 0;
					loopEnvelope = op==0xf5;
				}
				else if (op==0xf4) vibratoDepth=arg;
				else vibratoSpeed=arg;
				break;
			case 0xf7: if (!isVolume) vibratoWave=arg; break;
			case 0xfa: (isVolume ? waveTable : volumeTable).jump(arg); break;
			case 0xfe: cursor.pc=arg; break;
			default: cursor.pc=table.length; return;
		}
	}
	cursor.pc = table.length;
}

void MEDVoice::tick(const MEDProgram &program, const TXMSample &base)
{
	firstTick = false;
	if (hold && !--hold) volumeTable.jump(program.decay);
	step(program,base,true);
	step(program,base,false);
	semitones = 0;
	if (arpLength)
	{
		semitones = program.waveform.bytes[arpStart+arpPosition];
		if (++arpPosition==arpLength) arpPosition=0;
	}
	periodOffset = slide;
	if (vibratoDepth)
	{
		static const mp_sbyte sine[32] = {
			0,12,24,36,45,53,59,63,64,63,59,53,45,36,24,12,
			0,-12,-24,-36,-45,-53,-59,-63,-64,-63,-59,-53,-45,-36,-24,-12
		};
		unsigned pos = phase>>4;
		int value = vibratoWave==0xff ? sine[pos] : waveValue(program,base,vibratoWave,pos);
		periodOffset += value*int(vibratoDepth)/64;
		phase = (phase+vibratoSpeed)&511;
	}
}
