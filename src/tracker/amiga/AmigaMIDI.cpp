#include "AmigaMIDI.h"
#include "TrackerMIDI.h"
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
#include <proto/timer.h>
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
MidiLink *linkTo(const char *cluster,LONG direction)
{
	TagItem tags[]={{MLINK_Location,(ULONG)cluster},{TAG_DONE,0}};
	return AddMidiLinkA(node,direction,tags);
}

void transmit(unsigned msg)
{
	PutMidi(sender,msg);
}

void sysex(const unsigned char *data,unsigned)
{
	// CAMD's read-only input buffer predates const-correct prototypes.
	PutSysEx(sender,const_cast<UBYTE *>(data));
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

uint32_t outputMicros()
{
	timeval now;
	GetSysTime(&now);
	return uint32_t(now.tv_secs)*1000000u+now.tv_micro;
}

void runOutput()
{
	const LONG bit=AllocSignal(-1);
	MsgPort *port=bit>=0 ? CreateMsgPort() : nullptr;
	auto *request=port ? CreateIORequest(port,sizeof(timerequest)) : nullptr;
	if (request && !OpenDevice(TIMERNAME,UNIT_MICROHZ,request,0)) {
		auto *timer=reinterpret_cast<timerequest *>(request);
		const ULONG timerMask=1UL<<port->mp_SigBit;
		outputMask=1UL<<bit;
		Signal(owner,1UL<<replyBit);
		unsigned waitUs=0;
		for (;;) {
			// Only the CAMD task waits. A transport change or another
			// stream can interrupt the timer without holding outputLock.
			if (waitUs) {
				timer->tr_node.io_Command=TR_ADDREQUEST;
				timer->tr_time.tv_secs=waitUs/1000000;
				timer->tr_time.tv_micro=waitUs%1000000;
				SendIO(request);
				Wait(outputMask|timerMask);
				if (!CheckIO(request)) AbortIO(request);
				WaitIO(request);
			} else Wait(outputMask);
			if (closing.load()) break;
			waitUs=0;
			ObtainSemaphore(&outputLock);
			for (auto *stream:streams) {
				if (!stream->pendingOutput()) continue;
				const unsigned next=TrackerMIDI::drain(*stream,nullptr,false);
				if (next && (!waitUs || next<waitUs)) waitUs=next;
			}
			ReleaseSemaphore(&outputLock);
		}
		CloseDevice(request);
	}
	if (request) DeleteIORequest(request);
	if (port) DeleteMsgPort(port);
	if (bit>=0) FreeSignal(bit);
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
	if (sender) TrackerMIDI::openOutput(transmit,sysex);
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
	if (sender) { TrackerMIDI::closeOutput(); RemoveMidiLink(sender); sender=NULL; }
	if (receiver) { RemoveMidiLink(receiver); receiver=NULL; }
	if (node) { DeleteMidi(node); node=NULL; }
	if (CamdBase) { CloseLibrary(CamdBase); CamdBase=NULL; }
}

MidiStream *AmigaMIDI::createStream()
{
	if (!node) return nullptr;
	auto *stream=new MidiStream(external,sender!=nullptr,clockDivisor,wakeOutput,outputMicros);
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
		TrackerMIDI::drain(*stream,nullptr,true);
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
		TrackerMIDI::drain(*stream,nullptr,true);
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
		TrackerMIDI::drain(*stream,&player,true);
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
		changed|=TrackerMIDI::input(player,msg.mm_Status,msg.mm_Data1,msg.mm_Data2,context,handler);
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
