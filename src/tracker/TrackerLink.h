#ifndef MILKYTRACKER_TRACKER_LINK_H
#define MILKYTRACKER_TRACKER_LINK_H

#include "LinkClock.h"

class PlayerController;

// Application-wide network connection. Only the foreground document follows it.
namespace TrackerLink {
#ifndef AMIGA_ARCH
	uint32_t audioTime();
#endif
	enum class Mode { Off, In, Out };
	using Rate=LinkClock::Rate;
	Mode mode();
	Rate rate();
	unsigned playbackBPM();
	struct Transport { bool receive,send; };
	const char *open(unsigned localPort,Transport transport,unsigned createBpm);
	void close();
	void detach(PlayerController &player);
	bool enabled();
	bool participating();
	unsigned peers();
	Transport transport();
	// Returns the ticks due between the last service call and a local Stop.
	unsigned sendTransport(PlayerController &player,bool play);
	unsigned bpm();
	unsigned period();
	const char *configure(PlayerController &player,Mode mode,Transport transport,Rate rate,int rows=-1);
	bool service(PlayerController &player);
}

#endif
