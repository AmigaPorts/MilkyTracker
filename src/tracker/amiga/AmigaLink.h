#ifndef MILKYTRACKER_AMIGA_LINK_H
#define MILKYTRACKER_AMIGA_LINK_H

class PlayerController;

// Application-wide network connection. Only the foreground document follows it.
namespace AmigaLink {
	const char *open(unsigned localPort,bool transport);
	void close();
	bool enabled();
	bool followsTransport();
	unsigned bpm();
	const char *configure(PlayerController &player,bool enable,bool transport,unsigned sendBpm);
	bool service(PlayerController &player);
}

#endif
