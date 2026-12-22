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
}

bool LinkClock::receive(const uint8_t *bytes,size_t size,Endpoint from,int64_t now)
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
	if (peer.port && (id!=node || from.address!=peer.address)) return false;
	if (bytes[8]==3) {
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
	if (peer.port && (group!=session || port!=peer.port || now>=expires)) {
		const bool stop=locked;
		*this=LinkClock();
		lost=stop;
	}
	if (!peer.port) {
		peer={from.address,port};
		node=id;
		session=group;
		lastReply=now;
	}
	expires=now+std::min<unsigned>(bytes[9],10)*1000000;
	period=duration;
	beatOrigin=beat;
	timeOrigin=time;
	if (fields.transport) {
		const int64_t stamp=readBE(fields.transport+9,8);
		const int64_t at=readBE(fields.transport+1,8);
		if (stamp>stateTime && bounded(stamp) && bounded(at) && fields.transport[0]<=1) {
			stateTime=stamp;
			stateBeat=at;
			statePlaying=fields.transport[0]!=0;
			pending=true;
		}
	}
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
	return whole*TicksPerBeat+floorDiv(frac*TicksPerBeat,int64_t(period)*1000000);
}

LinkClock::Step LinkClock::advance(int64_t now,bool playing,bool followTransport)
{
	Step step={};
	if (peer.port && (now>=expires || now<lastReply || now-lastReply>2000000)) {
		step.stop=playing && (locked || lost);
		*this=LinkClock();
		return step;
	}
	if (lost) {
		lost=false;
		step.stop=playing;
		return step;
	}
	if (!playing) armed=false;
	if (!locked) return step;
	const int64_t tick=tickAt(now);
	const int64_t eventTick=pending ? -floorDiv(-stateBeat*TicksPerBeat,1000000) : 0;
	if (pending && tick>=eventTick) {
		pending=false;
		if (followTransport && !statePlaying) {
			// A display frame can span the last few ticks and the stop.
			// The transport interval excludes the stop beat itself.
			if (playing && armed && eventTick>nextTick && eventTick-nextTick<=TicksPerBeat)
				step.pulses=unsigned(eventTick-nextTick);
			armed=false;
			step.stop=playing;
			return step;
		}
		if (followTransport && !playing) {
			step.start=true;
			playing=true;
			// Don't skip a scheduled downbeat if we polled a few ticks late.
			if (stateBeat%1000000==0 && tick-eventTick<=3) {
				nextTick=eventTick;
				armed=true;
			}
		}
	}
	if (!playing) return step;
	// Quantize a fresh local or remote start to the next beat. A tempo
	// update keeps the existing beat number, avoiding a second trigger.
	if (!armed || tick-nextTick>TicksPerBeat || nextTick-tick>TicksPerBeat) {
		nextTick=-floorDiv(-tick,TicksPerBeat)*TicksPerBeat;
		armed=true;
	}
	if (tick>=nextTick) {
		step.pulses=unsigned(tick-nextTick+1);
		nextTick=tick+1;
	}
	return step;
}
