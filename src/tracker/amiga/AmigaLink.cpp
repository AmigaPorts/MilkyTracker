#include "AmigaLink.h"
#include "LinkReceiver.h"
#include "PlayerController.h"
#include "MidiStream.h"
#include "BasicTypes.h"
#include "Log.h"
#include <cstdio>
#include <proto/timer.h>

namespace {
LinkReceiver receiver;
AmigaLink::Transport directions={};
unsigned forwardingPort=0;
PlayerController *current=nullptr;
int64_t stopDeadline=0;

int64_t currentTime()
{
	timeval now;
	GetSysTime(&now);
	return int64_t(now.tv_secs)*1000000+now.tv_micro;
}
}

const char *AmigaLink::open(unsigned localPort,Transport transport)
{
	const char *error=receiver.open(localPort);
	if (!error) {
		forwardingPort=localPort;
		directions=transport;
	}
	return error;
}

void AmigaLink::close()
{
	current=nullptr;
	directions={};
	stopDeadline=0;
	receiver.close();
}

bool AmigaLink::enabled() { return receiver.active(); }
AmigaLink::Transport AmigaLink::transport() { return directions; }
unsigned AmigaLink::bpm() { return receiver.bpm(); }

unsigned AmigaLink::sendTransport(PlayerController &player,bool play)
{
	if (!enabled() || current!=&player) return 0;
	// A user command supersedes any queued remote Stop. No events are
	// saved for a peer that may connect later.
	stopDeadline=0;
	const int64_t now=currentTime();
	const unsigned due=play ? 0 : receiver.pulsesBeforeStop(now);
	if (directions.send && receiver.bpm()) {
		if (const char *error=receiver.setTransport(play,now)) {
			WARN("Link transport: %s",error);
		}
	}
	if (!play) receiver.disarm();
	return due;
}

const char *AmigaLink::configure(PlayerController &player,bool enable,Transport transport,unsigned sendBpm)
{
	if (enable && player.midiStream() && player.midiStream()->clockIn)
		return "Turn off MIDI clock input first.";
	if (sendBpm && enable) {
		if (!enabled()) return "Enable Link and wait for a clock first.";
		if (const char *error=receiver.setTempo(sendBpm,currentTime())) return error;
	}
	// A tempo edit alone must keep the song, phase and CAMD clock running.
	if (enable==enabled() && directions.receive==transport.receive) {
		directions.send=enable && transport.send;
		return nullptr;
	}
	if (enable) {
		if (const char *error=open(forwardingPort,transport)) return error;
	} else close();
	stopDeadline=0;
	player.stop();
	player.followLink(enable);
	receiver.disarm();
	return nullptr;
}

bool AmigaLink::service(PlayerController &player)
{
	auto *stream=player.midiStream();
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
	for (unsigned i=0;i<step.pulses;++i) stream->pulse();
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
