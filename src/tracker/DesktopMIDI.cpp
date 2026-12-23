#include "DesktopMIDI.h"
#include "DesktopMidiPort.h"
#include "TrackerMIDI.h"
#include "MidiStream.h"
#include "MidiBytes.h"
#include "MEDMidiCapture.h"
#include "PlayerController.h"
#include <algorithm>
#include <atomic>
#include <mutex>
#include <thread>
#include <system_error>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <sys/select.h>
#ifdef __APPLE__
#include <CoreAudio/HostTime.h>
#else
#include <chrono>
#endif
#include <unistd.h>

namespace {
PlayerController *owner=nullptr;
MEDMidiCapture *capture=nullptr;
MidiBytes input;
std::mutex deviceLock;
std::thread worker;
std::atomic<bool> closing{false},ioError{false};
int signals[2]={-1,-1};

// CoreMIDI delivers packets on a callback thread. Publish whole packets
// without allocating or calling editor code on that thread.
enum { Capacity=131072 };
unsigned char incoming[Capacity];
std::atomic<unsigned> head{0},tail{0};
void receive(const unsigned char *data,unsigned length)
{
	const unsigned pos=head.load(std::memory_order_relaxed);
	if (!data || length>Capacity-(pos-tail.load(std::memory_order_acquire))) {
		ioError.store(true);
		return;
	}
	const unsigned first=std::min(length,unsigned(Capacity-pos%Capacity));
	std::memcpy(incoming+pos%Capacity,data,first);
	std::memcpy(incoming,data+first,length-first);
	head.store(pos+length,std::memory_order_release);
}

void sendBytes(const unsigned char *data,unsigned length)
{
	if (!DesktopMidiPort::send(data,length)) ioError.store(true);
}

void sendWord(unsigned msg)
{
	const unsigned char bytes[]={static_cast<unsigned char>(msg>>24),
		static_cast<unsigned char>(msg>>16),static_cast<unsigned char>(msg>>8)};
	sendBytes(bytes,MidiBytes::length(bytes[0]));
}

void wake()
{
	// Nonblocking. A full pipe already has a wakeup pending.
	const unsigned char byte=1;
	while (write(signals[1],&byte,1)<0 && errno==EINTR) {}
}

uint32_t outputMicros()
{
#ifdef __APPLE__
	// Same domain as AudioDeviceIOProc's output presentation time.
	return uint32_t(AudioConvertHostTimeToNanos(AudioGetCurrentHostTime())/1000);
#else
	using namespace std::chrono;
	return uint32_t(duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
#endif
}

int waitForOutput(int fd,unsigned waitUs)
{
	// poll rounds to milliseconds. Use a high-resolution timeout when
	// the wake pipe fits in an fd_set, including on macOS.
	if (waitUs && fd<FD_SETSIZE) {
		fd_set set;
		FD_ZERO(&set);
		FD_SET(fd,&set);
		timespec delay={};
		delay.tv_sec=waitUs/1000000;
		delay.tv_nsec=(waitUs%1000000)*1000;
		return pselect(fd+1,&set,nullptr,nullptr,&delay,nullptr);
	}
	pollfd input={fd,POLLIN,0};
	return ::poll(&input,1,waitUs ? int((waitUs+999)/1000) : -1);
}

void outputLoop(MidiStream *stream)
{
	unsigned waitUs=0;
	while (!closing.load()) {
		const int result=waitForOutput(signals[0],waitUs);
		if (result<0 && errno!=EINTR) {
			ioError.store(true);
			return;
		}
		if (result>0) {
			unsigned char tokens[128];
			if (read(signals[0],tokens,sizeof(tokens))<0 && errno!=EINTR) {
				ioError.store(true);
				return;
			}
		}
		std::lock_guard<std::mutex> guard(deviceLock);
		waitUs=TrackerMIDI::drain(*stream,nullptr,false);
	}
}

void closePort()
{
	if (signals[0]>=0) ::close(signals[0]);
	if (signals[1]>=0) ::close(signals[1]);
	signals[0]=signals[1]=-1;
	DesktopMidiPort::close();
}

bool deliver(const unsigned char *data,unsigned length)
{
	if (!length) {
		if (capture) capture->overflow();
		return false;
	}
	if (capture && data[0]<0xf8) {
		if (data[0]==0xf0) capture->sysEx([&](unsigned char *to,unsigned room) {
			if (length<=room) std::memcpy(to,data,length);
			return length;
		});
		else capture->message(data,length);
		// Still release notes held before the capture started.
		if ((data[0]&0xf0)!=0x80 && !((data[0]&0xf0)==0x90 && !data[2])) return false;
	}
	return true;
}
}

MidiStream *DesktopMIDI::createStream()
{
	return new MidiStream(false,false,0,wake,outputMicros);
}

void DesktopMIDI::detach(PlayerController &player)
{
	if (owner!=&player) return;
	auto *stream=player.midiStream();
	stream->stop();
	closing.store(true);
	wake();
	worker.join();
	TrackerMIDI::drain(*stream,nullptr,true);
	TrackerMIDI::closeOutput();
	stream->output=false;
	stream->configure(false,0);
	closePort();
	if (capture) capture->inputError();
	capture=nullptr;
	owner=nullptr;
}

const char *DesktopMIDI::configure(PlayerController &player,bool ports,bool sync,unsigned divisor)
{
	if (!ports && (sync || divisor)) return "Enable MIDI ports for clock sync.";
	if (sync && player.midiStream()->linkIn) return "Turn off Link first.";
	if (owner && owner!=&player) {
		owner->stop();
		detach(*owner);
	}
	player.stop();
	if (!ports) { detach(player); return nullptr; }
	auto *stream=player.midiStream();
	if (!owner) {
		head=tail=0;
		input.reset();
		ioError.store(false);
		if (const char *error=DesktopMidiPort::open(receive)) return error;
		if (pipe(signals)<0 || fcntl(signals[1],F_SETFL,O_NONBLOCK)<0) {
			closePort();
			return "Cannot create MIDI output signal.";
		}
		closing.store(false);
		try { worker=std::thread(outputLoop,stream); }
		catch (const std::system_error &) {
			closePort();
			return "Cannot start MIDI output thread.";
		}
		TrackerMIDI::openOutput(sendWord,sendBytes);
		owner=&player;
		stream->output=true;
	}
	stream->configure(sync,divisor);
	return nullptr;
}

void DesktopMIDI::service(PlayerController &player,void *context,TrackerMIDI::NoteHandler handler)
{
	if (!owner) return;
	if (owner!=&player) {
		owner->stop();
		detach(*owner);
		return;
	}
	{
		std::lock_guard<std::mutex> guard(deviceLock);
		DesktopMidiPort::poll();
		TrackerMIDI::drain(*player.midiStream(),&player,true);
	}
	const unsigned end=head.load(std::memory_order_acquire);
	unsigned pos=tail.load(std::memory_order_relaxed);
	if (ioError.exchange(false)) {
		std::fprintf(stderr,"MIDI port error. Stopping playback.\n");
		if (capture) capture->inputError();
		player.stop();
		input.reset();
		pos=end;
	}
	while (pos!=end) {
		input.feed(incoming[pos++%Capacity],[&](const unsigned char *data,unsigned length) {
			if (!deliver(data,length)) return;
			TrackerMIDI::input(player,data[0],length>1 ? data[1] : 0,length>2 ? data[2] : 0,
			                   context,handler);
		});
	}
	tail.store(pos,std::memory_order_release);
}

const char *DesktopMIDI::beginCapture(MEDMidiCapture &buffer)
{
	if (!owner) return "Enable ports in MIDI sync first.";
	if (capture) return "MIDI capture already active.";
	capture=&buffer;
	return nullptr;
}

void DesktopMIDI::endCapture(MEDMidiCapture &buffer)
{
	if (capture==&buffer) capture=nullptr;
}
