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
#endif

namespace {
LinkReceiver receiver;
TrackerLink::Transport directions={};
unsigned forwardingPort=0;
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
	using namespace std::chrono;
	return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}
#endif
}

#ifndef AMIGA_ARCH
uint32_t TrackerLink::audioTime() { return uint32_t(currentTime()); }
#endif

const char *TrackerLink::open(unsigned localPort,Transport transport,unsigned createBpm)
{
	const bool wasOpen=receiver.active();
	if (const char *error=receiver.open(localPort)) return error;
	if (const char *error=receiver.create(createBpm,currentTime())) {
		if (!wasOpen) receiver.close();
		return error;
	}
	forwardingPort=localPort;
	directions=transport;
	return nullptr;
}

void TrackerLink::close()
{
	current=nullptr;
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

const char *TrackerLink::configure(PlayerController &player,bool enable,Transport transport,bool create,unsigned rate)
{
	if (enable && player.midiStream() && player.midiStream()->clockIn)
		return "Turn off MIDI clock input first.";
	const bool changeSource=enable!=enabled() || (enable && create!=participating());
	const bool restart=changeSource || (enable && directions.receive!=transport.receive);
	if (enable) {
		if (changeSource) {
			if (!create && rate) return "Follow a Link clock before sending tempo.";
			if (create && !rate) return "Choose an initial Link tempo.";
			if (const char *error=open(forwardingPort,transport,rate)) return error;
		} else {
			if (rate) {
				if (const char *error=receiver.setTempo(rate,currentTime())) return error;
			}
			directions=transport;
		}
	} else close();
	if (!restart) return nullptr;
	stopDeadline=0;
	player.stop();
	player.followLink(enable);
	if (enable) current=&player;
	receiver.disarm();
	return nullptr;
}

bool TrackerLink::service(PlayerController &player)
{
	auto *stream=player.midiStream();
	// A background document must not be left waiting on a frozen timeline.
	if (current && current!=&player) {
		if (current->isPlaying()) current->stop();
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
	if (stopDeadline) {
		if (stream->pendingPulses() && micros<stopDeadline) return false;
		stopDeadline=0;
		player.stop();
		return true;
	}
	const auto step=receiver.service(micros,player.isPlaying() && !player.isPlayingRowOnly(),directions.receive);
	if (step.start) player.startExternalSong();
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
	return step.start || step.stop;
}
