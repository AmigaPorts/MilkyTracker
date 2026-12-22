#include "TrackerLink.h"
#include "LinkReceiver.h"
#include "PlayerController.h"
#include "MidiStream.h"
#ifdef AMIGA_ARCH
#include "BasicTypes.h"
#include "amiga/Log.h"
#include <proto/timer.h>
#include <proto/exec.h>
#else
#include <chrono>
#include <cstdio>
#ifdef __APPLE__
#include <CoreAudio/HostTime.h>
#endif
#endif

namespace {
LinkReceiver receiver;
TrackerLink::Transport directions={};
unsigned forwardingPort=0;
TrackerLink::Rate ratio=TrackerLink::Rate::Normal;
bool output=false;


PlayerController *current=nullptr;
int64_t stopDeadline=0;

#ifdef AMIGA_ARCH
uint32_t audioTime()
{
	timeval now;
	GetSysTime(&now);
	return uint32_t(now.tv_secs)*1000000u+now.tv_micro;
}

int64_t currentTime()
{
	timeval now;
	GetSysTime(&now);
	return int64_t(now.tv_secs)*1000000+now.tv_micro;
}
#else
int64_t currentTime()
{
#ifdef __APPLE__
	// Match the output timestamps supplied by AudioDeviceIOProc.
	return AudioConvertHostTimeToNanos(AudioGetCurrentHostTime())/1000;
#else
	using namespace std::chrono;
	return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
#endif
}
#endif
}

#ifndef AMIGA_ARCH
uint32_t TrackerLink::audioTime() { return uint32_t(currentTime()); }
#endif

static const char *openPeriod(unsigned localPort,TrackerLink::Transport transport,unsigned us)
{
	const bool wasOpen=receiver.active();
	if (const char *error=receiver.open(localPort)) return error;
	if (const char *error=receiver.create(us,currentTime())) {
		if (!wasOpen) receiver.close();
		return error;
	}
	forwardingPort=localPort;
	directions=transport;
	return nullptr;
}

const char *TrackerLink::open(unsigned localPort,Transport transport,unsigned createBpm)
{
	return openPeriod(localPort,transport,LinkClock::periodFor(createBpm));
}

void TrackerLink::close()
{
	current=nullptr;
	output=false;
	ratio=Rate::Normal;
	receiver.setResolution(LinkClock::TicksPerBeat);
	directions={};
	stopDeadline=0;
	receiver.close();
}

void TrackerLink::detach(PlayerController &player)
{
	if (current!=&player) return;
	current=nullptr;
	stopDeadline=0;
	receiver.disarm();
}

bool TrackerLink::enabled() { return receiver.active(); }
bool TrackerLink::participating() { return receiver.participating(); }
unsigned TrackerLink::peers() { return receiver.peers(); }
TrackerLink::Transport TrackerLink::transport() { return directions; }
TrackerLink::Mode TrackerLink::mode() { return !enabled() ? Mode::Off : output ? Mode::Out : Mode::In; }
TrackerLink::Rate TrackerLink::rate() { return ratio; }
unsigned TrackerLink::playbackBPM() { return receiver.playbackBPM(); }
unsigned TrackerLink::period() { return receiver.period(); }
unsigned TrackerLink::bpm() { return receiver.bpm(); }

unsigned TrackerLink::sendTransport(PlayerController &player,bool play)
{
	if (!enabled() || current!=&player) return 0;
	// A user command supersedes any queued remote Stop. No events are
	// saved for a peer that may connect later.
	stopDeadline=0;
	const int64_t now=currentTime();
	const unsigned due=play ? 0 : receiver.pulsesBeforeStop(now);
	if (directions.send && receiver.bpm()) {
		if (const char *error=receiver.setTransport(play,now)) {
#ifdef AMIGA_ARCH
			WARN("Link transport: %s",error);
#else
			std::fprintf(stderr,"Link transport: %s\n",error);
#endif
		}
	}
	if (!play) receiver.disarm();
	return due;
}

const char *TrackerLink::configure(PlayerController &player,Mode selected,Transport transport,Rate speed,int rows)
{
	const bool enable=selected!=Mode::Off;
	if (enable && player.midiStream() && player.midiStream()->clockIn)
		return "Turn off MIDI clock input first.";
	const bool change=selected!=mode();
	const bool restart=change || current!=&player;
	if (enable) {
		const bool send=selected==Mode::Out;
		const unsigned pulses=LinkClock::resolution(speed,send);
		const unsigned period=send ? LinkClock::scaledPeriod(player.songPeriod(rows),speed) : 0;
		if (send && !LinkClock::validPeriod(period))
			return "Scaled Link tempo must be 20 to 999 BPM.";
		receiver.setResolution(pulses);
		if (change) {
			if (const char *error=openPeriod(forwardingPort,transport,period)) {
				receiver.setResolution(LinkClock::resolution(ratio,output));
				return error;
			}
		} else if (send && period!=receiver.period()) {
			if (const char *error=receiver.setPeriod(period,currentTime())) {
				receiver.setResolution(LinkClock::resolution(ratio,output));
				return error;
			}
		}
		output=send;
		ratio=speed;
		directions=transport;
	} else close();
	if (restart) {
		stopDeadline=0;
		player.stop();
		player.followLink(enable);
		if (enable) current=&player;
		receiver.disarm();
	}
	return nullptr;
}

bool TrackerLink::service(PlayerController &player)
{
	auto *stream=player.midiStream();
	// A background document must not be left waiting on a frozen timeline.
	if (current && current!=&player) {
		if (current->isPlaying() || current->linkPreroll) current->stop();
		current->followLink(false);
		detach(*current);
	}
	// PPUI may switch to a document opened before the clock changed.
	if (enabled()!=bool(stream && stream->linkIn)) {
		if (stream && stream->clockIn) return false;
		player.stop();
		player.followLink(enabled());
		stream=player.midiStream();
	}
	if (!enabled() || !stream) return false;
	if (current!=&player) {
		current=&player;
		stopDeadline=0;
		receiver.disarm();
	}
	const int64_t micros=currentTime();
#ifndef AMIGA_ARCH
	player.updateArrangement(receiver.pollArrangement(micros,directions.receive && !output),
	                         LinkClock::resolution(ratio,false));
#endif
	if (stopDeadline) {
		if (stream->pendingPulses() && micros<stopDeadline) return false;
		stopDeadline=0;
		player.stop();
		return true;
	}
	const bool active=player.linkPreroll || (player.isPlaying() && !player.isPlayingRowOnly());
	const auto step=receiver.service(micros,active,
		directions.receive,output ? LinkClock::scaledPeriod(player.songPeriod(),ratio) : 0,player.linkLaunch.quantum);
	if (step.start || step.prepare) {
		player.startLinkSong(LinkClock::resolution(ratio,false));
		player.linkPreroll=step.prepare && player.isPlaying();
	}
	const bool launched=player.linkPreroll && step.pulses;
	if (launched) player.linkPreroll=false;
#ifdef AMIGA_ARCH
	// Single-CPU OS3. Publish one consistent window to the audio interrupt.
	Disable();
	stream->scheduleLink(step.pulses,step.window,audioTime);
	Enable();
#else
	stream->publishLink(step.pulses,step.window);
#endif
	if (step.stop) {
		// Stop clears queued clocks. Let audio consume the final ticks
		// first, with a timeout in case the audio device is suspended.
		if (stream->pendingPulses()) {
			stopDeadline=micros+250000;
			return false;
		}
		player.stop();
	}
	return step.start || launched || step.stop;
}
