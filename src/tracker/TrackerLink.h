#ifndef MILKYTRACKER_TRACKER_LINK_H
#define MILKYTRACKER_TRACKER_LINK_H

#include <cstdint>

class PlayerController;

// Application-wide network connection. Only the foreground document follows it.
namespace TrackerLink {
#ifndef AMIGA_ARCH
	uint32_t audioTime();
#endif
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
	const char *configure(PlayerController &player,bool enable,Transport transport,bool create,unsigned bpm);
	bool service(PlayerController &player);
}

#endif
