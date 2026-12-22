#ifndef MILKYPLAY_MIDI_STREAM_H
#define MILKYPLAY_MIDI_STREAM_H

#include <atomic>
#include <cstring>

#include "MidiRoute.h"

// One replayer producer, one application consumer. CAMD calls must never
// run in the mixer. Status occupies the high byte, as in CAMD MidiMsg.
class MidiStream
{
	enum { Capacity=256, Tracks=256 };
	struct Voice { unsigned char channel,key; bool suppress; };
	Voice voice[Tracks]={};
	unsigned char instrument[Tracks]={},preset[16]={};
	unsigned messages[Capacity];
	std::atomic<unsigned> writePos{0},readPos{0},pulses{0},lost{0};
	unsigned phase=0;
	bool deferredOff=false;
	unsigned pendingTransport=0;
	std::atomic<unsigned> running{0};

	void enqueue(unsigned status,unsigned a=0,unsigned b=0)
	{
		unsigned w=writePos.load(std::memory_order_relaxed);
		if (w-readPos.load(std::memory_order_acquire)>=Capacity) {
			lost.store(1,std::memory_order_release);
			return;
		}
		messages[w%Capacity]=(status<<24)|(a<<16)|(b<<8);
		writePos.store(w+1,std::memory_order_release);
	}
public:
	bool clockIn;
	bool linkIn=false;
	bool external() const { return clockIn || linkIn; }
	const bool output;
	unsigned divisor; // zero disables clock output
	MidiStream(bool external,bool out,unsigned divide) :
		clockIn(external),output(out),divisor(out?divide:0) {}

	bool pop(unsigned &msg)
	{
		unsigned r=readPos.load(std::memory_order_relaxed);
		if (r==writePos.load(std::memory_order_acquire)) return false;
		msg=messages[r%Capacity];
		readPos.store(r+1,std::memory_order_release);
		return true;
	}
	bool overflowed() { return lost.exchange(0)!=0; }

	// The Amiga application queues received pulses before servicing audio.
	// Keep the queue bounded if the audio device is suspended.
	void pulse()
	{
		if (external() && running && pulses.load()<96) pulses.fetch_add(1);
	}
	bool pendingPulses() const { return pulses.load()!=0; }
	bool due(bool internal)
	{
		if (!external() || !running) return internal;
		if (!pulses.load()) return false;
		pulses.fetch_sub(1);
		return true;
	}
	void tick()
	{
		if (!running || !divisor) return;
		if (pendingTransport) {
			enqueue(pendingTransport);
			pendingTransport=0;
		}
		if (!phase) enqueue(0xf8);
		if (++phase>=divisor) phase=0;
	}
	// Local Stop cuts audio immediately. Under the player lock, finish
	// the outgoing clock up to the button time without playing more notes.
	void finishLinkClock(unsigned additional)
	{
		if (!linkIn || !running || !divisor || pendingTransport) return;
		const unsigned remaining=pulses.exchange(0)+additional;
		if (remaining>24) return; // discard stale backlog from suspended audio
		for (unsigned i=0;i<remaining;++i) tick();
	}
	void configure(bool input,unsigned divide)
	{
		clockIn=input;
		divisor=output ? divide : 0;
		phase=0;
		pulses.store(0);
	}
	void start(bool resume=false)
	{
		if (running) stop();
		pulses.store(0);
		if (!resume) phase=0;
		running=true;
		if (divisor) {
			// A local Play can arm Link well before its first beat.
			if (linkIn) pendingTransport=resume ? 0xfb : 0xfa;
			else enqueue(resume ? 0xfb : 0xfa);
		}
	}
	void release(unsigned track,bool force=false)
	{
		if (track>=Tracks) return;
		auto &v=voice[track];
		if (v.channel) {
			if (force || !v.suppress) enqueue(0x80+v.channel-1,v.key);
			else deferredOff=true;
		}
		v={};
	}
	void stop()
	{
		if (running && divisor && !pendingTransport) enqueue(0xfc);
		pendingTransport=0;
		running=false;
		pulses.store(0);
		if (output) {
			for (unsigned i=0;i<Tracks;++i) release(i,true);
			// A zero word is an internal request to release older sustained notes.
			if (deferredOff) enqueue(0);
			deferredOff=false;
			std::memset(preset,0,sizeof preset);
			std::memset(instrument,0,sizeof instrument);
		}
	}
	void note(unsigned track,const MidiRoute *routes,unsigned ins,unsigned pitch,unsigned level,bool muted)
	{
		if (!output || track>=Tracks) return;
		if (ins) instrument[track]=ins;
		if (!pitch) return;
		release(track,muted);
		unsigned number=instrument[track];
		if (muted || !level || !number || number>63 || pitch>116) return;
		const auto &r=routes[number-1];
		if (!r.channel || r.channel>16) return;
		unsigned channel=r.channel-1,key=pitch+11; // tracker C-4 (49) = MIDI 60
		if (r.preset && r.preset<=128 && r.preset!=preset[channel]) {
			enqueue(0xc0+channel,r.preset-1);
			preset[channel]=r.preset;
		}
		enqueue(0x90+channel,key,level>255 ? 127 : level<2 ? 1 : (level*127+127)/255);
		voice[track]={r.channel,static_cast<unsigned char>(key),r.suppressOff!=0};
	}
};
#endif
