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
#ifdef AMIGA_ARCH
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

LinkClock::Endpoint localEndpoint(int measurement,LinkClock::Endpoint peer)
{
	// The measurement socket is bound to a wildcard. Ask the stack which
	// address it routes to this peer without connecting the listening socket.
	sockaddr_in local={};
	socklen_t length=sizeof local;
	if (getsockname(measurement,reinterpret_cast<sockaddr *>(&local),&length)<0) return {};
	const uint16_t port=ntohs(local.sin_port);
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

const char *LinkReceiver::setTempo(unsigned bpm,int64_t now)
{
	if (bpm<20 || bpm>999) return "Link tempo must be 20 to 999 BPM.";
	return publish(Change::Tempo,bpm,now);
}

const char *LinkReceiver::setTransport(bool play,int64_t now)
{
	return publish(play ? Change::Start : Change::Stop,0,now);
}

const char *LinkReceiver::publish(Change change,unsigned bpm,int64_t now)
{
	if (!clock.bpm()) return "Wait for a Link clock before sending.";
	const auto local=localEndpoint(measurement,clock.target());
	if (!local.address || !local.port) return "Cannot determine the local Link address.";
	auto update=clock;
	LinkClock::Reply reply;
	const bool accepted=change==Change::Tempo ? update.setTempo(bpm,now,local)
	                                         : update.setTransport(change==Change::Start,now,local);
	if (!accepted || !update.announcement(now,reply))
		return "Link timing changed. Try again after lock.";
	if (!sendReply(discovery,reply)) return "Could not send Link update.";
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
	// A forwarded discovery port is local to the emulator host. Native
	// discovery joins the ordinary Link multicast group on the default NIC.
	auto local=address(localPort ? 0x7f000001u : INADDR_ANY,
	                   localPort ? localPort : unsigned(LinkClock::DiscoveryPort));
	int reuse=1;
	if ((!localPort && setsockopt(discovery,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof reuse)<0) ||
	    bind(discovery,reinterpret_cast<sockaddr *>(&local),sizeof local)<0) {
		close();
		return "Could not bind the Link discovery port.";
	}
	if (!localPort) {
		ip_mreq membership={};
		membership.imr_multiaddr.s_addr=htonl(LinkClock::Group);
		membership.imr_interface.s_addr=htonl(interfaceAddress);
		if (setsockopt(discovery,IPPROTO_IP,IP_ADD_MEMBERSHIP,&membership,sizeof membership)<0) {
			close();
			return "Could not join Link multicast. Check the TCP/IP stack.";
		}
	}
	return nullptr;
}

void LinkReceiver::close()
{
	LinkClock::Reply bye;
	if (clock.announcement(0,bye,true)) sendReply(discovery,bye);
	releaseSocket(measurement);
	releaseSocket(discovery);
	measurement=discovery=-1;
	clock=LinkClock();
#ifdef AMIGA_ARCH
	if (SocketBase) { CloseLibrary(SocketBase); SocketBase=nullptr; }
#endif
}

LinkClock::Step LinkReceiver::service(int64_t now,bool playing,bool followTransport)
{
	if (!active()) return {};
	// Bound work per frame. An extra byte detects truncated datagrams.
	uint8_t packet[LinkClock::MaxPacket+1];
	LinkClock::Reply reply;
	for (int fd : {measurement,discovery}) {
		for (unsigned i=0;i<8;++i) {
			sockaddr_in from={};
			socklen_t length=sizeof from;
			int n=recvfrom(fd,packet,sizeof packet,0,reinterpret_cast<sockaddr *>(&from),&length);
			if (n<=0) break;
			const char *header=fd==discovery ? "_asdp_v\1" : "_link_v\1";
			if (n<8 || std::memcmp(packet,header,8)!=0) continue;
			LinkClock::Endpoint source={ntohl(from.sin_addr.s_addr),ntohs(from.sin_port)};
			if (fd==measurement && clock.pong(packet,n,source,now,reply))
				sendReply(fd,reply);
			else clock.receive(packet,n,source,now);
		}
	}
	auto step=clock.advance(now,playing,followTransport);
	if (clock.announcement(now,reply)) sendReply(discovery,reply);
	LinkClock::Endpoint peer;
	uint8_t ping[LinkClock::PingSize];
	if (clock.ping(now,peer,ping)) {
		auto to=address(peer.address,peer.port);
		sendto(measurement,ping,sizeof ping,0,reinterpret_cast<sockaddr *>(&to),sizeof to);
	}
	return step;
}
