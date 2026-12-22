#ifndef MILKYTRACKER_AMIGA_LINK_H
#define MILKYTRACKER_AMIGA_LINK_H

class PlayerController;

// Application-wide network connection. Only the foreground document follows it.
namespace AmigaLink {
	struct Transport { bool receive,send; };
	const char *open(unsigned localPort,Transport transport,unsigned createBpm);
	void close();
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
