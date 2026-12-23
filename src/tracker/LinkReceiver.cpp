#include "LinkReceiver.h"
#include <cstring>
#include <initializer_list>
#ifdef AMIGA_ARCH
#include <proto/exec.h>
#include <proto/bsdsocket.h>
#include <sys/ioctl.h>
struct Library *SocketBase=nullptr;
#else
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <unistd.h>
#endif

namespace {
void releaseSocket(int descriptor)
{
	if (descriptor<0) return;
#ifdef AMIGA_ARCH
	CloseSocket(descriptor);
#else
	::close(descriptor);
#endif
}

sockaddr_in address(uint32_t host,uint16_t port)
{
	sockaddr_in result={};
#if defined(AMIGA_ARCH) || defined(__APPLE__)
	result.sin_len=sizeof result;
#endif
	result.sin_family=AF_INET;
	result.sin_addr.s_addr=htonl(host);
	result.sin_port=htons(port);
	return result;
}

int openSocket()
{
	int fd=socket(AF_INET,SOCK_DGRAM,0);
	if (fd<0) return -1;
#ifdef AMIGA_ARCH
	LONG nonblocking=1;
	if (IoctlSocket(fd,FIONBIO,&nonblocking)<0)
#else
	int nonblocking=1;
	if (ioctl(fd,FIONBIO,&nonblocking)<0)
#endif
	{
		releaseSocket(fd);
		return -1;
	}
	return fd;
}

bool sendReply(int fd,const LinkClock::Reply &reply)
{
	auto to=address(reply.to.address,reply.to.port);
	return sendto(fd,reply.bytes,reply.size,0,reinterpret_cast<sockaddr *>(&to),sizeof to)==int(reply.size);
}

#if !defined(AMIGA_ARCH) && defined(SO_TIMESTAMP) && defined(SCM_TIMESTAMP)
// The UI can be a whole display frame late reading a pong. Include
// only time on the wire in the clock estimate. Keep wall time local
// to this conversion so a clock adjustment cannot move the timeline.
int receiveTimed(int fd,uint8_t *packet,size_t capacity,sockaddr_in &from,int64_t &arrival)
{
	iovec payload={packet,capacity};
	alignas(cmsghdr) unsigned char control[CMSG_SPACE(sizeof(timeval))];
	msghdr msg={};
	msg.msg_name=&from;
	msg.msg_namelen=sizeof from;
	msg.msg_iov=&payload;
	msg.msg_iovlen=1;
	msg.msg_control=control;
	msg.msg_controllen=sizeof control;
	const int n=recvmsg(fd,&msg,0);
	if (n<=0) return n;
	for (auto *c=CMSG_FIRSTHDR(&msg);c;c=CMSG_NXTHDR(&msg,c)) {
		if (c->cmsg_level!=SOL_SOCKET || c->cmsg_type!=SCM_TIMESTAMP ||
		    c->cmsg_len<CMSG_LEN(sizeof(timeval))) continue;
		timeval stamp,wall;
		std::memcpy(&stamp,CMSG_DATA(c),sizeof stamp);
		if (gettimeofday(&wall,nullptr)!=0) break;
		const int64_t age=(int64_t(wall.tv_sec)-stamp.tv_sec)*1000000+wall.tv_usec-stamp.tv_usec;
		if (age>=0 && age<=100000) arrival-=age;
		break;
	}
	return n;
}
#endif

LinkClock::Endpoint localEndpoint(int measurement,LinkClock::Endpoint peer)
{
	// The measurement socket is bound to a wildcard. Ask the stack which
	// address it routes to this peer without connecting the listening socket.
	sockaddr_in local={};
	socklen_t length=sizeof local;
	if (getsockname(measurement,reinterpret_cast<sockaddr *>(&local),&length)<0) return {};
	const uint16_t port=ntohs(local.sin_port);
	if (local.sin_addr.s_addr!=INADDR_ANY) return {ntohl(local.sin_addr.s_addr),port};
	auto remote=address(peer.address,peer.port);
	int route=openSocket();
	if (route<0) return {};
	const bool ok=connect(route,reinterpret_cast<sockaddr *>(&remote),sizeof remote)==0 &&
		getsockname(route,reinterpret_cast<sockaddr *>(&local),&length)==0;
	releaseSocket(route);
	if (!ok) return {};
	return {ntohl(local.sin_addr.s_addr),port};
}
}

const char *LinkReceiver::setPeriod(unsigned us,int64_t now)
{
	if (!LinkClock::validPeriod(us)) return "Link tempo must be 20 to 999 BPM.";
	return publish(Change::Tempo,us,now);
}

const char *LinkReceiver::setTransport(bool play,int64_t now)
{
	return publish(play ? Change::Start : Change::Stop,0,now);
}

const char *LinkReceiver::publish(Change change,unsigned us,int64_t now)
{
	if (!clock.bpm()) return "Wait for a Link clock before sending.";
	const auto local=clock.participating() ? clock.localEndpoint() : localEndpoint(measurement,clock.target());
	if (!local.address || !local.port) return "Cannot determine the local Link address.";
	auto update=clock;
	LinkClock::Reply reply;
	const bool accepted=change==Change::Tempo ? update.setPeriod(us,now,local)
	                                         : update.setTransport(change==Change::Start,now,local);
	if (!accepted || !update.announcement(now,reply))
		return "Link timing changed. Try again after lock.";
	if (!announce(reply)) return "Could not send Link update.";
	clock=update;
	return nullptr;
}

const char *LinkReceiver::open(unsigned localPort,uint32_t interfaceAddress)
{
	if (active()) return nullptr;
	if (localPort && (localPort<1024 || localPort>65535 || localPort==LinkClock::DiscoveryPort))
		return "Choose LINKPORT 1024 to 65535 except 20808.";
#ifdef AMIGA_ARCH
	SocketBase=OpenLibrary("bsdsocket.library",4);
	if (!SocketBase) return "Link requires bsdsocket.library v4 or newer.";
#endif
	discovery=openSocket();
	measurement=openSocket();
	if (discovery<0 || measurement<0) {
		close();
		return "Could not open nonblocking Link sockets.";
	}
	forwardingPort=localPort;
	network=localPort ? 0x7f000001u : interfaceAddress;
	auto timing=address(network,0);
	if (bind(measurement,reinterpret_cast<sockaddr *>(&timing),sizeof timing)<0) {
		close();
		return "Could not bind the Link clock socket.";
	}
	// A forwarded discovery port is local to the emulator host. Native
	// discovery joins the ordinary Link multicast group on the default NIC.
	auto local=address(localPort ? 0x7f000001u : INADDR_ANY,
	                   localPort ? localPort : unsigned(LinkClock::DiscoveryPort));
	int reuse=1;
#if !defined(AMIGA_ARCH) && defined(SO_TIMESTAMP) && defined(SCM_TIMESTAMP)
	// Older stacks can still use the poll time if timestamps are unavailable.
	setsockopt(measurement,SOL_SOCKET,SO_TIMESTAMP,&reuse,sizeof reuse);
#endif
	if ((!localPort && setsockopt(discovery,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof reuse)<0) ||
#ifdef __APPLE__
	    (!localPort && setsockopt(discovery,SOL_SOCKET,SO_REUSEPORT,&reuse,sizeof reuse)<0) ||
#endif
	    bind(discovery,reinterpret_cast<sockaddr *>(&local),sizeof local)<0) {
		close();
		return "Could not bind the Link discovery port.";
	}
	if (!localPort) {
		ip_mreq membership={};
		membership.imr_multiaddr.s_addr=htonl(LinkClock::Group);
		auto join=[&](uint32_t nic) {
			membership.imr_interface.s_addr=htonl(nic);
			return setsockopt(discovery,IPPROTO_IP,IP_ADD_MEMBERSHIP,&membership,sizeof membership)==0;
		};
#if defined(__linux__) && defined(IP_MULTICAST_ALL)
		// Avoid receiving traffic from unrelated interfaces just because
		// another program joined the group on them.
		const int all=0;
		setsockopt(discovery,IPPROTO_IP,IP_MULTICAST_ALL,&all,sizeof all);
#endif
		bool joined=join(interfaceAddress);
#ifndef AMIGA_ARCH
		// Link SDK peers enable local multicast delivery only on loopback.
		// Keep the default LAN membership as well, unless a specific
		// interface was requested. A disconnected laptop can still sync.
		if (!interfaceAddress && join(INADDR_LOOPBACK)) {
			if (!joined) network=INADDR_LOOPBACK;
			joined=true;
		}
#endif
		if (!joined) {
			close();
			return "Could not join Link multicast. Check the TCP/IP stack.";
		}
	}
	return nullptr;
}

bool LinkReceiver::announce(const LinkClock::Reply &reply)
{
	if (reply.to.address!=LinkClock::Group) return sendReply(discovery,reply);
	// Use a unicast source port so SDK discovery replies reach this node
	// even when several applications share port 20808.
	if (!forwardingPort) return sendReply(measurement,reply);
	auto forwarded=reply;
	forwarded.to={0x7f000001u,uint16_t(forwardingPort+1)};
	return sendReply(discovery,forwarded);
}

void LinkReceiver::leave()
{
	LinkClock::Reply bye;
	if (clock.announcement(0,bye,true)) announce(bye);
	clock=LinkClock();
	probe=LinkClock();
}

const char *LinkReceiver::create(unsigned us,int64_t now)
{
	if (!active()) return "Enable Link before creating a session.";
	if (!us) {
		if (participating()) leave();
		return nullptr;
	}
	if (participating()) return setPeriod(us,now);
	if (forwardingPort==65535 || forwardingPort+1==LinkClock::DiscoveryPort)
		return "Choose another LINKPORT for session creation.";
	if (!forwardingPort && network) {
		in_addr nic={};
		nic.s_addr=htonl(network);
		if (setsockopt(measurement,IPPROTO_IP,IP_MULTICAST_IF,&nic,sizeof nic)<0)
			return "Cannot select the Link multicast interface.";
	}
	const LinkClock::Endpoint route=forwardingPort ?
		LinkClock::Endpoint{network,uint16_t(forwardingPort+1)} :
		LinkClock::Endpoint{LinkClock::Group,LinkClock::DiscoveryPort};
	auto local=localEndpoint(measurement,route);
	if (!local.address || !local.port) return "Cannot determine the local Link address.";
	LinkClock session;
	if (!session.createPeriod(us,now,local)) return "Link tempo must be 20 to 999 BPM.";
	session.setResolution(resolution);
	LinkClock::Reply first;
	if (!session.announcement(now,first) || !announce(first))
		return "Could not announce Link session.";
	leave();
	clock=session;
	return nullptr;
}

#ifndef AMIGA_ARCH
LiveArrangement LinkReceiver::pollArrangement(int64_t now,bool enabled)
{
	if (!enabled) {
		releaseSocket(arrangementSocket);
		arrangementSocket=-1;
		expiry=0;
		return arrangement={};
	}
	if (arrangementSocket<0) {
		if (now<expiry) return {};
		auto local=address(INADDR_LOOPBACK,20809);
		arrangementSocket=openSocket();
		if (arrangementSocket<0 || bind(arrangementSocket,reinterpret_cast<sockaddr *>(&local),sizeof local)<0) {
			releaseSocket(arrangementSocket);
			arrangementSocket=-1;
			expiry=now+1000000;
			return {};
		}
	}
	for (int i=0;i<8;++i) {
		uint8_t packet[17];
		sockaddr_in from={};
		socklen_t length=sizeof from;
		const int n=recvfrom(arrangementSocket,packet,sizeof packet,0,reinterpret_cast<sockaddr *>(&from),&length);
		if (n<=0) break;
		if (ntohl(from.sin_addr.s_addr)==INADDR_LOOPBACK && arrangement.read(packet,n))
			expiry=now+1500000;
	}
	if (now>=expiry) arrangement={};
	return arrangement;
}
#endif

void LinkReceiver::close()
{
#ifndef AMIGA_ARCH
	pollArrangement(0,false);
#endif
	leave();
	releaseSocket(measurement);
	releaseSocket(discovery);
	measurement=discovery=-1;
#ifdef AMIGA_ARCH
	if (SocketBase) { CloseLibrary(SocketBase); SocketBase=nullptr; }
#endif
}

LinkClock::Step LinkReceiver::service(int64_t now,bool playing,bool followTransport,unsigned outputPeriod,unsigned quantum)
{
	if (!active()) return {};
	// Bound work per frame. An extra byte detects truncated datagrams.
	uint8_t packet[LinkClock::MaxPacket+1];
	LinkClock::Reply reply;
	const bool activeSession=clock.participating();
	LinkClock &measured=activeSession ? probe : clock;
	for (int fd : {measurement,discovery}) {
		for (unsigned i=0;i<8;++i) {
			sockaddr_in from={};
			socklen_t length=sizeof from;
			int64_t arrival=now;
			int n;
#if !defined(AMIGA_ARCH) && defined(SO_TIMESTAMP) && defined(SCM_TIMESTAMP)
			if (fd==measurement) n=receiveTimed(fd,packet,sizeof packet,from,arrival);
			else
#endif
				n=recvfrom(fd,packet,sizeof packet,0,reinterpret_cast<sockaddr *>(&from),&length);
			if (n<=0) break;
			if (n<9 || n>LinkClock::MaxPacket) continue;
			LinkClock::Endpoint source={ntohl(from.sin_addr.s_addr),ntohs(from.sin_port)};
			if (fd==measurement && !std::memcmp(packet,"_link_v\1",8)) {
				if (clock.pong(packet,n,source,now,reply)) sendReply(fd,reply);
				else if (measured.receive(packet,n,source,arrival) && activeSession)
					clock.consider(probe,now);
			} else if ((fd==discovery || activeSession) && !std::memcmp(packet,"_asdp_v\1",8))
				clock.receive(packet,n,source,now,activeSession ? &probe : nullptr);
		}
	}
	if (activeSession) probe.advance(now,false,false);
	clock.setResolution(resolution);
	// In Out mode the song is the tempo source, including tracker Fxx
	// commands. Publish on a change only, preserving the session phase.
	if (outputPeriod && clock.participating() && clock.sessionPeriod()!=outputPeriod &&
	    LinkClock::validPeriod(outputPeriod))
		setPeriod(outputPeriod,now);
#ifdef AMIGA_ARCH
	constexpr bool desktopAudio=false;
#else
	constexpr bool desktopAudio=true;
#endif
	auto step=clock.advance(now,playing,followTransport,quantum,desktopAudio);
#ifndef AMIGA_ARCH
	// Let the SDK count and measure this follower. Reply on the route
	// to the actual peer, preserving the incoming timeline and transport.
	if (!activeSession && !forwardingPort && clock.sessionPeriod() && !clock.localEndpoint().port)
		clock.acknowledge(now,localEndpoint(measurement,clock.target()));
#endif
	if (clock.announcement(now,reply)) announce(reply);
	LinkClock::Endpoint peer;
	uint8_t ping[LinkClock::PingSize];
	if (measured.ping(now,peer,ping)) {
		auto to=address(peer.address,peer.port);
		sendto(measurement,ping,sizeof ping,0,reinterpret_cast<sockaddr *>(&to),sizeof to);
	}
	return step;
}
