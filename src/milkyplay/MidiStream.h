#ifndef MILKYPLAY_MIDI_STREAM_H
#define MILKYPLAY_MIDI_STREAM_H

#include <atomic>
#include <cstring>

#include "MidiRoute.h"
#include "LinkPulseQueue.h"
#include <memory>

// One replayer producer, one serialized consumer. CAMD calls must never
// run in the mixer. Status occupies the high byte, as in CAMD MidiMsg.
class MidiStream
{
	enum { Capacity=256, Tracks=256 };
	struct Voice { unsigned char channel,key; bool suppress; };
	Voice voice[Tracks]={};
	unsigned char instrument[Tracks]={},preset[16]={};
	unsigned char presetOverride[63]={}; // 0 inherits, 1..129 encode MED presets 0..128
	bool sentDump=false;
	// MED keeps these per MIDI channel, shared by all tracks addressing it.
	unsigned char controller[16]={};
	short bend[16]={}; // signed offset from centre
	unsigned pedals=0;
	unsigned messages[Capacity];
	// Keep internal and Link clock deadlines and Stop timestamps in
	// the same ring so notes and MIDI dumps cannot overtake a clock.
	uint32_t deadlines[Capacity];
	uint32_t (*const outputMicros)();
	uint32_t bufferOrigin=0,nextBuffer=0;
	unsigned outputRate=0,frameRemainder=0;
	bool projecting=false;
	std::atomic<unsigned> cancelBefore{0};
	enum { TimedEvent=3, ResetEffects=4 };
	std::atomic<unsigned> resetRequested{0};
	unsigned resetMessage=0,afterReset=0; // output consumer only
	unsigned announced=0;
	std::atomic<unsigned> writePos{0},readPos{0},pulses{0},lost{0};
	void (*const wakeOutput)();
	unsigned phase=0;
	unsigned outPhase=0;
	unsigned offset=0,interval=0,elapsedFrames=0,beatTicks=0;
	std::atomic<unsigned> inputPeriod{0};
	unsigned firstClock=0,lastClock=0,clockCount=0;
	bool deferredOff=false;
	unsigned pendingTransport=0;
	std::atomic<unsigned> running{0};

	std::unique_ptr<LinkPulseQueue> linkQueue;
	LinkPulseWindow window={};
	uint32_t (*readMicros)()=nullptr;
	unsigned projected=0;
	unsigned renderFrame=0,renderRate=0;
	int64_t firstDeadline=0;

	// Signed time remaining to the projected pulse, in sample frames.
	// Keep fractional microseconds until the final rounding to a sample.
	int64_t framesToPulse() const
	{
		const int64_t units=1000000LL*window.resolution;
		const int64_t delay=firstDeadline+window.deadline;
		return delay<=0 ? 0 : (delay*renderRate+units-1)/units-renderFrame;
	}

	void receiveLink()
	{
		unsigned count;
		LinkPulseWindow next;
		if (linkQueue && linkQueue->take(count,next)) scheduleLink(count,next,readMicros);
	}

	void resetClock()
	{
		if (linkQueue) {
			unsigned ignored;
			linkQueue->take(ignored,window);
		}
		pulses.store(0);
		window={};
		projected=0;
		announced=0;
		projecting=false;
		renderRate=0;
		offset=interval=elapsedFrames=beatTicks=0;
	}

	// Reconcile ticks already played by audio with the latest network
	// poll. Its timestamp may predate a concurrent audio interrupt.
	unsigned reconcile(unsigned count)
	{
		const unsigned played=count<projected ? count : projected;
		projected-=played;
		return count-played;
	}

	void enqueue(unsigned status,unsigned a=0,unsigned b=0,uint32_t deadline=0)
	{
		unsigned w=writePos.load(std::memory_order_relaxed);
		if (w-readPos.load(std::memory_order_acquire)>=Capacity) {
			lost.store(1,std::memory_order_release);
			return;
		}
		messages[w%Capacity]=(status<<24)|(a<<16)|(b<<8);
		if (status==TimedEvent || status==0xfc) deadlines[w%Capacity]=deadline;
		writePos.store(w+1,std::memory_order_release);
		// Publish before testing for an empty-to-nonempty transition.
		// The consumer may have drained the previous batch meanwhile.
		if (wakeOutput && readPos.load(std::memory_order_acquire)==w) wakeOutput();
	}
	// Hunk 41+$13c8 sends hunk 21+$6f0 on all 16 channels.
	// Expand one slot on the output thread. Keep it occupied until
	// the last message so pendingOutput and the wakeup stay accurate.
	bool popReset(unsigned &msg)
	{
		const unsigned ch=resetMessage/2;
		msg=(resetMessage&1) ? ((0xb0u+ch)<<24)|(1u<<16) : ((0xe0u+ch)<<24)|(64u<<8);
		if (++resetMessage==32) {
			resetMessage=0;
			readPos.store(afterReset,std::memory_order_release);
		}
		return true;
	}
	void control(unsigned ch,unsigned number,unsigned value)
	{
		if (value>127) return;
		if (number==64) {
			if (value>=64) pedals|=1u<<ch;
			else pedals&=~(1u<<ch);
		}
		enqueue(0xb0+ch,number,value);
	}
	void pitchBend(unsigned ch,int value)
	{
		bend[ch]=value<-8192 ? -8192 : value>8191 ? 8191 : value;
		unsigned position=bend[ch]+8192;
		enqueue(0xe0+ch,position&127,position>>7);
	}
public:
	enum { InstrumentLevel=256 };
	// Internal queue markers use status bytes below the MIDI range.
	enum { DumpRequest=1, EndDumps=2 };
	std::atomic<unsigned> clockIn;
	std::atomic<unsigned> linkIn{0};
	std::atomic<unsigned> rowsPerBeat{0};
	// UI thread. Average entire groups of clocks to reduce packet jitter.
	void measureClock(unsigned ms)
	{
		if (ms-lastClock>500) {
			clockCount=0;
			inputPeriod=0;
		}
		lastClock=ms;
		if (!clockCount) firstClock=ms;
		if (++clockCount==25) {
			const unsigned elapsed=ms-firstClock;
			if (elapsed>=60 && elapsed<=3000) inputPeriod=elapsed*1000;
			firstClock=ms;
			clockCount=1;
		}
	}
	unsigned inputBPM(unsigned ms) const
	{
		const unsigned period=inputPeriod;
		return period && ms-lastClock<=500 ? (60000000+period/2)/period : 0;
	}
	bool activeClock() const { return external() && running; }
	bool external() const { return clockIn || linkIn; }
	std::atomic<unsigned> output;
	unsigned divisor; // zero disables clock output
	MidiStream(bool external,bool out,unsigned divide,void (*wake)()=nullptr,uint32_t (*now)()=nullptr) :
		outputMicros(now),wakeOutput(wake),clockIn(external),output(out),divisor(out?divide:0) {}

	// The UI never writes to the audio producer's queue. Service the
	// request even when paused or waiting for the first external clock.
	void requestEffectReset()
	{
		if (output) resetRequested.store(1);
	}
	void serviceEffectReset()
	{
		if (!resetRequested.load(std::memory_order_relaxed)) return;
		// Leave the request pending if the output device is behind.
		if (writePos.load(std::memory_order_relaxed)-readPos.load(std::memory_order_acquire)>=Capacity) return;
		if (!resetRequested.exchange(0) || !output) return;
		std::memset(bend,0,sizeof bend);
		// Invalidate the sent programs. Keep the song's 1C overrides.
		std::memset(preset,0,sizeof preset);
		enqueue(ResetEffects);
	}
	void notifyOutput() const { if (wakeOutput) wakeOutput(); }
	bool pendingOutput() const
	{
		return readPos.load(std::memory_order_relaxed)!=writePos.load(std::memory_order_acquire);
	}
	bool pop(unsigned &msg,bool allowDump=true,unsigned *waitUs=nullptr)
	{
		if (waitUs) *waitUs=0;
		if (resetMessage) return popReset(msg);
		unsigned r=readPos.load(std::memory_order_relaxed);
		while (r!=writePos.load(std::memory_order_acquire)) {
			msg=messages[r%Capacity];
			// Only the application can dereference a song's message bank.
			if (!allowDump && (msg>>24)==DumpRequest) return false;
			if ((msg>>24)==ResetEffects) {
				afterReset=r+1;
				return popReset(msg);
			}
			if ((msg>>24)==TimedEvent) {
				const uint32_t deadline=deadlines[r%Capacity];
				const unsigned status=(msg>>16)&255;
				const unsigned end=cancelBefore.load();
				// Stop may have interrupted a wait before the worker got
				// CPU time. Drop the unsounded part of this take, including
				// notes behind the clock. A cancelled launch needs no Stop.
				const unsigned distance=end-r;
				if (distance && distance<=Capacity) {
					// A second take can finish before the first is drained.
					unsigned stop=r;
					bool reset=false;
					while (stop!=end && messages[stop%Capacity]!=0xfc000000u) {
						if ((messages[stop%Capacity]>>24)==ResetEffects) reset=true;
						++stop;
					}
					if (stop==end || int32_t(deadline-deadlines[stop%Capacity])>0) {
						r=stop;
						if (r!=end && (status==0xfa || status==0xfb)) ++r;
						// Only the song events belong to the cancelled take.
						if (reset) {
							afterReset=r;
							return popReset(msg);
						}
						readPos.store(r,std::memory_order_release);
						continue;
					}
				}
				const int32_t left=int32_t(deadline-outputMicros());
				if (left>0) {
					if (waitUs) *waitUs=unsigned(left);
					return false;
				}
				msg=status<<24;
			}
			readPos.store(r+1,std::memory_order_release);
			return true;
		}
		return false;
	}
	bool overflowed() { return lost.exchange(0)!=0; }

	// The Amiga application queues received pulses before servicing audio.
	// Keep the queue bounded if the audio device is suspended.
	void pulse()
	{
		if (external() && running && pulses.load()<96) pulses.fetch_add(1);
	}
	// Desktop mixers run on a different thread from the socket poll.
	void useLinkQueue(uint32_t (*micros)())
	{
		readMicros=micros;
		linkQueue.reset(new LinkPulseQueue);
	}
	void publishLink(unsigned count,const LinkPulseWindow &next)
	{
		if (linkIn && running) linkQueue->publish(count,next);
	}
	void beginLinkBuffer(uint64_t presentation,unsigned buffered,unsigned rate,unsigned frames=0)
	{
		if (!linkQueue && !readMicros) return;
		// Freeze one projection across the whole callback. Frames left
		// over from the previous mixer packet already have their audio.
		receiveLink();
		renderFrame=buffered;
		renderRate=rate;
		uint32_t origin=presentation ? uint32_t(presentation) : readMicros();
		// On Amiga the application task renders linked AHI buffers in
		// batches. Sample time continues across back-to-back calls.
		if (!linkQueue && !presentation && frames)
			origin=projectBuffer(origin,frames,rate);
		firstDeadline=int64_t(int32_t(window.origin-origin))*window.resolution;
	}
	// Publish under the platform's audio exclusion mechanism. All socket
	// handling and timeline arithmetic happen before entering this method.
	void scheduleLink(unsigned count,const LinkPulseWindow &next,uint32_t (*micros)())
	{
		if (!linkIn || !running) return;
		if (next.reset) projected=0;
		const unsigned queued=pulses.load()+reconcile(count);
		pulses.store(queued<96 ? queued : 96);
		window=next;
		window.deadline+=projected*window.period;
		readMicros=micros;
	}
	bool pendingPulses() const { return pulses.load()!=0 || (linkQueue && linkQueue->pending()); }
	bool due(bool internal)
	{
		if (!external() || !running) return internal;
		if (linkIn && !renderRate) receiveLink();
		if (pulses.load()) {
			pulses.fetch_sub(1);
			return true;
		}
		if (!linkIn || !window.period || window.deadline>window.end) return false;
		if (renderRate) {
			if (framesToPulse()>0 || firstDeadline < -int64_t(window.end)) return false;
		} else {
			const uint32_t elapsed=readMicros()-window.origin;
			if (elapsed>LinkPulseWindow::HorizonUs ||
			    elapsed*window.resolution<window.deadline) return false;
		}
		window.deadline+=window.period;
		++projected;
		return true;
	}
	bool externalTick(unsigned ticks,unsigned frequency,unsigned &frames)
	{
		const bool play=advanceTick(ticks,frequency,frames);
		if (renderRate) {
			if (window.period && window.deadline<=window.end) {
				const auto left=framesToPulse();
				if (left>0 && left<frames) frames=unsigned(left);
			}
			renderFrame+=frames;
		}
		return play;
	}
	// Stop can arrive in the same input batch as one or more clocks.
	// Finish exactly their intervals under the player lock, including
	// ticks which the audio callback had scheduled between two pulses.
	bool finishInputTick(unsigned ticks)
	{
		if (!clockIn || !running || !ticks) return false;
		while (offset>=beatTicks)
			if (!takePulse(ticks)) return false;
		offset+=24;
		return true;
	}
	// Distance from the next MIDI pulse to the next tracker tick,
	// measured in 24ths of a tracker tick. Call after finishInputTick.
	unsigned resumeOffset() const { return offset-beatTicks; }

private:
	uint32_t linkDeadline(unsigned delay) const
	{
		return window.origin+(delay+window.resolution-1)/window.resolution;
	}

	bool takePulse(unsigned ticks)
	{
		const bool projectedPulse=renderRate && linkIn && divisor && outputMicros && !pulses.load();
		if (!due(false)) return false;
		// due() advances the window to the next pulse. Preserve the actual
		// Link instant even when audio is rendering ahead of wall time.
		if (projectedPulse) tick(true,linkDeadline(window.deadline-window.period));
		else tick();
		offset-=beatTicks;
		beatTicks=ticks;
		return true;
	}

	// Map one 24 PPQN pulse to the half-open interval of tracker ticks
	// it owns. The remainder carries across pulses, even for odd groups
	// such as 13 rows of 13 ticks. Never advance past the last pulse.
	bool advanceTick(unsigned ticks,unsigned frequency,unsigned &frames)
	{
		if (!beatTicks || offset>=beatTicks) {
			if (!takePulse(ticks)) return false;
			elapsedFrames=0;
			if (ticks!=24 || offset) {
				const unsigned period=linkIn ? window.period : inputPeriod.load();
				const unsigned divisor=linkIn ? window.resolution : 24;
				interval=unsigned(uint64_t(period ? period : 500000)*frequency/(1000000u*divisor));
			}
		}
		if (offset>=beatTicks) {
			if (pulses.load()) frames=1;
			return false;
		}
		const bool play=offset==0 || pulses.load() || elapsedFrames>=interval*offset/beatTicks;
		if (play) offset+=24;
		if (offset<beatTicks) {
			const unsigned next=interval*offset/beatTicks;
			if (next<=elapsedFrames) frames=1;
			else if (next-elapsedFrames<frames) frames=next-elapsedFrames;
		}
		// If another pulse arrived before the estimate, finish the previous
		// interval now. Otherwise the error accumulates on every early pulse.
		if (pulses.load()) frames=1;
		elapsedFrames+=frames;
		return play;
	}

	// Without a driver timestamp, keep contiguous sample buffers on
	// one timeline. AHI can render four PAL frames back to back when
	// priming its two linked writes. Re-anchor after an underrun.
	uint32_t projectBuffer(uint32_t now,unsigned frames,unsigned rate)
	{
		const int32_t ahead=int32_t(nextBuffer-now);
		const int32_t block=int32_t(uint64_t(frames)*1000000/rate);
		if (projecting && outputRate==rate && ahead>=-block && ahead<=4*block)
			now=nextBuffer;
		else frameRemainder=0;
		const uint64_t span=uint64_t(frames)*1000000+frameRemainder;
		nextBuffer=now+uint32_t(span/rate);
		frameRemainder=unsigned(span%rate);
		projecting=true;
		outputRate=rate;
		return now;
	}

public:
	bool timedOutput() const { return outputMicros && divisor && running && !external(); }
	void beginOutputBuffer(uint64_t presentation,unsigned frames,unsigned rate,unsigned buffered)
	{
		bufferOrigin=presentation ? uint32_t(presentation) : outputMicros();
		if (!rate || presentation) {
			projecting=false;
			outputRate=rate;
		} else bufferOrigin=projectBuffer(bufferOrigin,frames,rate);
		if (buffered && rate) bufferOrigin+=uint32_t(uint64_t(buffered)*1000000/rate);
	}

	unsigned packetDuration(unsigned samples,unsigned timerRate) const
	{
		// At 44.1 kHz a software packet is 176 samples, slightly under
		// 4 ms. Hardware interrupts use the original timer instead.
		return outputRate ? (samples*1000000u+outputRate/2)/outputRate : 1000000u/timerRate;
	}

	// outPhase is the distance to the next pulse in 24ths of a tracker
	// tick. Emit a boundary pulse before the notes, fractional pulses
	// afterwards. This also handles more than one pulse inside a tick.
	void beginTrackerTick(unsigned ticks,unsigned at)
	{
		if (!running || !divisor || !ticks || outPhase) return;
		tick(true,bufferOrigin+at);
		outPhase=ticks;
	}
	void endTrackerTick(unsigned ticks,unsigned at,unsigned duration)
	{
		if (!running || !divisor || !ticks) return;
		while (outPhase<24) {
			tick(true,bufferOrigin+at+(duration*outPhase+12)/24);
			outPhase+=ticks;
		}
		outPhase-=24;
	}
private:
	void emitClock(bool scheduled,uint32_t deadline,unsigned clockPhase)
	{
		if (pendingTransport) {
			if (scheduled) enqueue(TimedEvent,pendingTransport,0,deadline);
			else enqueue(pendingTransport);
			pendingTransport=0;
		}
		if (!clockPhase) {
			if (scheduled) enqueue(TimedEvent,0xf8,0,deadline);
			else enqueue(0xf8);
		}
	}
public:
	void tick(bool scheduled=false,uint32_t deadline=0)
	{
		if (!running || !divisor) return;
		if (announced) --announced;
		else emitClock(scheduled && outputMicros,deadline,phase);
		if (++phase>=divisor) phase=0;
	}
	// Direct DMA updates the registers at interrupt time. Give the MIDI
	// worker the clocks through the next interrupt without advancing
	// audio. At double speed two pulses can fall in one PAL frame.
	// Count even divided-out pulses so confirmation advances phase once.
	void scheduleHardwareClock(unsigned frequency)
	{
		if (!frequency || !linkIn || !running || !divisor || !outputMicros ||
		    pulses.load() || !window.period || window.deadline>window.end) return;
		const uint32_t elapsed=outputMicros()-window.origin;
		if (elapsed>LinkPulseWindow::HorizonUs) return;
		const uint32_t until=(elapsed+1000000/frequency)*window.resolution;
		unsigned clockPhase=(phase+announced)%divisor;
		for (uint32_t at=window.deadline+announced*window.period;
		     at<=window.end && at<=until; at+=window.period) {
			emitClock(true,linkDeadline(at),clockPhase);
			++announced;
			if (++clockPhase>=divisor) clockPhase=0;
		}
	}
	// Local Stop cuts audio immediately. Under the player lock, finish
	// the outgoing clock up to the button time without playing more notes.
	void finishLinkClock(unsigned additional)
	{
		if (!linkIn || !running || !divisor || pendingTransport) return;
		receiveLink();
		const unsigned remaining=pulses.exchange(0)+reconcile(additional);
		if (remaining>window.resolution) return; // discard stale backlog from suspended audio
		for (unsigned i=0;i<remaining;++i) tick();
	}
	void configure(bool input,unsigned divide)
	{
		resetRequested=0;
		clockIn=input;
		inputPeriod=clockCount=0;
		divisor=output ? divide : 0;
		phase=outPhase=0;
		resetClock();
	}
	void start(bool resume=false,unsigned firstOffset=0)
	{
		if (running) stop();
		resetClock();
		if (resume && clockIn) offset=firstOffset;
		if (!resume) phase=outPhase=0;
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
		if (running && divisor && !pendingTransport) {
			const bool timed=outputMicros && !clockIn;
			enqueue(0xfc,0,0,timed ? outputMicros() : 0);
			if (timed) cancelBefore.store(writePos.load());
			// The output task may be waiting for a future clock at the
			// front of a nonempty queue. Stop must interrupt that wait.
			if (timed) notifyOutput();
		}
		pendingTransport=0;
		running=false;
		resetClock();
		if (output) {
			for (unsigned i=0;i<Tracks;++i) release(i,true);
			// A zero word is an internal request to release older sustained notes.
			if (deferredOff && !sentDump) enqueue(0);
			deferredOff=false;
			for (unsigned ch=0;ch<16;++ch) {
				if (pedals&(1u<<ch)) control(ch,64,0);
				if (bend[ch]) pitchBend(ch,0);
			}
			if (sentDump) enqueue(EndDumps);
			sentDump=false;
			std::memset(controller,0,sizeof controller);
			std::memset(preset,0,sizeof preset);
			std::memset(presetOverride,0,sizeof presetOverride);
			std::memset(instrument,0,sizeof instrument);
		}
	}
	void requestDump(unsigned index)
	{
		if (!output || index>255) return;
		// Only the index crosses the audio queue.
		enqueue(DumpRequest,index);
		sentDump=true;
	}
	void changePreset(unsigned track,unsigned ins,unsigned value)
	{
		if (!output || track>=Tracks || value>128) return;
		if (!ins) ins=instrument[track];
		if (ins && ins<=63) presetOverride[ins-1]=value+1;
	}
	// Called with the original MMD command, after any note on this tick.
	void medEffect(unsigned track,const MidiRoute *routes,unsigned cmd,unsigned value,bool first)
	{
		if (!output || track>=Tracks || !instrument[track] || instrument[track]>63) return;
		unsigned channel=routes[instrument[track]-1].channel;
		if (!channel || channel>16) return;
		unsigned ch=channel-1;
		if (cmd==1 || cmd==2) {
			if (value) pitchBend(ch,bend[ch]+(cmd==1 ? 8 : -8)*int(value));
			else if (first) pitchBend(ch,0);
			return;
		}
		if (!first) return;
		switch (cmd) {
		case 0: if (value) control(ch,controller[ch],value&127); break;
		case 3: case 0x13: pitchBend(ch,(int(value^128)-128)*64); break;
		case 4: control(ch,1,value); break;
		case 5: controller[ch]=value&127; break;
		case 0x0a:
			if (voice[track].channel==channel) enqueue(0xa0+ch,voice[track].key,value&127);
			break;
		case 0x0d: if (value<128) enqueue(0xd0+ch,value); break;
		case 0x0e: control(ch,10,value); break;
		case 0x0f:
			if (value==0xfa || value==0xfb) control(ch,64,value==0xfa ? 127 : 0);
			break;
		case 0x17: control(ch,7,value); break;
		}
	}
	void note(unsigned track,const MidiRoute *routes,unsigned ins,unsigned pitch,unsigned level,bool muted,bool med=false)
	{
		if (!output || track>=Tracks) return;
		if (ins) instrument[track]=ins;
		if (!pitch) return;
		release(track,muted);
		unsigned number=instrument[track];
		if (muted || !number || number>63 || pitch>116) return;
		const auto &r=routes[number-1];
		if (!r.channel || r.channel>16) return;
		// MED velocity uses twice the 0..64 level minus one. For a slot
		// without PCM and without Cxx, take the stored instrument level.
		unsigned velocity;
		if (med || (level==InstrumentLevel && r.volumePlusOne)) {
			unsigned volume=level==InstrumentLevel ? r.volume() : (level*64+127)/255;
			if (!volume) return;
			velocity=volume*2-1;
		} else {
			if (!level) return;
			velocity=level>255 ? 127 : level<2 ? 1 : (level*127+127)/255;
		}
		unsigned channel=r.channel-1,key=pitch+11; // tracker C-4 (49) = MIDI 60
		unsigned change=presetOverride[number-1];
		unsigned program=change ? change-1 : r.preset;
		if (program && program<=128 && program!=preset[channel]) {
			enqueue(0xc0+channel,program-1);
			preset[channel]=program;
		}
		enqueue(0x90+channel,key,velocity);
		voice[track]={r.channel,static_cast<unsigned char>(key),r.suppressOff!=0};
	}
};
#endif
