#ifndef TRACKER_DESKTOP_MIDI_H
#define TRACKER_DESKTOP_MIDI_H

#include "TrackerMIDI.h"

class PlayerController;
class MidiStream;
class MEDMidiCapture;

namespace DesktopMIDI {
	MidiStream *createStream();
	void detach(PlayerController &player);
	const char *configure(PlayerController &player,bool ports,bool input,unsigned divisor);
	void service(PlayerController &player,void *context,TrackerMIDI::NoteHandler handler);
	const char *beginCapture(MEDMidiCapture &buffer);
	void endCapture(MEDMidiCapture &buffer);
}
#endif
