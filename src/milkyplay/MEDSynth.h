// MED synth tables are shared by all voices of an instrument. Only the
// cursors and modulation belong to the channel that is playing a note.
#ifndef MILKYPLAY_MED_SYNTH_H
#define MILKYPLAY_MED_SYNTH_H

#include "MilkyPlayCommon.h"
#include <memory>

struct TXMSample;
struct TEnvelope;
class XModule;

// MED keeps these two values even when several decay rates produce
// exactly the same XM envelope. Keep the original rates across editing.
struct MEDHoldDecay
{
	mp_ubyte hold, decay;
	void apply(TEnvelope &env) const;
	bool matches(const TEnvelope &env) const;
};

struct MEDProgram
{
	enum class Type { Automatic, Synth, Hybrid };
	struct Table
	{
		mp_ubyte length, speed, bytes[128];
	};
	Table volume, waveform;
	mp_ubyte hold, decay, count;
	bool hybrid;

	// Wave zero is the editable sample. Additional waves use the same
	// padding and DMA preparation as normal samples, outside XM's 16 slots.
	const mp_sbyte *identity;
	// XM's generated preview can be saved back to MED only while it
	// still represents the original program.
	struct Preview
	{
		unsigned points, type, start, end, rate, depth;
		mp_uword values[12][2];
		void capture(const XModule &module, const TXMSample &sample);
		bool matches(const XModule &module, const TXMSample &sample) const;
	} preview;
	std::unique_ptr<TXMSample[]> extra;

	MEDProgram();
	~MEDProgram();
	const TXMSample *wave(const TXMSample &base, unsigned index) const;
};

struct MEDBank
{
	std::unique_ptr<MEDProgram> programs[63];
	void bindSamples(const XModule &module);
	const MEDProgram *find(unsigned instrument, const TXMSample &base) const;
	void detach(const mp_ubyte *sample);
};

struct MEDVoice
{
	struct Cursor
	{
		unsigned pc, speed, remaining, wait;
		void jump(unsigned offset);
	};
	Cursor volumeTable, waveTable;
	unsigned instrument, waveform, hold, volume, envelope, envPosition;
	unsigned vibratoWave, vibratoSpeed, vibratoDepth, phase;
	unsigned arpStart, arpLength, arpPosition, semitones;
	int volumeStep, pitchStep, slide, periodOffset;
	bool loopEnvelope, firstTick;

	void start(unsigned number, const MEDProgram &program);
	void tick(const MEDProgram &program, const TXMSample &base);

private:
	void step(const MEDProgram &program, const TXMSample &base, bool isVolume);
};

#endif
