// Link v1 fixture with a 125 BPM timeline, a measurement endpoint and
// optional transport. No network or Amiga runtime is needed.
#include "LinkClock.h"
#include "MidiStream.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#test); std::abort(); } } while (0)

namespace {
using Bytes=std::vector<uint8_t>;
const LinkClock::Endpoint source={0x7f000001,20808},measurement={0x7f000001,37280};
const int64_t host=1545449484000000LL;
void put(Bytes &bytes,uint64_t value,int count=8)
{
	while (count--) bytes.push_back(value>>(8*count));
}
void field(Bytes &bytes,const char *name,int size)
{
	bytes.insert(bytes.end(),name,name+4);
	put(bytes,size,4);
}

Bytes alive(int64_t period=480000,int64_t beat=0,int64_t time=0,bool play=true,
            int64_t actionBeat=3000000,int64_t timestamp=1000000)
{
	Bytes b={'_','a','s','d','p','_','v',1,1,5,0,0};
	put(b,123);
	field(b,"tmln",24);
	put(b,period); put(b,beat); put(b,time);
	field(b,"sess",8); put(b,321);
	field(b,"stst",17); put(b,play,1); put(b,actionBeat); put(b,timestamp);
	field(b,"mep4",6); put(b,measurement.address,4); put(b,measurement.port,2);
	return b;
}

bool receive(LinkClock &clock,const Bytes &bytes,int64_t time)
{
	return clock.receive(bytes.data(),bytes.size(),source,host+time);
}

void measure(LinkClock &clock,int64_t t,int64_t error=0)
{
	uint8_t packet[LinkClock::PingSize];
	LinkClock::Endpoint to;
	CHECK(clock.ping(host+t,to,packet));
	CHECK(to.address==measurement.address && to.port==measurement.port);
	CHECK(!memcmp(packet,"_link_v\1\1__ht\0\0\0\010",17));
	Bytes reply={'_','l','i','n','k','_','v',1,2};
	field(reply,"sess",8); put(reply,321);
	field(reply,"__gt",8); put(reply,t+500+error);
	reply.insert(reply.end(),packet+9,packet+sizeof packet);
	CHECK(!clock.receive(reply.data(),reply.size(),source,host+t+1000));
	CHECK(clock.receive(reply.data(),reply.size(),measurement,host+t+1000));
	CHECK(!clock.receive(reply.data(),reply.size(),measurement,host+t+1000));
}

void lock(LinkClock &clock)
{
	measure(clock,0);
	measure(clock,60000,30000);
	CHECK(clock.bpm()==0);
	measure(clock,120000);
	CHECK(clock.bpm()==125);
}

void invalidPackets()
{
	auto b=alive();
	LinkClock clock;
	for (size_t i=0;i<b.size();++i)
		CHECK(!clock.receive(b.data(),i,source,host));
	CHECK(!clock.receive(b.data(),b.size(),{0x7f000002,20808},host));
	CHECK(!receive(clock,alive(0),0));
	CHECK(!receive(clock,alive(-1),0));
	b[24]=0xff;
	CHECK(!receive(clock,b,0));
	b=alive();
	field(b,"sess",8); put(b,321);
	CHECK(!receive(clock,b,0));
	b=alive();
	field(b,"more",2); put(b,32,2);
	CHECK(receive(clock,b,0));
	// Another peer cannot replace the selected timeline while it is live.
	b[19]++;
	CHECK(!receive(clock,b,0));
}

void transport()
{
	LinkClock clock;
	CHECK(receive(clock,alive(),0));
	lock(clock);
	CHECK(!clock.advance(host+1439999,false,true).start);
	auto step=clock.advance(host+1440000,false,true);
	CHECK(step.start && step.pulses==1);
	CHECK(!clock.advance(host+1440001,true,true).pulses);
	CHECK(receive(clock,alive(),1500000));
	CHECK(!clock.advance(host+1500000,true,true).start);
	// At beat four, change from 125 to 100 BPM with phase preserved.
	CHECK(receive(clock,alive(600000,4000000,1920000,false,5000000,1900000),1920000));
	CHECK(clock.bpm()==100);
	CHECK(clock.advance(host+1920000,true,true).pulses==21);
	CHECK(!clock.advance(host+1944999,true,true).pulses);
	CHECK(clock.advance(host+1945000,true,true).pulses==1);
	measure(clock,2000000);
	step=clock.advance(host+2480000,true,true);
	CHECK(!step.stop && step.pulses==21);
	step=clock.advance(host+2530000,true,true);
	CHECK(step.stop && step.pulses==1);
	CHECK(!clock.advance(host+2530001,false,true).stop);
	CHECK(clock.advance(host+4100000,true,true).stop);
	CHECK(!clock.bpm());
}

void delayedFrames()
{
	LinkClock clock;
	CHECK(receive(clock,alive(),0));
	lock(clock);
	MidiStream stream(false,true,1);
	stream.linkIn=true;
	// Six beats at 125 BPM. Deliver the start late and let the display
	// frame containing Stop also cover the final unplayed tick.
	auto step=clock.advance(host+1465000,false,true);
	CHECK(step.start && step.pulses==2);
	stream.start();
	for (int t=1465000;;t+=60000) {
		if (t==2005000) measure(clock,t-10000);
		if (t==3925000) {
			measure(clock,t-10000);
			CHECK(receive(clock,alive(480000,0,0,false,9000000,3900000),t));
		}
		if (t!=1465000) step=clock.advance(host+t,true,true);
		for (unsigned i=0;i<step.pulses;++i) stream.pulse();
		if (step.stop) break;
		CHECK(t<4320000);
		while (stream.due(false)) stream.tick();
	}
	CHECK(stream.pendingPulses());
	while (stream.due(false)) stream.tick();
	stream.stop();
	unsigned msg;
	CHECK(stream.pop(msg) && msg==0xfa000000);
	for (int i=0;i<144;++i) CHECK(stream.pop(msg) && msg==0xf8000000);
	CHECK(stream.pop(msg) && msg==0xfc000000 && !stream.pop(msg));
}

void localPlay()
{
	LinkClock clock;
	CHECK(receive(clock,alive(480000,-1000000,0),0));
	lock(clock);
	CHECK(!clock.advance(host+200000,true,false).pulses);
	CHECK(clock.advance(host+480000,true,false).pulses==1);
	CHECK(clock.advance(host+540000,true,false).pulses==3);
	CHECK(!clock.advance(host+1500000,false,false).start);
	auto bye=alive();
	bye.resize(20); bye[8]=3;
	CHECK(receive(clock,bye,1510000));
	CHECK(clock.advance(host+1510000,true,false).stop);
	CHECK(!clock.bpm());

	MidiStream stream(false,true,2);
	stream.linkIn=true;
	stream.start();
	unsigned msg;
	CHECK(!stream.pop(msg) && !stream.due(true));
	for (int i=0;i<24;++i) {
		stream.pulse();
		CHECK(stream.pendingPulses());
		CHECK(stream.due(false) && !stream.pendingPulses());
		stream.tick();
		if (!i) CHECK(stream.pop(msg) && msg==0xfa000000);
		if (!(i%2)) CHECK(stream.pop(msg) && msg==0xf8000000);
		CHECK(!stream.pop(msg));
	}
	stream.stop();
	CHECK(stream.pop(msg) && msg==0xfc000000 && !stream.pop(msg));
}
}

int main()
{
	invalidPackets();
	transport();
	delayedFrames();
	localPlay();
	return 0;
}
