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
		bool start,stop,prepare;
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

	// Number of tracker pulses per session beat. The wire timeline always
	// remains in Link beats, including start/stop positions and tempo edits.
	enum class Rate { Half, Normal, Double };
	static unsigned resolution(Rate rate,bool output) {
		if (rate==Rate::Normal) return TicksPerBeat;
		return (rate==Rate::Double)!=output ? 2*TicksPerBeat : TicksPerBeat/2;
	}
	static bool validPeriod(unsigned us) { return us>=60000 && us<=3000000; }
	static unsigned scaledPeriod(unsigned us,Rate scale) {
		return scale==Rate::Half ? us*2 : scale==Rate::Double ? (us+1)/2 : us;
	}
	static unsigned periodFor(unsigned bpm) { return bpm>=20 && bpm<=999 ? (60000000+bpm/2)/bpm : 0; }
	unsigned sessionPeriod() const { return locked ? period : 0; }
	void setResolution(unsigned pulses) {
		if (pulses!=resolutionPerBeat && (pulses==12 || pulses==24 || pulses==48)) {
			if (armed) {
				// Round the first unplayed pulse up on the new grid.
				const int64_t n=nextTick*pulses;
				nextTick=n/resolutionPerBeat+(n%resolutionPerBeat>0);
				resetProjection=true;
			}
			projectionPeriod=0;
			resolutionPerBeat=pulses;
		}
	}
	unsigned playbackBPM() const { return locked ? (2500000*resolutionPerBeat+period/2)/period : 0; }
	bool create(unsigned bpm,int64_t now,Endpoint local) { return createPeriod(periodFor(bpm),now,local); }
	bool createPeriod(unsigned us,int64_t now,Endpoint local);
	bool participating() const { return active; }
	unsigned peers() const;
	bool receive(const uint8_t *bytes,size_t size,Endpoint from,int64_t now,LinkClock *probe=nullptr);
	void consider(const LinkClock &probe,int64_t now);
	bool ping(int64_t now,Endpoint &to,uint8_t (&packet)[PingSize]);
	// A follower can acknowledge membership without proposing a tempo,
	// transport change or new session.
	void acknowledge(int64_t now,Endpoint local)
	{
		if (!identity && canPublish(now,local)) join(now,local);
	}
	Endpoint target() const { return peer; }
	Endpoint localEndpoint() const { return measurement; }
	bool setTempo(unsigned bpm,int64_t now,Endpoint local) { return setPeriod(periodFor(bpm),now,local); }
	bool setPeriod(unsigned us,int64_t now,Endpoint local);
	bool setTransport(bool play,int64_t now,Endpoint local);
	unsigned pulsesBeforeStop(int64_t now) const;
	bool announcement(int64_t now,Reply &reply,bool leaving=false);
	bool pong(const uint8_t *bytes,size_t size,Endpoint from,int64_t now,Reply &reply) const;
	Step advance(int64_t now,bool playing,bool followTransport,unsigned quantum=1,bool desktopAudio=false);
	unsigned bpm() const { return locked ? (60000000+period/2)/period : 0; }
	void disarm() { armed=false; projectionPeriod=0; }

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
	enum { MeasurementTimeoutUs=2000000 };
	bool continuous(int64_t tick,int64_t now) const;
	unsigned pulsesBeforeTick(int64_t tick,int64_t now) const;
	int64_t tickAt(int64_t now) const;
	Endpoint peer={};
	Endpoint discovery={},measurement={};
	uint64_t identity=0;
	int64_t nextAnnouncement=0;
	uint64_t node=0,session=0;
	int64_t expires=0,request=0,nextRequest=0,lastReply=0;
	int64_t offsets[5]={},offset=0;
	unsigned samples=0,index=0;
	bool resetProjection=false;
	bool locked=false,lost=false,armed=false;
	int64_t projectionStart=0,projectionEnd=0;
	unsigned projectionPeriod=0;
	int64_t beatOrigin=0,timeOrigin=0,nextTick=0;
	unsigned period=0,resolutionPerBeat=TicksPerBeat;
	int64_t stateTime=0,stateBeat=0;
	bool statePlaying=false,pending=false;
};

#endif
