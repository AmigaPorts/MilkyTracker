#include "AmigaMIDI.h"
#include "PlayerController.h"
#include "ModuleEditor.h"
#include "XModule.h"
#include "MidiStream.h"
#include "MEDMidiCapture.h"
#include <new>
#include <cstring>
#include <proto/exec.h>
#include <midi/camd.h>
#include <midi/mididefs.h>
#include <proto/camd.h>

struct Library *CamdBase=NULL;

namespace {
MidiNode *node=NULL;
MidiLink *receiver=NULL,*sender=NULL;
MEDMidiCapture *capture=nullptr;
ULONG previousQueue=0,previousFilter=0;
bool external=false;
unsigned clockDivisor=0;
unsigned char sounding[16][16]={};
bool sustained[16]={},bent[16]={};

MidiLink *linkTo(const char *cluster,LONG direction)
{
	TagItem tags[]={{MLINK_Location,(ULONG)cluster},{TAG_DONE,0}};
	return AddMidiLinkA(node,direction,tags);
}

void transmit(unsigned msg)
{
	unsigned status=msg>>24,key=(msg>>16)&127;
	auto &bits=sounding[status&15][key/8];
	if ((status&240)==MS_NoteOn && (msg&0xff00)) bits|=1<<(key%8);
	else if ((status&240)==MS_NoteOff || (status&240)==MS_NoteOn) bits&=~(1<<(key%8));
	if ((status&240)==MS_Ctrl && key==64) sustained[status&15]=(msg&0x4000)!=0;
	if ((status&240)==MS_PitchBend) bent[status&15]=(msg&0xffff00)!=0x4000;
	PutMidi(sender,msg);
}

void silence(bool resetControllers=true)
{
	// Never send a blanket All Notes Off to unrelated CAMD clients.
	for (unsigned ch=0;ch<16;++ch) {
		for (unsigned k=0;k<128;++k)
			if (sounding[ch][k/8]&(1<<(k%8)))
				transmit(((MS_NoteOff+ch)<<24)|(k<<16));
		// If the queue filled, a reset may never have reached CAMD.
		// Reset only controllers we actually left active on the wire.
		if (resetControllers && sustained[ch]) transmit(((MS_Ctrl+ch)<<24)|(64u<<16));
		if (resetControllers && bent[ch]) transmit(((MS_PitchBend+ch)<<24)|(64u<<8));
	}
}

void sysex(const unsigned char *data,unsigned)
{
	// CAMD's read-only input buffer predates const-correct prototypes.
	PutSysEx(sender,const_cast<UBYTE *>(data));
}

void drain(MidiStream &stream,PlayerController *player=nullptr)
{
	if (!sender) return;
	unsigned msg;
	while (stream.pop(msg)) {
		if ((msg>>24)==MidiStream::DumpRequest) {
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
	if (stream.overflowed()) {
		if (stream.divisor) transmit(unsigned(MS_Stop)<<24);
		silence();
	}
}
}

const char *AmigaMIDI::open(const char *input,const char *output,bool syncIn,unsigned divisor)
{
	if (syncIn && !input) return "SYNCIN requires MIDIIN.";
	if (divisor && !output) return "SYNCOUT requires MIDIOUT.";
	if (input && output && !std::strcmp(input,output)) return "Choose separate MIDIIN and MIDIOUT clusters.";
	if (!input && !output) return NULL;
	CamdBase=OpenLibrary("camd.library",37);
	if (!CamdBase) return "Could not open camd.library v37 or newer.";
	TagItem tags[]={{MIDI_Name,(ULONG)"MilkyTracker"},{MIDI_MsgQueue,256},{TAG_DONE,0}};
	node=CreateMidiA(tags);
	if (!node) return "Could not create the MilkyTracker CAMD node.";
	if (input && !(receiver=linkTo(input,MLTYPE_Receiver))) return "Could not connect MIDIIN.";
	if (output && !(sender=linkTo(output,MLTYPE_Sender))) return "Could not connect MIDIOUT.";
	external=syncIn;
	clockDivisor=divisor;
	return NULL;
}

// Only the application task services CAMD and changes the modal editor.
// Keep the extra SysEx queue allocated only while recording.
const char *AmigaMIDI::beginCapture(MEDMidiCapture &buffer)
{
	if (!receiver) return "Start MilkyTracker with MIDIIN or CAMD.";
	if (capture) return "MIDI capture already active.";
	previousQueue=node->mi_SysExQueueSize;
	previousFilter=node->mi_ErrFilter;
	TagItem tags[]={{MIDI_SysExSize,buffer.limit()+4},{MIDI_ErrFilter,CMEF_All},{TAG_DONE,0}};
	if (!SetMidiAttrsA(node,tags)) return "Cannot allocate CAMD capture queue.";
	capture=&buffer;
	return nullptr;
}

void AmigaMIDI::endCapture(MEDMidiCapture &buffer)
{
	if (capture!=&buffer) return;
	capture=nullptr;
	TagItem tags[]={{MIDI_SysExSize,previousQueue},{MIDI_ErrFilter,previousFilter},{TAG_DONE,0}};
	if (!SetMidiAttrsA(node,tags)) buffer.inputError();
}

AmigaMIDI::~AmigaMIDI()
{
	capture=nullptr;
	if (sender) { silence(); RemoveMidiLink(sender); sender=NULL; }
	if (receiver) { RemoveMidiLink(receiver); receiver=NULL; }
	if (node) { DeleteMidi(node); node=NULL; }
	if (CamdBase) { CloseLibrary(CamdBase); CamdBase=NULL; }
}

MidiStream *AmigaMIDI::createStream()
{
	return node ? new MidiStream(external,sender!=NULL,clockDivisor) : NULL;
}

void AmigaMIDI::closeStream(MidiStream *stream)
{
	if (!stream) return;
	stream->stop();
	drain(*stream);
	delete stream;
}

bool AmigaMIDI::configure(PlayerController &player,bool input,unsigned divisor)
{
	auto *stream=player.midiStream();
	if (!stream || (input && (!receiver || stream->linkIn)) || (divisor && !sender) || divisor>24) return false;
	player.stop();
	drain(*stream);
	stream->configure(input,divisor);
	external=input;
	clockDivisor=divisor;
	return true;
}

bool AmigaMIDI::service(PlayerController &player,void *context,NoteHandler handler)
{
	auto *stream=player.midiStream();
	if (!stream) return false;
	drain(*stream,&player);
	if (!receiver) return false;
	bool changed=false;
	MidiMsg msg;
	for (unsigned i=0;i<256 && GetMidi(node,&msg);++i) {
		const int op=msg.mm_Status&240;
		if (capture && msg.mm_Status<0xf8) {
			if (msg.mm_Status==0xf0) {
				// CAMD 40.5 QuerySysEx excludes the final F7 from the
				// reported count. Read up to the actual remaining capacity.
				capture->sysEx([](UBYTE *to,unsigned size) { return GetSysEx(node,to,size); });
			} else if (!capture->finished()) {
				capture->message(msg.mm_Data,MidiMsgLen(msg.mm_Status));
			}
			// A note held before Capture must still be released. Never
			// audition new notes or enter them into the pattern here.
			if (op!=MS_NoteOff && !(op==MS_NoteOn && !msg.mm_Data2)) continue;
		}
		if (op==MS_NoteOn || op==MS_NoteOff) {
			// Input maps also cover keys outside the normal preview octaves.
			if (msg.mm_Data1>=128) continue;
			handler(context,msg.mm_Data1,op==MS_NoteOff ? 0 : (msg.mm_Data2*255+63)/127);
			changed=true;
		} else if (stream->clockIn) {
			switch (msg.mm_Status) {
			case MS_Clock: stream->pulse(); break;
			case MS_Start: player.startExternalSong(); changed=true; break;
			case MS_Continue: player.continuePlaying(); changed=true; break;
			case MS_Stop: player.stop(); changed=true; break;
			}
		}
	}
	if (UBYTE errors=GetMidiErr(node)) {
		if (capture) {
			if (errors&CMEF_SysExTooBig) capture->overflow();
			else capture->inputError();
			// A full SysEx queue cannot lose a Note Off or transport event.
			errors&=~(CMEF_SysExTooBig|CMEF_SysExFull);
		}
		if (errors) {
			player.stop();
			changed=true;
		}
	}
	return changed;
}
