#ifndef TRACKER_MIDI_H
#define TRACKER_MIDI_H

#include "MEDMidiDump.h"

class MidiStream;
class PlayerController;

// One application output port. The backend serializes drain and close.
// Only the UI task can supply a player for a song-owned message bank.
namespace TrackerMIDI {
	using NoteHandler=void (*)(void *,int,int);
	void openOutput(MEDMidiDump::Message send,MEDMidiDump::SysEx sysEx);
	void closeOutput();
	// Returns the delay to the next scheduled clock, or zero to wait for input.
	unsigned drain(MidiStream &stream,PlayerController *player,bool allowDump);
	bool input(PlayerController &player,unsigned status,unsigned key,unsigned velocity,
	           void *context,NoteHandler handler);
}
#endif
