#include "LinkClock.h"
#include <algorithm>
#include <cstring>

// Link v1 wire format. See Ableton Link 4.1.1 discovery/v1/Messages.hpp,
// link/PeerState.hpp, link/Measurement.hpp and link/PingResponder.hpp.
// Read network integers bytewise. Entry values need not be word aligned.
namespace {
uint64_t readBE(const uint8_t *p,unsigned n)
{
	uint64_t value=0;
	while (n--) value=(value<<8)|*p++;
	return value;
}

struct Fields
{
	const uint8_t *timeline=nullptr,*membership=nullptr,*endpoint=nullptr;
	const uint8_t *transport=nullptr,*host=nullptr,*ghost=nullptr;

	bool parse(const uint8_t *p,size_t size)
	{
		while (size) {
			if (size<8) return false;
			const uint32_t length=readBE(p+4,4);
			if (length>size-8) return false;
			const uint8_t **field=nullptr;
			unsigned expected=0;
			if (!memcmp(p,"tmln",4)) { field=&timeline; expected=24; }
			else if (!memcmp(p,"sess",4)) { field=&membership; expected=8; }
			else if (!memcmp(p,"mep4",4)) { field=&endpoint; expected=6; }
			else if (!memcmp(p,"stst",4)) { field=&transport; expected=17; }
			else if (!memcmp(p,"__ht",4)) { field=&host; expected=8; }
			else if (!memcmp(p,"__gt",4)) { field=&ghost; expected=8; }
			if (field) {
				if (*field || length!=expected) return false;
				*field=p+8;
			}
			size-=8+length;
			p+=8+length;
		}
		return membership!=nullptr;
	}
};

bool bounded(int64_t v)
{
	const int64_t limit=int64_t(1)<<55;
	return v>=-limit && v<=limit;
}

int64_t floorDiv(int64_t n,int64_t d)
{
	return n/d-(n%d<0);
}

void writeBE(uint8_t *&p,uint64_t value,unsigned n)
{
	while (n) *p++=uint8_t(value>>(8*--n));
}

void entry(uint8_t *&p,const char (&key)[5],uint32_t length)
{
	memcpy(p,key,4);
	p+=4;
	writeBE(p,length,4);
}
}

bool LinkClock::createPeriod(unsigned us,int64_t now,Endpoint local)
{
	if (!validPeriod(us) || now<=0 || !bounded(now) || !local.address || !local.port)
		return false;
	*this=LinkClock();
	join(now,local);
	active=locked=true;
	session=identity;
	offset=-now;
	period=us;
	discovery={Group,DiscoveryPort};
	return true;
}

unsigned LinkClock::peers() const
{
	if (!active) return locked ? 1 : 0;
	unsigned count=0;
	for (const auto &m:members) if (m.expiry && m.group==session) ++count;
	return count;
}

bool LinkClock::remember(uint64_t id,uint64_t group,uint32_t address,int64_t expiry,int64_t now)
{
	Member *slot=nullptr;
	for (auto &m:members) {
		if (m.expiry>now && m.id==id) {
			if (m.address!=address) return false;
			slot=&m;
			break;
		}
		if (m.expiry<=now) slot=&m;
	}
	if (!slot) return false;
	// Let a newcomer measure us without waiting for the next heartbeat.
	if (slot->expiry<=now) nextAnnouncement=now;
	*slot={id,group,address,expiry};
	if (group==session) connected=true;
	return true;
}

bool LinkClock::known(uint32_t address,int64_t now) const
{
	if (!active) return peer.address==address && now<expires;
	for (const auto &m:members) if (m.address==address && m.expiry>now) return true;
	return false;
}

void LinkClock::expireMembers(int64_t now)
{
	for (auto &m:members) if (m.expiry && m.expiry<=now) m={};
	if (!connected || peers()) return;
	// Link Controller::resetState starts a fresh session when the last
	// member leaves. Preserve musical position, including the next tick.
	connected=false;
	beatOrigin=microbeatAt(now+offset);
	timeOrigin=0;
	offset=-now;
	stateTime=stateBeat=0;
	statePlaying=pending=false;
	identity=0;
	join(now,measurement);
	session=identity;
}

void LinkClock::consider(const LinkClock &probe,int64_t now)
{
	if (!active || !probe.synchronized(now) || probe.node==identity) return;
	if (probe.session==session) {
		// Only the founding node can correct our clock in this session.
		if (probe.node==session) offset=probe.offset;
		return;
	}
	// Link Sessions::handleSuccessfulMeasurement prefers the older ghost
	// clock. Within 500 ms it compares the eight ID bytes in network order.
	const int64_t difference=probe.offset-offset;
	if (!(difference>500000 || (difference>-500000 && difference<500000 && probe.session<session)))
		return;
	session=probe.session;
	offset=probe.offset;
	beatOrigin=probe.beatOrigin;
	timeOrigin=probe.timeOrigin;
	period=probe.period;
	stateBeat=probe.stateBeat;
	stateTime=probe.stateTime;
	statePlaying=probe.statePlaying;
	pending=stateTime!=0;
	disarm();
	connected=true;
	nextAnnouncement=now;
}

bool LinkClock::receive(const uint8_t *bytes,size_t size,Endpoint from,int64_t now,LinkClock *probe)
{
	if (!bytes || size<9 || size>MaxPacket || !from.port || !from.address ||
	    from.address>=0xe0000000U || now<=0 || !bounded(now)) return false;
	Fields fields;
	if (!memcmp(bytes,"_link_v\1\2",9)) {
		if (!request || from.address!=peer.address || from.port!=peer.port ||
		    now<request || now-request>100000 || now>=expires ||
		    !fields.parse(bytes+9,size-9) || !fields.host || !fields.ghost ||
		    readBE(fields.membership,8)!=session || readBE(fields.host,8)!=uint64_t(request))
			return false;
		const int64_t ghost=readBE(fields.ghost,8);
		if (!bounded(ghost)) return false;
		// The remote clock sampled between our send and receive times.
		// Median filtering keeps an occasional slow frame out of the phase.
		offsets[index]=ghost-(request+(now-request)/2);
		index=(index+1)%5;
		if (samples<5) ++samples;
		int64_t sorted[5];
		// At most five samples. Keep sorting small on 68k.
		for (unsigned i=0;i<samples;++i) {
			unsigned pos=i;
			while (pos && sorted[pos-1]>offsets[i]) {
				sorted[pos]=sorted[pos-1];
				--pos;
			}
			sorted[pos]=offsets[i];
		}
		offset=sorted[samples/2];
		locked=samples>=3;
		request=0;
		lastReply=now;
		nextRequest=now+(locked ? 500000 : 50000);
		return true;
	}

	if (size<20 || memcmp(bytes,"_asdp_v\1",8) || readBE(bytes+10,2)!=0) return false;
	const uint64_t id=readBE(bytes+12,8);
	if (identity && id==identity) return false;
	if (peer.port && (id!=node || from.address!=peer.address)) return false;
	if (bytes[8]==3) {
		if (active) {
			if (size!=20) return false;
			if (probe) probe->receive(bytes,size,from,now);
			for (auto &m:members) {
				if (m.expiry && m.id==id && m.address==from.address) {
					m={};
					return true;
				}
			}
			return false;
		}
		if (!peer.port || size!=20) return false;
		const bool stop=locked;
		*this=LinkClock();
		lost=stop;
		return true;
	}
	if ((bytes[8]!=1 && bytes[8]!=2) || !bytes[9] ||
	    !fields.parse(bytes+20,size-20) || !fields.timeline || !fields.endpoint) return false;
	const uint64_t duration=readBE(fields.timeline,8);
	const int64_t beat=readBE(fields.timeline+8,8),time=readBE(fields.timeline+16,8);
	const uint64_t group=readBE(fields.membership,8);
	const uint16_t port=readBE(fields.endpoint+4,2);
	// Only measure the sender of the announcement, never a third party.
	if (readBE(fields.endpoint,4)!=from.address || !port || duration<60000 ||
	    duration>3000000 || !bounded(beat) || !bounded(time)) return false;
	const int64_t expiry=now+std::min<unsigned>(bytes[9],10)*1000000;
	if (active) {
		if (!remember(id,group,from.address,expiry,now)) return false;
		if (probe) {
			// Reserve the measurement socket for another session while
			// deciding which clock wins. Once a peer joins us it is no
			// longer a candidate, unless it owns our current session.
			if (group!=session && probe->session==session) *probe=LinkClock();
			if (group!=session || id==session) probe->receive(bytes,size,from,now);
			else if (id==probe->node) *probe=LinkClock();
		}
		if (group!=session) return true;
	} else if (peer.port && (group!=session || port!=peer.port || now>=expires)) {
		const bool stop=locked;
		*this=LinkClock();
		lost=stop;
	}
	const bool first=!active && !peer.port;
	if (first) {
		peer={from.address,port};
		node=id;
		session=group;
		lastReply=now;
	}
	if (!active) {
		discovery=from;
		expires=expiry;
	}
	// Link Sessions::updateTimeline orders changes by their beat origin.
	// A repeated or delayed packet must not roll back a local tempo edit.
	if (first || beat>beatOrigin) {
		period=duration;
		beatOrigin=beat;
		timeOrigin=time;
		if (active) nextAnnouncement=now;
	}
	if (fields.transport) {
		const int64_t stamp=readBE(fields.transport+9,8);
		const int64_t at=readBE(fields.transport+1,8);
		if (stamp>stateTime && bounded(stamp) && bounded(at) && fields.transport[0]<=1) {
			stateTime=stamp;
			stateBeat=at;
			statePlaying=fields.transport[0]!=0;
			pending=true;
			if (active) nextAnnouncement=now;
		}
	}
	return true;
}

bool LinkClock::synchronized(int64_t now) const
{
	return locked && (active || (now>=lastReply && now-lastReply<=MeasurementTimeoutUs && now<expires));
}

bool LinkClock::canPublish(int64_t now,Endpoint local) const
{
	return synchronized(now) && local.address && local.port && bounded(now+offset);
}

int64_t LinkClock::microbeatAt(int64_t ghost) const
{
	const int64_t elapsed=ghost-timeOrigin;
	const int64_t fraction=(elapsed%period)*1000000;
	return beatOrigin+(elapsed/period)*1000000+
		(fraction+(fraction<0 ? -int64_t(period/2) : int64_t(period/2)))/period;
}

bool LinkClock::setPeriod(unsigned us,int64_t now,Endpoint local)
{
	if (!canPublish(now,local) || !validPeriod(us)) return false;
	// Move the origin along the old timeline before changing its slope.
	// Use signed microbeats, with no floating point requirement on 68020.
	const int64_t ghost=now+offset;
	const int64_t at=microbeatAt(ghost);
	if (at<=beatOrigin || !bounded(at)) return false;
	beatOrigin=at;
	timeOrigin=ghost;
	period=us;
	join(now,local);
	return true;
}

bool LinkClock::continuous(int64_t tick,int64_t now) const
{
	if (!armed || nextTick-tick>resolutionPerBeat) return false;
	const int64_t gap=tick-nextTick;
	if (gap<=resolutionPerBeat) return true;
	// Desktop audio can keep playing while the application task stalls.
	// Reconcile those pulses only if the previous clock could have
	// reached this tick. A jump on the wire still requires a new epoch.
	if (!projectionPeriod || now<projectionStart || now>projectionEnd) return false;
	const int64_t elapsed=(now-projectionStart)*resolutionPerBeat;
	return gap<=elapsed/projectionPeriod+1;
}

unsigned LinkClock::pulsesBeforeTick(int64_t tick,int64_t now) const
{
	if (tick<=nextTick || !continuous(tick,now)) return 0;
	return unsigned(tick-nextTick);
}

unsigned LinkClock::pulsesBeforeStop(int64_t now) const
{
	if (!armed || !synchronized(now)) return 0;
	const int64_t beat=microbeatAt(now+offset);
	if (!bounded(beat)) return 0;
	return pulsesBeforeTick(-floorDiv(-beat*resolutionPerBeat,1000000),now);
}

bool LinkClock::setTransport(bool play,int64_t now,Endpoint local)
{
	if (!canPublish(now,local)) return false;
	const int64_t ghost=now+offset;
	// A Start announces the same downbeat that will release our first
	// local tracker tick. Stop is immediate, including before that beat.
	const int64_t beat=play ? (floorDiv(tickAt(now),resolutionPerBeat)+1)*1000000
	                        : microbeatAt(ghost);
	if (!bounded(beat) || !bounded(stateTime+1)) return false;
	stateBeat=beat;
	statePlaying=play;
	// The SDK orders start/stop changes by the time of the request, not
	// the scheduled beat. Allow a second command in the same clock tick.
	stateTime=std::max(ghost,stateTime+1);
	pending=false;
	projectionPeriod=0;
	armed=play;
	if (play) nextTick=(beat/1000000)*resolutionPerBeat;
	join(now,local);
	return true;
}

void LinkClock::join(int64_t now,Endpoint local)
{
	measurement=local;
	// A stable node identifier for this connection, distinct from the
	// session ID and the remote node even for two local Link applications.
	if (!identity) {
		identity=(uint64_t(local.address)<<32)^(uint64_t(local.port)<<16)^uint64_t(now);
		while (!identity || identity==node || identity==session) ++identity;
	}
	nextAnnouncement=now;
}

bool LinkClock::announcement(int64_t now,Reply &reply,bool leaving)
{
	if (!identity || (!leaving && (now<nextAnnouncement || (!active && now>=expires)))) return false;
	reply.to=discovery;
	uint8_t *p=reply.bytes;
	memcpy(p,"_asdp_v\1",8);
	p+=8;
	*p++=leaving ? 3 : active ? 1 : 2; // ByeBye, multicast Alive or unicast Response
	*p++=leaving ? 0 : 5;
	writeBE(p,0,2);
	writeBE(p,identity,8);
	if (leaving) identity=0;
	else {
		entry(p,"tmln",24);
		writeBE(p,period,8);
		writeBE(p,beatOrigin,8);
		writeBE(p,timeOrigin,8);
		entry(p,"sess",8);
		writeBE(p,session,8);
		entry(p,"stst",17);
		*p++=statePlaying;
		writeBE(p,stateBeat,8);
		writeBE(p,stateTime,8);
		entry(p,"mep4",6);
		writeBE(p,measurement.address,4);
		writeBE(p,measurement.port,2);
		nextAnnouncement=now+1000000;
	}
	reply.size=unsigned(p-reply.bytes);
	return true;
}

bool LinkClock::pong(const uint8_t *bytes,size_t size,Endpoint from,int64_t now,Reply &reply) const
{
	// The SDK measures with HostTime and optionally PrevGHostTime. Echo
	// only these fixed-size fields to the connected peer.
	if (!identity || !from.port || !known(from.address,now) ||
	    !bytes || (size!=PingSize && size!=PingSize+16) ||
	    memcmp(bytes,"_link_v\1\1__ht\0\0\0\010",17) ||
	    (size>PingSize && memcmp(bytes+PingSize,"_pgt\0\0\0\010",8))) return false;
	reply.to=from;
	uint8_t *p=reply.bytes;
	memcpy(p,"_link_v\1\2",9);
	p+=9;
	entry(p,"sess",8);
	writeBE(p,session,8);
	entry(p,"__gt",8);
	writeBE(p,now+offset,8);
	memcpy(p,bytes+9,size-9);
	reply.size=unsigned(size+32);
	return true;
}

bool LinkClock::ping(int64_t now,Endpoint &to,uint8_t (&packet)[PingSize])
{
	if (!peer.port || now<nextRequest || now>=expires) return false;
	request=now;
	nextRequest=now+150000;
	to=peer;
	// Version 1, Ping, HostTime with an eight-byte value.
	static const uint8_t header[]={'_','l','i','n','k','_','v',1,1,'_','_','h','t',0,0,0,8};
	memcpy(packet,header,sizeof header);
	for (int i=0;i<8;++i) packet[17+i]=uint64_t(now)>>(56-i*8);
	return true;
}

int64_t LinkClock::tickAt(int64_t now) const
{
	// Link uses signed microbeats. Split into integral and fractional beats
	// to keep the multiplications in range even with a long-running peer.
	const int64_t elapsed=now+offset-timeOrigin;
	const int64_t whole=beatOrigin/1000000+elapsed/period;
	const int64_t frac=(beatOrigin%1000000)*period+(elapsed%period)*1000000;
	return whole*resolutionPerBeat+floorDiv(frac*resolutionPerBeat,int64_t(period)*1000000);
}

LinkClock::Step LinkClock::advance(int64_t now,bool playing,bool followTransport,unsigned quantum,bool desktopAudio)
{
	Step step={};
	if (active) expireMembers(now);
	if (peer.port && (now>=expires || now<lastReply || now-lastReply>MeasurementTimeoutUs)) {
		step.stop=playing && (locked || lost);
		*this=LinkClock();
		return step;
	}
	if (lost) {
		lost=false;
		step.stop=playing;
		return step;
	}
	if (!playing) disarm();
	if (!locked) return step;
	step.window.reset=resetProjection;
	resetProjection=false;
	const int64_t tick=tickAt(now);
	// Start Stop Sync reports the transport request, not the time at
	// which Live's launch progress bar finishes. Like the SDK's
	// requestBeatAtStartPlayingTime(0, quantum), align to session beat
	// zero. Apply the rate only after finding that boundary. Stops never
	// wait for the next bar.
	const int64_t grid=int64_t(quantum && quantum<=16 ? quantum : 1)*1000000;
	const int64_t launch=pending && statePlaying ? -floorDiv(-stateBeat,grid)*grid : stateBeat;
	const int64_t eventTick=pending ? -floorDiv(-launch*resolutionPerBeat,1000000) : 0;
	// Reserve time to suspend and restart a desktop mixer. The first
	// pulse is still due at the boundary, even if polling stalls here.
	if (desktopAudio && pending && statePlaying && followTransport && !playing &&
	    tick<eventTick && eventTick-tick<=resolutionPerBeat &&
	    (eventTick-tick)*period<=int64_t(LinkPulseWindow::HorizonUs)*resolutionPerBeat) {
		step.prepare=true;
		step.window.reset=true;
		nextTick=eventTick;
		pending=false;
		armed=playing=true;
	}
	if (pending && tick>=eventTick) {
		pending=false;
		if (followTransport && !statePlaying) {
			// A display frame can span the last few ticks and the stop.
			// The transport interval excludes the stop beat itself.
			if (playing) step.pulses=pulsesBeforeTick(eventTick,now);
			disarm();
			step.stop=playing;
			return step;
		}
		if (followTransport && !playing) {
			step.start=true;
			playing=true;
			// Don't skip a scheduled downbeat if we polled a few ticks late.
			const int64_t late=tick-eventTick;
			if (late<=3 || (desktopAudio && late<resolutionPerBeat &&
			    late*period<=int64_t(LinkPulseWindow::HorizonUs)*resolutionPerBeat)) {
				step.window.reset=true;
				nextTick=eventTick;
				armed=true;
			}
		}
	}
	if (!playing) return step;
	// Quantize a fresh local or remote start to the next beat. A tempo
	// update keeps the existing beat number, avoiding a second trigger.
	if (!continuous(tick,now)) {
		step.window.reset=true;
		nextTick=-floorDiv(-tick,resolutionPerBeat)*resolutionPerBeat;
		armed=true;
	}
	if (tick>=nextTick) {
		step.pulses=unsigned(tick-nextTick+1);
		nextTick=tick+1;
	}

	// Invert tickAt for the first unreported pulse. Round its deadline
	// up, so the audio clock can never run ahead of the session phase.
	const int64_t elapsed=now+offset-timeOrigin;
	const int64_t delay=(nextTick-(beatOrigin/1000000)*resolutionPerBeat)*period
		-floorDiv((beatOrigin%1000000)*period*resolutionPerBeat,1000000)-elapsed*resolutionPerBeat;
	projectionPeriod=0;
	int64_t horizon=desktopAudio ? int64_t(MeasurementTimeoutUs) : int64_t(LinkPulseWindow::HorizonUs);
	if (peer.port) {
		if (expires-now<horizon) horizon=expires-now;
		if (lastReply+MeasurementTimeoutUs-now<horizon) horizon=lastReply+MeasurementTimeoutUs-now;
	}
	if (delay>0 && delay<=horizon*resolutionPerBeat) {
		auto &window=step.window;
		window.origin=uint32_t(now);
		window.deadline=uint32_t(delay);
		window.period=period;
		window.resolution=resolutionPerBeat;
		window.end=uint32_t(horizon*resolutionPerBeat);
		if (pending && followTransport && !statePlaying) {
			// A scheduled stop excludes its own tick.
			const int64_t stop=delay+(eventTick-nextTick)*period;
			if (stop<=window.end) window.end=stop>0 ? uint32_t(stop-1) : 0;
		}
		if (desktopAudio) {
			projectionPeriod=period;
			projectionStart=now;
			projectionEnd=now+horizon;
		}
	}
	return step;
}
