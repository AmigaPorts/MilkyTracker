// Link v1 fixture with a 125 BPM timeline, a measurement endpoint and
// optional transport. No network or Amiga runtime is needed.
#include "LinkClock.h"
#include "SongGrid.h"
#include "LiveArrangement.h"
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

void arrangement()
{
	struct Song {
		struct Header { unsigned ordnum,ord[3]; } header;
		struct Block { unsigned rows; } phead[2];
	} song={{3,{1,0,1}},{{32},{64}}};
	// MIDI SPP 130 = beat 32.5 = row 130 at four rows per beat.
	SongGrid midi={4,24};
	SongGrid::Position position;
	CHECK(midi.locate(song,130,0,4,position));
	CHECK(position.order==2 && position.row==34);
	CHECK(!midi.locate(song,160,0,4,position));
	unsigned quarter=0;
	midi.rows=3;
	CHECK(midi.locateMidi(song,1,position,quarter));
	CHECK(position.order==0 && position.row==0 && quarter==3);
	CHECK(midi.locateMidi(song,86,position,quarter));
	CHECK(position.order==1 && position.row==0 && quarter==2);
	CHECK(midi.locateMidi(song,213,position,quarter));
	CHECK(position.order==2 && position.row==63 && quarter==3);
	CHECK(!midi.locateMidi(song,214,position,quarter));
	CHECK(!midi.locateMidi(song,16384,position,quarter));
	Bytes packet={'M','T','L','1'};
	put(packet,960,4);
	put(packet,2*960,4);
	put(packet,2*960+480,4);
	LiveArrangement live;
	CHECK(!live.read(packet.data(),15) && !live.connected);
	CHECK(live.read(packet.data(),16) && live.connected && live.start==960);
	SongGrid med={16,48};
	CHECK(med.locate(song,live.first,live.length,960,position));
	CHECK(position.order==1 && position.row==0 && position.length==80);
	CHECK(!med.locate(song,live.first,live.length+1,960,position));
	CHECK(!med.locate(song,live.first,4*960,960,position));
	CHECK(!med.locate(song,0xffffffffu,0xffffffffu,960,position));
	packet[3]='2';
	CHECK(!live.read(packet.data(),16));
}

void launchGrid()
{
	for (unsigned resolution : {12u,24u,48u}) {
		for (int64_t request : {1200000,4000000}) {
			LinkClock clock;
			CHECK(receive(clock,alive(480000,0,0,true,request),0));
			lock(clock);
			clock.setResolution(resolution);
			CHECK(!clock.advance(host+960000,false,true,4).start);
			CHECK(!clock.advance(host+1919999,false,true,4).start);
			const auto step=clock.advance(host+1920000,false,true,4);
			CHECK(step.start && step.pulses==1);
			CHECK(receive(clock,alive(480000,0,0,false,4250000,1950000),1950000));
			CHECK(!clock.advance(host+2039999,true,true,4).stop);
			CHECK(clock.advance(host+2040000,true,true,4).stop);
		}
	}
	// Stop during the count-in cancels the pending launch.
	LinkClock clock;
	CHECK(receive(clock,alive(480000,0,0,true,1200000),0));
	lock(clock);
	CHECK(!clock.advance(host+960000,false,true,4).start);
	CHECK(receive(clock,alive(480000,0,0,false,2500000,1100000),1100000));
	CHECK(!clock.advance(host+1920000,false,true,4).start);
}

void scaledTempo()
{
	using Rate=LinkClock::Rate;
	for (auto scale : {Rate::Half,Rate::Normal,Rate::Double}) {
		LinkClock clock;
		CHECK(receive(clock,alive(),0));
		lock(clock);
		const unsigned pulses=LinkClock::resolution(scale,false);
		clock.setResolution(pulses);
		CHECK(clock.bpm()==125);
		CHECK(clock.playbackBPM()==(pulses*125+12)/24);
		auto step=clock.advance(host+1440000,false,true);
		CHECK(step.start && step.pulses==1 && step.window.resolution==pulses);
		CHECK(step.window.deadline==480000);
		CHECK(receive(clock,alive(480000,0,0,false,4000000,1700000),1700000));
		step=clock.advance(host+1920000,true,true);
		CHECK(step.stop && step.pulses==pulses-1);

		// In Out mode the session changes rate and local playback stays
		// at the song's original fractional BPM.
		const LinkClock::Endpoint local={0x7f000001,42001};
		const unsigned period=LinkClock::scaledPeriod(212107,scale);
		CHECK(clock.createPeriod(period,host,local));
		clock.setResolution(LinkClock::resolution(scale,true));
		CHECK(clock.playbackBPM()==283);
		CHECK(clock.bpm()==(scale==Rate::Half ? 141u : scale==Rate::Double ? 566u : 283u));
		CHECK(clock.setTransport(true,host+10,local));
		CHECK(clock.advance(host+period,true,false).pulses==1);
		CHECK(clock.advance(host+2*period,true,false).pulses==LinkClock::resolution(scale,true));
	}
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

uint32_t audioNow;
uint32_t readTime() { return audioNow; }

void midiOutputDeadlines()
{
	// Render 80 ms ahead across a 32-bit timer wrap. Exercise a stamped
	// desktop buffer and four consecutive AHI buffers without a timestamp.
	for (bool desktop : {false,true})
	for (unsigned resolution : {12u,24u,48u})
	for (unsigned divisor : {1u,2u}) {
		MidiStream stream(false,true,divisor,nullptr,readTime);
		stream.linkIn=true;
		if (desktop) stream.useLinkQueue(readTime);
		stream.start();
		audioNow=0xfffff000u;
		LinkPulseWindow w={};
		w.origin=audioNow;
		w.resolution=resolution;
		w.period=480000;
		w.deadline=resolution*5000;
		w.end=resolution*125000;
		if (desktop) stream.publishLink(0,w);
		else stream.scheduleLink(0,w,readTime);
		const unsigned block=desktop ? 3840 : 960;
		for (unsigned rendered=0;rendered<3840;rendered+=block) {
			stream.beginLinkBuffer(desktop ? uint64_t(audioNow)+5000 : 0,0,48000,block);
			for (unsigned left=block;left;) {
				unsigned frames=left;
				stream.externalTick(24,48000,frames);
				CHECK(frames && frames<=left);
				left-=frames;
			}
		}
		unsigned msg,wait;
		for (unsigned i=0;i<80000;i+=480000/resolution*divisor) {
			CHECK(!stream.pop(msg,false,&wait) && wait==w.origin+5000+i-audioNow);
			audioNow+=wait;
			if (!i) CHECK(stream.pop(msg) && msg==0xfa000000);
			CHECK(stream.pop(msg) && msg==0xf8000000);
		}
		CHECK(!stream.pendingOutput());
		stream.stop();
		CHECK(stream.pop(msg) && msg==0xfc000000 && !stream.pop(msg));
	}

	MidiStream stream(false,true,1,nullptr,readTime);
	stream.linkIn=true;
	LinkPulseWindow w={};
	w.resolution=48;
	w.period=480000;
	w.deadline=48*10000;
	w.end=48*30000-1; // scheduled stop excludes the third clock
	// Cancel two launches before the output worker wakes, including
	// one that would have sounded before the second Stop arrived.
	for (bool resume : {false,true}) {
		w.origin=audioNow;
		stream.start(resume);
		stream.scheduleLink(0,w,readTime);
		stream.scheduleHardwareClock(50);
		CHECK(stream.pendingOutput());
		stream.stop();
		audioNow+=40000;
	}
	unsigned msg,wait;
	CHECK(!stream.pop(msg) && !stream.pendingOutput());
	w.origin=audioNow;
	stream.start();
	stream.scheduleLink(0,w,readTime);
	stream.scheduleHardwareClock(50);
	stream.scheduleHardwareClock(50);
	for (unsigned i=0;i<2;++i) {
		CHECK(!stream.pop(msg,false,&wait) && wait==10000);
		audioNow+=wait;
		if (!i) CHECK(stream.pop(msg) && msg==0xfa000000);
		CHECK(stream.pop(msg) && msg==0xf8000000);
		unsigned frames=96;
		CHECK(stream.externalTick(24,24000,frames));
		stream.scheduleHardwareClock(50);
	}
	CHECK(!stream.pendingOutput());
	stream.stop();
	CHECK(stream.pop(msg) && msg==0xfc000000 && !stream.pop(msg));
}

void preroll()
{
	for (unsigned resolution : {12u,24u,48u}) {
		LinkClock clock;
		CHECK(receive(clock,alive(480000,0,0,true,1200000),0));
		lock(clock);
		clock.setResolution(resolution);
		CHECK(!clock.advance(host+1700000,false,true,4,true).prepare);
		const auto ready=clock.advance(host+1840000,false,true,4,true);
		CHECK(ready.prepare && !ready.start && !ready.pulses);
		MidiStream stream(false,true,1);
		stream.linkIn=true;
		stream.useLinkQueue(readTime);
		stream.start();
		stream.publishLink(ready.pulses,ready.window);
		// The driver requests a buffer 12 ms ahead. It already holds
		// 31 frames from the preceding packet. The bar falls at frame 480.
		audioNow=uint32_t(host+1898000);
		stream.beginLinkBuffer(host+1910000,31,48000);
		unsigned frames=1024,msg;
		CHECK(!stream.externalTick(24,48000,frames) && frames==449);
		CHECK(!stream.pop(msg));
		frames=575;
		CHECK(stream.externalTick(24,48000,frames));
		CHECK(stream.pop(msg) && msg==0xfa000000);
		CHECK(stream.pop(msg) && msg==0xf8000000 && !stream.pop(msg));
		const auto bar=clock.advance(host+1920000,true,true,4,true);
		CHECK(!bar.prepare && !bar.start && bar.pulses==1);
		stream.publishLink(bar.pulses,bar.window);
		// Publication of the same pulse at wall time cannot replay it.
		stream.beginLinkBuffer(host+1925000,0,48000);
		frames=64;
		CHECK(!stream.externalTick(24,48000,frames) && !stream.pop(msg));
	}
	LinkClock clock;
	CHECK(receive(clock,alive(480000,0,0,true,1200000),0));
	lock(clock);
	CHECK(clock.advance(host+1840000,false,true,4,true).prepare);
	CHECK(receive(clock,alive(480000,0,0,false,3900000,1860000),1860000));
	const auto cancelled=clock.advance(host+1880000,true,true,4,true);
	CHECK(cancelled.stop && !cancelled.pulses && !cancelled.window.period);
	CHECK(!clock.advance(host+1920000,false,true,4,true).start);
}

void desktopStall()
{
	LinkClock clock;
	CHECK(clock.create(125,host,measurement));
	clock.setResolution(48);
	MidiStream stream(false,false,0);
	stream.linkIn=true;
	stream.useLinkQueue(readTime);
	stream.start();
	// No display polls for more than two beats. The mixer must play
	// every pulse once, even when the first update confirms >96 pulses.
	int64_t now=host;
	for (unsigned i=0;i<200;++i) {
		if (i==144) CHECK(clock.setTempo(100,now,measurement));
		if (!i || i>=110) {
			const auto step=clock.advance(now,true,false,4,true);
			CHECK(step.pulses==(i==110 ? 110u : 1u));
			CHECK(step.window.reset==(i==0));
			stream.publishLink(step.pulses,step.window);
		}
		stream.beginLinkBuffer(now,0,48000);
		unsigned frames=1024;
		CHECK(stream.externalTick(24,48000,frames));
		CHECK(frames==(i<144 ? 480u : 600u));
		now+=i<144 ? 10000 : 12500;
	}

	LinkClock follower;
	CHECK(receive(follower,alive(480000,0,0,true,1200000),0));
	lock(follower);
	follower.setResolution(48);
	// A 45 ms late poll must still account for the original bar boundary.
	const auto late=follower.advance(host+1965000,false,true,4,true);
	CHECK(late.start && late.pulses==5);
	CHECK(late.window.end==(2121000-1965000)*48);
	CHECK(follower.advance(host+2121001,true,true,4,true).stop);
}

void audioDeadlines()
{
	LinkClock clock;
	const int64_t origin=(1LL<<32)-30000;
	CHECK(clock.create(137,origin,{0x7f000001,42001}));
	MidiStream stream(false,true,1);
	stream.linkIn=true;
	stream.start();
	auto poll=[&](int t) {
		auto step=clock.advance(origin+t,true,true);
		stream.scheduleLink(step.pulses,step.window,readTime);
	};
	auto play=[&](int t) {
		audioNow=uint32_t(origin+t);
		if (!stream.due(false)) return false;
		stream.tick();
		CHECK(!stream.due(false));
		return true;
	};
	const int period=(60000000+137/2)/137;
	poll(0);
	CHECK(play(0));
	for (int i=1;i<=6;++i) {
		const int deadline=(period*i+23)/24;
		CHECK(!play(deadline-1));
		CHECK(play(deadline));
		// Interrupt ran while a poll using an older timestamp was in flight.
		if (i==2) poll(deadline-1);
	}
	CHECK(!play(170000)); // suspended UI exceeds projection horizon
	poll(170000);
	for (int i=7;i<=9;++i) {
		CHECK(stream.due(false));
		stream.tick();
	}
	CHECK(!stream.due(false));
	CHECK(play((period*10+23)/24));
	stream.finishLinkClock(1);
	stream.stop();
	unsigned msg;
	CHECK(stream.pop(msg) && msg==0xfa000000);
	for (int i=0;i<11;++i) CHECK(stream.pop(msg) && msg==0xf8000000);
	CHECK(stream.pop(msg) && msg==0xfc000000 && !stream.pop(msg));
	stream.start();
	CHECK(!stream.due(false));
}

void desktopClock()
{
	LinkClock clock;
	CHECK(clock.create(125,host,{0x7f000001,42001}));
	MidiStream stream(false,true,2);
	stream.useLinkQueue(readTime);
	stream.linkIn=true;
	stream.start();
	auto poll=[&](int t) {
		const auto step=clock.advance(host+t,true,true);
		stream.publishLink(step.pulses,step.window);
	};
	// Several UI polls before one audio callback must retain all pulses.
	poll(0);
	poll(20000);
	poll(41000);
	audioNow=uint32_t(host+41000);
	CHECK(stream.pendingPulses());
	for (int i=0;i<3;++i) {
		CHECK(stream.due(false));
		stream.tick();
	}
	CHECK(!stream.due(false));
	audioNow=uint32_t(host+60000);
	CHECK(stream.due(false));
	stream.tick();
	poll(61000);
	CHECK(!stream.due(false));
	poll(81000);
	stream.finishLinkClock(0);
	stream.stop();
	unsigned msg;
	CHECK(stream.pop(msg) && msg==0xfa000000);
	for (int i=0;i<3;++i) CHECK(stream.pop(msg) && msg==0xf8000000);
	CHECK(stream.pop(msg) && msg==0xfc000000 && !stream.pop(msg));
	stream.start();
	CHECK(!stream.pendingPulses() && !stream.due(false));
}

void scheduledStop()
{
	LinkClock clock;
	CHECK(receive(clock,alive(),0));
	lock(clock);
	MidiStream stream(false,false,0);
	stream.linkIn=true;
	stream.start();
	CHECK(receive(clock,alive(480000,0,0,false,3000000,1300000),1340000));
	auto step=clock.advance(host+1340000,true,true);
	stream.scheduleLink(step.pulses,step.window,readTime);
	audioNow=uint32_t(host+1440000);
	CHECK(!stream.due(false)); // local play quantizes to the stop beat
	CHECK(clock.advance(host+1440000,true,true).stop);
}

void sendTransport()
{
	LinkClock clock;
	LinkClock::Reply reply;
	const LinkClock::Endpoint local={0x7f000001,42001};
	CHECK(receive(clock,alive(480000,0,0,false,0,0),0));
	CHECK(!clock.setTransport(true,host,local));
	lock(clock);
	// A click on beat 1.125 schedules both players on beat 2.
	CHECK(clock.setTransport(true,host+540000,local));
	CHECK(clock.announcement(host+540000,reply));
	auto expected=alive(480000,0,0,true,2000000,540000);
	expected[8]=2;
	CHECK(reply.size==expected.size());
	memcpy(expected.data()+12,reply.bytes+12,8);
	expected[expected.size()-2]=local.port>>8;
	expected.back()=uint8_t(local.port);
	CHECK(!memcmp(expected.data(),reply.bytes,reply.size));
	CHECK(!clock.advance(host+959999,true,true).pulses);
	auto step=clock.advance(host+960000,true,true);
	CHECK(!step.start && step.pulses==1);
	// A peer repeats our event in its announcements. No transport loop.
	CHECK(receive(clock,alive(480000,0,0,true,2000000,540000),965000));
	step=clock.advance(host+980000,true,true);
	CHECK(!step.start && !step.stop && step.pulses==1);
	// Beat 2.25 excludes tick 54. Ticks 50..53 are still due, and
	// the audio callback has not yet consumed tick 49.
	const unsigned due=clock.pulsesBeforeStop(host+1080000);
	CHECK(due==4);
	MidiStream stream(false,true,2);
	stream.linkIn=true;
	stream.start();
	stream.pulse();
	CHECK(stream.due(false));
	stream.tick();
	stream.pulse();
	stream.finishLinkClock(due);
	CHECK(!stream.pendingPulses());
	stream.stop();
	unsigned message;
	CHECK(stream.pop(message) && message==0xfa000000);
	for (int i=0;i<3;++i) CHECK(stream.pop(message) && message==0xf8000000);
	CHECK(stream.pop(message) && message==0xfc000000 && !stream.pop(message));
	CHECK(clock.setTransport(false,host+1080000,local));
	CHECK(clock.announcement(host+1080000,reply));
	auto stop=alive(480000,0,0,false,2250000,1080000);
	CHECK(!memcmp(stop.data()+20,reply.bytes+20,stop.size()-20-14));
	CHECK(receive(clock,alive(480000,0,0,true,2000000,540000),1090000));
	CHECK(!clock.advance(host+1100000,false,true).start);
	// Stop can also cancel a pending downbeat in the same service frame.
	CHECK(clock.setTransport(true,host+1200000,local));
	CHECK(clock.pulsesBeforeStop(host+1200000)==0);
	stream.start();
	stream.finishLinkClock(0);
	stream.stop();
	CHECK(!stream.pop(message));
	CHECK(clock.setTransport(false,host+1200000,local));
	CHECK(clock.announcement(host+1200000,reply));
	stop=alive(480000,0,0,false,2500000,1200001);
	CHECK(!memcmp(stop.data()+20,reply.bytes+20,stop.size()-20-14));
	CHECK(!clock.advance(host+1440000,false,true).start);
	// A later genuine remote request is still honoured.
	CHECK(receive(clock,alive(480000,0,0,true,4000000,1500000),1500000));
	step=clock.advance(host+1920000,false,true);
	CHECK(step.start && step.pulses==1);
	CHECK(!clock.setTransport(false,host+2200000,local));
}

void followerDiscovery()
{
	LinkClock clock;
	LinkClock::Reply reply;
	const LinkClock::Endpoint local={0x7f000001,42001};
	CHECK(receive(clock,alive(),0));
	clock.acknowledge(host,local);
	CHECK(!clock.announcement(host,reply));
	lock(clock);
	clock.acknowledge(host+150000,local);
	CHECK(clock.announcement(host+150000,reply));
	CHECK(reply.to.address==source.address && reply.to.port==source.port);
	// Acknowledge the peer's original timeline and start request unchanged.
	auto expected=alive();
	expected[8]=2;
	CHECK(reply.size==expected.size());
	CHECK(memcmp(reply.bytes+12,expected.data()+12,8)!=0);
	memcpy(expected.data()+12,reply.bytes+12,8);
	expected[expected.size()-2]=local.port>>8;
	expected.back()=uint8_t(local.port);
	CHECK(!memcmp(expected.data(),reply.bytes,reply.size));
	CHECK(clock.advance(host+1440000,false,true).start);
	CHECK(clock.announcement(host+1500000,reply,true) && reply.bytes[8]==3);
}

void tempoEdit()
{
	LinkClock clock;
	LinkClock::Reply reply;
	const LinkClock::Endpoint local={0x7f000001,42001};
	CHECK(receive(clock,alive(),0));
	CHECK(!clock.setTempo(100,host,local));
	lock(clock);
	CHECK(!clock.announcement(host+150000,reply));
	CHECK(!clock.setTempo(19,host+150000,local));
	CHECK(!clock.setTempo(1000,host+150000,local));
	CHECK(clock.advance(host+480000,true,false).pulses==1);
	// Change halfway between ticks 24 and 25. At 100 BPM the remaining
	// half tick takes 12.5 ms. Neither a retrigger nor a missed beat is OK.
	const int64_t change=host+490000;
	CHECK(clock.setTempo(100,change,local));
	CHECK(clock.announcement(change,reply));
	CHECK(reply.to.address==source.address && reply.to.port==source.port);
	auto expected=alive(600000,1020833,490000);
	expected[8]=2;
	CHECK(reply.size==expected.size());
	CHECK(memcmp(reply.bytes+12,expected.data()+12,8)!=0);
	memcpy(expected.data()+12,reply.bytes+12,8);
	expected[expected.size()-2]=local.port>>8;
	expected.back()=uint8_t(local.port);
	CHECK(!memcmp(expected.data(),reply.bytes,reply.size));
	CHECK(!clock.announcement(change+1000,reply));
	CHECK(receive(clock,alive(),500000));
	CHECK(clock.bpm()==100);
	CHECK(!clock.advance(change+12499,true,false).pulses);
	CHECK(clock.advance(change+12501,true,false).pulses==1);
	CHECK(clock.announcement(change+1000000,reply));
	CHECK(!memcmp(expected.data(),reply.bytes,reply.size));

	// An SDK peer can measure our clock with or without a previous offset.
	Bytes ping={'_','l','i','n','k','_','v',1,1};
	field(ping,"__ht",8); put(ping,987654);
	CHECK(!clock.pong(ping.data(),ping.size(),{0x7f000002,30000},host+1500000,reply));
	for (int i=0;i<2;++i) {
		CHECK(clock.pong(ping.data(),ping.size(),source,host+1500000,reply));
		Bytes answer={'_','l','i','n','k','_','v',1,2};
		field(answer,"sess",8); put(answer,321);
		field(answer,"__gt",8); put(answer,1500000);
		answer.insert(answer.end(),ping.begin()+9,ping.end());
		CHECK(reply.size==answer.size() && !memcmp(reply.bytes,answer.data(),answer.size()));
		if (!i) { field(ping,"_pgt",8); put(ping,1000); }
	}
	ping[25]='X';
	CHECK(!clock.pong(ping.data(),ping.size(),source,host+1500000,reply));
	CHECK(receive(clock,alive(500000,3000000,1677500),1700000));
	CHECK(clock.bpm()==120);
	CHECK(clock.announcement(host+1700000,reply,true));
	CHECK(reply.size==20 && reply.bytes[8]==3 && !memcmp(reply.bytes+12,expected.data()+12,8));
	CHECK(!clock.announcement(host+1800000,reply,true));
	CHECK(!clock.setTempo(135,host+2300000,local));
}

void election(int64_t startA,int64_t startB)
{
	const LinkClock::Endpoint a={0x7f000001,42001},b={0x7f000002,42002};
	LinkClock first,second,probeA,probeB;
	CHECK(!first.create(0,startA,a));
	CHECK(first.create(120,startA,a));
	CHECK(second.create(135,startB,b));
	const auto now=host+2000000;
	LinkClock::Reply left,right;
	CHECK(first.announcement(now,left) && second.announcement(now,right));
	CHECK(left.to.address==LinkClock::Group && left.to.port==20808 && left.bytes[8]==1);
	CHECK(!first.receive(left.bytes,left.size,a,now,&probeA));
	CHECK(first.receive(right.bytes,right.size,b,now,&probeA));
	CHECK(second.receive(left.bytes,left.size,a,now,&probeB));
	CHECK(first.peers()==0 && second.peers()==0);
	const bool preferA=startA==startB ? memcmp(left.bytes+12,right.bytes+12,8)<0 : startA<startB;
	for (int i=0;i<3;++i) {
		const auto t=now+i*60000;
		LinkClock::Endpoint destination;
		uint8_t ping[LinkClock::PingSize];
		CHECK(probeA.ping(t,destination,ping));
		CHECK(destination.address==b.address && destination.port==b.port);
		CHECK(!second.pong(ping,sizeof ping,{0x7f000003,42003},t+500,right));
		CHECK(second.pong(ping,sizeof ping,a,t+500,right));
		CHECK(probeA.receive(right.bytes,right.size,b,t+1000));
		CHECK(probeB.ping(t,destination,ping));
		CHECK(first.pong(ping,sizeof ping,b,t+500,left));
		CHECK(probeB.receive(left.bytes,left.size,a,t+1000));
		first.consider(probeA,t+1000);
		second.consider(probeB,t+1000);
	}
	CHECK(first.bpm()==(preferA?120:135) && second.bpm()==first.bpm());
	CHECK(first.announcement(now+1000000,left) && second.announcement(now+1000000,right));
	CHECK(first.receive(right.bytes,right.size,b,now+1000000,&probeA));
	CHECK(second.receive(left.bytes,left.size,a,now+1000000,&probeB));
	CHECK(first.peers()==1 && second.peers()==1);
	CHECK(second.setTempo(150,now+1100000,b));
	CHECK(second.announcement(now+1100000,right));
	CHECK(first.receive(right.bytes,right.size,b,now+1100000,&probeA));
	CHECK(first.bpm()==150);
	CHECK(first.setTransport(true,now+1200000,a));
	CHECK(first.announcement(now+1200000,left));
	CHECK(second.receive(left.bytes,left.size,a,now+1200000,&probeB));
	bool playing=false;
	for (int i=0;i<60;++i) {
		const auto t=now+1200000+i*10000;
		const auto local=first.advance(t,true,true);
		const auto remote=second.advance(t,playing,true);
		if (remote.start) playing=true;
		CHECK(local.pulses==remote.pulses && !remote.stop && !local.stop);
	}
	CHECK(playing);
	CHECK(second.announcement(now+1800000,right,true));
	CHECK(first.receive(right.bytes,right.size,b,now+1800000,&probeA));
	unsigned ticks=0;
	for (int i=0;i<40;++i) {
		auto step=first.advance(now+1800000+i*10000,true,true);
		CHECK(!step.stop);
		ticks+=step.pulses;
	}
	CHECK(ticks==24 && !first.peers() && first.bpm()==150);
	CHECK(!first.advance(now+9000000,true,true).stop && first.bpm()==150);
}

void sessionExpiry()
{
	LinkClock clock;
	const LinkClock::Endpoint local={0x7f000001,42001};
	CHECK(clock.create(125,host,local));
	LinkClock::Reply state;
	CHECK(clock.announcement(host,state));
	// Eight different nodes on one machine. Expire half of them early
	// and verify that loss of the remaining peers leaves a working clock.
	const uint8_t id=state.bytes[19];
	for (int i=1;i<=9;++i) {
		state.bytes[19]=id+i;
		state.bytes[9]=i<=4 ? 1 : 3;
		CHECK(clock.receive(state.bytes,state.size,local,host)==(i<=8));
	}
	CHECK(clock.peers()==8);
	unsigned pulses=0;
	for (int i=0;i<200;++i) {
		auto step=clock.advance(host+i*20000,true,true);
		CHECK(!step.stop && !step.start);
		CHECK(clock.peers()==(i<50 ? 8u : i<150 ? 4u : 0u));
		pulses+=step.pulses;
	}
	CHECK(pulses==200 && clock.bpm()==125);
	CHECK(clock.announcement(host+4000000,state,true));
	CHECK(state.bytes[8]==3 && state.to.address==LinkClock::Group);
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
	arrangement();
	launchGrid();
	scaledTempo();
	delayedFrames();
	midiOutputDeadlines();
	preroll();
	desktopStall();
	audioDeadlines();
	desktopClock();
	scheduledStop();
	sendTransport();
	followerDiscovery();
	tempoEdit();
	election(host,host+1000000);
	election(host+1000000,host);
	election(host,host);
	sessionExpiry();
	localPlay();
	return 0;
}
