#include "AmigaMIDI.h"
#include "PlayerController.h"
#include "ModuleEditor.h"
#include "XModule.h"
#include "MidiStream.h"
#include "MEDMidiCapture.h"
#include <new>
#include <cstring>
#include <algorithm>
#include <vector>
#include <clib/alib_protos.h>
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

void drain(MidiStream &stream,PlayerController *player,bool allowDump)
{
	if (!sender) return;
	unsigned msg;
	while (stream.pop(msg,allowDump)) {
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
	if (!stream.pendingOutput() && stream.overflowed()) {
		if (stream.divisor) transmit(unsigned(MS_Stop)<<24);
		silence();
	}
}

// The Paula interrupt can enqueue events while the UI is painting. Wake
// a task above the UI's priority without doing any CAMD I/O in the ISR.
// The semaphore serializes consumers and protects stream lifetimes. The
// producer never acquires it. No task or signal is needed for input alone.
SignalSemaphore outputLock;
std::vector<MidiStream *> streams;
Task *outputTask=nullptr,*owner=nullptr;
LONG replyBit=-1;
ULONG outputMask=0;
std::atomic<bool> closing{false};

void wakeOutput()
{
	Signal(outputTask,outputMask);
}

void runOutput()
{
	const LONG bit=AllocSignal(-1);
	if (bit>=0) {
		outputMask=1UL<<bit;
		Signal(owner,1UL<<replyBit);
		for (;;) {
			Wait(outputMask);
			if (closing.load()) break;
			ObtainSemaphore(&outputLock);
			for (auto *stream:streams)
				if (stream->pendingOutput()) drain(*stream,nullptr,false);
			ReleaseSemaphore(&outputLock);
		}
		FreeSignal(bit);
	}
	// The parent can unload our code as soon as it receives this signal.
	// Keep it asleep until Exec has removed this task.
	Forbid();
	Signal(owner,1UL<<replyBit);
	RemTask(nullptr);
}

bool startOutput()
{
	InitSemaphore(&outputLock);
	owner=FindTask(nullptr);
	replyBit=AllocSignal(-1);
	if (replyBit<0) return false;
	closing.store(false);
	outputMask=0;
	outputTask=CreateTask("MilkyTracker MIDI",5,(APTR)runOutput,8192);
	if (outputTask) Wait(1UL<<replyBit);
	if (outputMask) return true;
	outputTask=nullptr;
	FreeSignal(replyBit);
	return false;
}

void stopOutput()
{
	if (!outputTask) return;
	closing.store(true);
	wakeOutput();
	Wait(1UL<<replyBit);
	outputTask=nullptr;
	FreeSignal(replyBit);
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
	if (sender && !startOutput()) return "Could not start the CAMD output task.";
	external=syncIn;
	clockDivisor=divisor;
	return NULL;
}

// Only the application task receives input and changes the modal editor.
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
	stopOutput();
	if (sender) { silence(); RemoveMidiLink(sender); sender=NULL; }
	if (receiver) { RemoveMidiLink(receiver); receiver=NULL; }
	if (node) { DeleteMidi(node); node=NULL; }
	if (CamdBase) { CloseLibrary(CamdBase); CamdBase=NULL; }
}

MidiStream *AmigaMIDI::createStream()
{
	if (!node) return nullptr;
	auto *stream=new MidiStream(external,sender!=nullptr,clockDivisor,wakeOutput);
	if (sender) {
		ObtainSemaphore(&outputLock);
		streams.push_back(stream);
		ReleaseSemaphore(&outputLock);
	}
	return stream;
}

void AmigaMIDI::closeStream(MidiStream *stream)
{
	if (!stream) return;
	stream->stop();
	if (stream->output) {
		ObtainSemaphore(&outputLock);
		streams.erase(std::remove(streams.begin(),streams.end(),stream),streams.end());
		drain(*stream,nullptr,true);
		ReleaseSemaphore(&outputLock);
	}
	delete stream;
}

bool AmigaMIDI::configure(PlayerController &player,bool input,unsigned divisor)
{
	auto *stream=player.midiStream();
	if (!stream || (input && (!receiver || stream->linkIn)) || (divisor && !sender) || divisor>24) return false;
	player.stop();
	if (sender) {
		ObtainSemaphore(&outputLock);
		drain(*stream,nullptr,true);
		ReleaseSemaphore(&outputLock);
	}
	stream->configure(input,divisor);
	external=input;
	clockDivisor=divisor;
	return true;
}

bool AmigaMIDI::service(PlayerController &player,void *context,NoteHandler handler)
{
	auto *stream=player.midiStream();
	if (!stream) return false;
	// A bank request holds the queue until its owning document is serviced.
	if (stream->output && stream->pendingOutput()) {
		ObtainSemaphore(&outputLock);
		drain(*stream,&player,true);
		ReleaseSemaphore(&outputLock);
	}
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
