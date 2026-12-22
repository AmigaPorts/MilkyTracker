#ifndef MILKYTRACKER_LINK_CLOCK_H
#define MILKYTRACKER_LINK_CLOCK_H

#include <cstdint>
#include <cstddef>
#include "LinkPulseWindow.h"

// IPv4 Link clock. All times are in microseconds, all socket
// addresses and ports passed to this class are in host byte order.
class LinkClock
{
public:
	struct Endpoint {
		uint32_t address;
		uint16_t port;
	};
	struct Step {
		bool start,stop;
		unsigned pulses;
		LinkPulseWindow window;
	};
	enum { MaxPacket=512, PingSize=25, TicksPerBeat=LinkPulseWindow::TicksPerBeat, DiscoveryPort=20808 };
	struct Reply {
		Endpoint to;
		uint8_t bytes[128];
		unsigned size;
	};
	static const uint32_t Group=0xe04c4e4b; // 224.76.78.75

	bool create(unsigned bpm,int64_t now,Endpoint local);
	bool participating() const { return active; }
	unsigned peers() const;
	bool receive(const uint8_t *bytes,size_t size,Endpoint from,int64_t now,LinkClock *probe=nullptr);
	void consider(const LinkClock &probe,int64_t now);
	bool ping(int64_t now,Endpoint &to,uint8_t (&packet)[PingSize]);
	// Remain passive until a local edit on a locked session.
	Endpoint target() const { return peer; }
	Endpoint localEndpoint() const { return measurement; }
	bool setTempo(unsigned bpm,int64_t now,Endpoint local);
	bool setTransport(bool play,int64_t now,Endpoint local);
	unsigned pulsesBeforeStop(int64_t now) const;
	bool announcement(int64_t now,Reply &reply,bool leaving=false);
	bool pong(const uint8_t *bytes,size_t size,Endpoint from,int64_t now,Reply &reply) const;
	Step advance(int64_t now,bool playing,bool followTransport);
	unsigned bpm() const { return locked ? (60000000+period/2)/period : 0; }
	void disarm() { armed=false; }

private:
	struct Member {
		uint64_t id,group;
		uint32_t address;
		int64_t expiry;
	};
	// Bounded storage for the application task, including peers measuring
	// our clock before they have switched to our session.
	Member members[8]={};
	bool active=false,connected=false;
	bool remember(uint64_t id,uint64_t group,uint32_t address,int64_t expiry,int64_t now);
	bool known(uint32_t address,int64_t now) const;
	void expireMembers(int64_t now);
	bool synchronized(int64_t now) const;
	bool canPublish(int64_t now,Endpoint local) const;
	void join(int64_t now,Endpoint local);
	int64_t microbeatAt(int64_t ghost) const;
	unsigned pulsesBeforeTick(int64_t tick) const;
	int64_t tickAt(int64_t now) const;
	Endpoint peer={};
	Endpoint discovery={},measurement={};
	uint64_t identity=0;
	int64_t nextAnnouncement=0;
	uint64_t node=0,session=0;
	int64_t expires=0,request=0,nextRequest=0,lastReply=0;
	int64_t offsets[5]={},offset=0;
	unsigned samples=0,index=0;
	bool locked=false,lost=false,armed=false;
	int64_t beatOrigin=0,timeOrigin=0,nextTick=0;
	unsigned period=0;
	int64_t stateTime=0,stateBeat=0;
	bool statePlaying=false,pending=false;
};

#endif
