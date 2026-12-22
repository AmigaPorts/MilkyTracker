#ifndef MILKYTRACKER_LINK_RECEIVER_H
#define MILKYTRACKER_LINK_RECEIVER_H

#include "LinkClock.h"

// Polled by the application task. The audio callback never touches a socket.
class LinkReceiver
{
	LinkClock clock;
	int discovery=-1,measurement=-1;
	enum class Change { Tempo, Start, Stop };
	const char *publish(Change change,unsigned bpm,int64_t now);
public:
	LinkReceiver()=default;
	LinkReceiver(const LinkReceiver &)=delete;
	LinkReceiver &operator=(const LinkReceiver &)=delete;
	~LinkReceiver() { close(); }
	const char *open(unsigned localPort=0,uint32_t interfaceAddress=0);
	void close();
	bool active() const { return discovery>=0; }
	unsigned bpm() const { return clock.bpm(); }
	const char *setTempo(unsigned bpm,int64_t now);
	const char *setTransport(bool play,int64_t now);
	unsigned pulsesBeforeStop(int64_t now) const { return clock.pulsesBeforeStop(now); }
	void disarm() { clock.disarm(); }
	LinkClock::Step service(int64_t now,bool playing,bool followTransport);
};

#endif
