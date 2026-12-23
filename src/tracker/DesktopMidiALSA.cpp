#include "DesktopMidiPort.h"
#include <alsa/asoundlib.h>
#include <cerrno>

namespace {
snd_seq_t *seq=nullptr;
snd_midi_event_t *decoder=nullptr,*encoder=nullptr;
int port=-1;
DesktopMidiPort::Receive receiveBytes=nullptr;
}

const char *DesktopMidiPort::open(Receive receive)
{
	if (snd_seq_open(&seq,"default",SND_SEQ_OPEN_DUPLEX,SND_SEQ_NONBLOCK)<0)
		return "Cannot open the ALSA sequencer.";
	snd_seq_set_client_name(seq,"MilkyTracker");
	port=snd_seq_create_simple_port(seq,"MilkyTracker",
		SND_SEQ_PORT_CAP_READ|SND_SEQ_PORT_CAP_SUBS_READ|SND_SEQ_PORT_CAP_WRITE|SND_SEQ_PORT_CAP_SUBS_WRITE,
		SND_SEQ_PORT_TYPE_MIDI_GENERIC|SND_SEQ_PORT_TYPE_APPLICATION);
	if (port<0 || snd_midi_event_new(0,&decoder)<0 || snd_midi_event_new(65536,&encoder)<0) {
		close();
		return "Cannot create the MilkyTracker ALSA MIDI port.";
	}
	snd_midi_event_no_status(decoder,1);
	receiveBytes=receive;
	return nullptr;
}

void DesktopMidiPort::poll()
{
	for (int i=0;i<256;++i) {
		snd_seq_event_t *event=nullptr;
		const int result=snd_seq_event_input(seq,&event);
		if (result==-EAGAIN) return;
		if (result<0) { receiveBytes(nullptr,0); return; }
		if (event->type==SND_SEQ_EVENT_SYSEX)
			receiveBytes(static_cast<const unsigned char *>(event->data.ext.ptr),event->data.ext.len);
		else {
			unsigned char bytes[3];
			long n=snd_midi_event_decode(decoder,bytes,sizeof(bytes),event);
			if (n>0) receiveBytes(bytes,unsigned(n));
		}
		snd_seq_free_event(event);
	}
}

bool DesktopMidiPort::send(const unsigned char *data,unsigned length)
{
	snd_seq_event_t event;
	snd_seq_ev_clear(&event);
	snd_midi_event_reset_encode(encoder);
	if (snd_midi_event_encode(encoder,data,length,&event)!=long(length) ||
	    event.type==SND_SEQ_EVENT_NONE) return false;
	snd_seq_ev_set_direct(&event);
	snd_seq_ev_set_source(&event,port);
	snd_seq_ev_set_subs(&event);
	return snd_seq_event_output_direct(seq,&event)>=0;
}

void DesktopMidiPort::close()
{
	if (decoder) snd_midi_event_free(decoder);
	if (encoder) snd_midi_event_free(encoder);
	if (seq) snd_seq_close(seq);
	seq=nullptr;
	decoder=encoder=nullptr;
	receiveBytes=nullptr;
	port=-1;
}
