#ifndef MILKYTRACKER_LINK_CLOCK_H
#define MILKYTRACKER_LINK_CLOCK_H

#include <cstdint>
#include <cstddef>

// One-way IPv4 Link follower. All times are in microseconds, all socket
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
	};
	enum { MaxPacket=512, PingSize=25, TicksPerBeat=24, DiscoveryPort=20808 };
	static const uint32_t Group=0xe04c4e4b; // 224.76.78.75

	bool receive(const uint8_t *bytes,size_t size,Endpoint from,int64_t now);
	bool ping(int64_t now,Endpoint &to,uint8_t (&packet)[PingSize]);
	Step advance(int64_t now,bool playing,bool followTransport);
	unsigned bpm() const { return locked ? (60000000+period/2)/period : 0; }
	void disarm() { armed=false; }

private:
	int64_t tickAt(int64_t now) const;
	Endpoint peer={};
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
