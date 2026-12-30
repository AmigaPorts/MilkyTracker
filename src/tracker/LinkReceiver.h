#ifndef MILKYTRACKER_LINK_RECEIVER_H
#define MILKYTRACKER_LINK_RECEIVER_H

#include "LinkClock.h"
#include "LiveArrangement.h"

// Polled by the application task. The audio callback never touches a socket.
class LinkReceiver
{
	LinkClock clock,probe;
	int discovery=-1,measurement=-1;
#ifndef AMIGA_ARCH
	int arrangementSocket=-1;
	int64_t expiry=0;
	LiveArrangement arrangement;
#endif
	unsigned forwardingPort=0,resolution=LinkClock::TicksPerBeat;
	uint32_t network=0;
	bool announce(const LinkClock::Reply &reply);
	void leave();
	enum class Change { Tempo, Start, Stop };
	const char *publish(Change change,unsigned us,int64_t now);
public:
	LinkReceiver()=default;
	LinkReceiver(const LinkReceiver &)=delete;
	LinkReceiver &operator=(const LinkReceiver &)=delete;
	~LinkReceiver() { close(); }
	const char *open(unsigned localPort=0,uint32_t interfaceAddress=0);
	void close();
	bool active() const { return discovery>=0; }
#ifndef AMIGA_ARCH
	LiveArrangement pollArrangement(int64_t now,bool enabled);
#endif
	const char *create(unsigned us,int64_t now);
	unsigned playbackBPM() const { return clock.playbackBPM(); }
	void setResolution(unsigned pulses) { resolution=pulses; clock.setResolution(pulses); }
	bool participating() const { return clock.participating(); }
	unsigned peers() const { return clock.peers(); }
	unsigned bpm() const { return clock.bpm(); }
	unsigned period() const { return clock.sessionPeriod(); }
	const char *setPeriod(unsigned us,int64_t now);
	const char *setTransport(bool play,int64_t now);
	unsigned pulsesBeforeStop(int64_t now) const { return clock.pulsesBeforeStop(now); }
	void disarm() { clock.disarm(); }
	LinkClock::Step service(int64_t now,bool playing,bool followTransport,unsigned outputPeriod=0,unsigned quantum=1);
};

#endif
