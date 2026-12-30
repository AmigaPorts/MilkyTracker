#include "../DesktopMidiPort.h"
#include <CoreMIDI/CoreMIDI.h>
#include <algorithm>

namespace {
MIDIClientRef client=0;
MIDIEndpointRef source=0,destination=0;
DesktopMidiPort::Receive receiveBytes=nullptr;

void receiveList(const MIDIPacketList *list,void *,void *)
{
	const MIDIPacket *packet=&list->packet[0];
	for (UInt32 i=0;i<list->numPackets;++i) {
		if (packet->length) receiveBytes(packet->data,packet->length);
		packet=MIDIPacketNext(packet);
	}
}
}

const char *DesktopMidiPort::open(Receive receive)
{
	receiveBytes=receive;
	if (MIDIClientCreate(CFSTR("MilkyTracker sync"),nullptr,nullptr,&client)!=noErr ||
	    MIDIDestinationCreate(client,CFSTR("MilkyTracker In"),receiveList,nullptr,&destination)!=noErr ||
	    MIDISourceCreate(client,CFSTR("MilkyTracker Out"),&source)!=noErr) {
		close();
		return "Cannot create the MilkyTracker CoreMIDI ports.";
	}
	return nullptr;
}

void DesktopMidiPort::poll() {}

bool DesktopMidiPort::send(const unsigned char *data,unsigned length)
{
	while (length) {
		MIDIPacketList list;
		MIDIPacket *first=MIDIPacketListInit(&list);
		const unsigned n=std::min(length,unsigned(sizeof(first->data)));
		if (!MIDIPacketListAdd(&list,sizeof(list),first,0,n,data) ||
		    MIDIReceived(source,&list)!=noErr) return false;
		length-=n;
		data+=n;
	}
	return true;
}

void DesktopMidiPort::close()
{
	if (client) MIDIClientDispose(client);
	source=destination=client=0;
}
