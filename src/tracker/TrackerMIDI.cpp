#include "TrackerMIDI.h"
#include "MidiStream.h"
#include "PlayerController.h"
#include "ModuleEditor.h"
#include "XModule.h"

namespace {
MEDMidiDump::Message sendMessage=nullptr;
MEDMidiDump::SysEx sysex=nullptr;
unsigned char sounding[16][16]={};
bool sustained[16]={},bent[16]={};

void transmit(unsigned msg)
{
	unsigned status=msg>>24,key=(msg>>16)&127;
	auto &bits=sounding[status&15][key/8];
	if ((status&240)==0x90 && (msg&0xff00)) bits|=1<<(key%8);
	else if ((status&240)==0x80u || (status&240)==0x90) bits&=~(1<<(key%8));
	if ((status&240)==0xb0u && key==64) sustained[status&15]=(msg&0x4000)!=0;
	if ((status&240)==0xe0u) bent[status&15]=(msg&0xffff00)!=0x4000;
	sendMessage(msg);
}

void silence(bool resetControllers=true)
{
	// Never send a blanket All Notes Off to unrelated MIDI clients.
	for (unsigned ch=0;ch<16;++ch) {
		for (unsigned k=0;k<128;++k)
			if (sounding[ch][k/8]&(1<<(k%8)))
				transmit(((0x80u+ch)<<24)|(k<<16));
		// If the queue filled, a reset may never have reached the device.
		// Reset only controllers we actually left active on the wire.
		if (resetControllers && sustained[ch]) transmit(((0xb0u+ch)<<24)|(64u<<16));
		if (resetControllers && bent[ch]) transmit(((0xe0u+ch)<<24)|(64u<<8));
	}
}

}

void TrackerMIDI::openOutput(MEDMidiDump::Message send,MEDMidiDump::SysEx sysEx)
{
	sendMessage=send;
	sysex=sysEx;
}

void TrackerMIDI::closeOutput()
{
	if (sendMessage) silence();
	sendMessage=nullptr;
	sysex=nullptr;
}

unsigned TrackerMIDI::drain(MidiStream &stream,PlayerController *player,bool allowDump)
{
	if (!sendMessage) return 0;
	unsigned msg,waitUs;
	bool handledDump=false;
	while (stream.pop(msg,allowDump,&waitUs)) {
		if ((msg>>24)==MidiStream::DumpRequest) {
			handledDump=true;
			// Closing or replacing a document drains pending output without
			// dereferencing an old bank or sending a different song's data.
			if (!player || !player->getModuleEditor()) continue;
			auto *module=player->getModuleEditor()->getModule();
			unsigned index=(msg>>16)&255;
			if (module && module->sendMEDDumps && index<module->medDumps.size())
				module->medDumps[index].sendMessages(transmit,sysex);
		} else if ((msg>>24)==MidiStream::EndDumps) silence();
		else if (msg) transmit(msg);
		else silence(false);
	}
	if (!stream.pendingOutput() && stream.overflowed()) {
		if (stream.divisor) transmit(0xfcu<<24);
		silence();
	}
	// A dump stops the worker at the head of the queue. Once the UI
	// has consumed it, arm the timer for the next clock, if any.
	if (handledDump && waitUs) stream.notifyOutput();
	return waitUs;
}

bool TrackerMIDI::input(PlayerController &player,unsigned status,unsigned key,unsigned velocity,
                        void *context,NoteHandler handler)
{
	const unsigned op=status&0xf0;
	if (op==0x90 || op==0x80) {
		if (key>=128 || velocity>=128) return false;
		auto *doc=player.getModuleEditor();
		const bool down=op==0x90 && velocity;
		if (doc && !doc->midiInput.acceptNote(doc->getCurrentInstrumentIndex(),(status&15)+1,key,down))
			return false;
		handler(context,key,down ? (velocity*255+63)/127 : 0);
		return true;
	}
	auto *stream=player.midiStream();
	if (!stream || !stream->clockIn) return false;
	switch (status) {
	case 0xf2:
		if (key<128 && velocity<128) player.midiPosition=int(key|(velocity<<7));
		return false;
	case 0xf8: stream->measureClock(PPGetTickCount()); stream->pulse(); return false;
	case 0xfa: player.startExternalSong(); return true;
	case 0xfb: player.continueExternalSong(); return true;
	case 0xfc: player.stopExternalSong(); return true;
	default: return false;
	}
}
