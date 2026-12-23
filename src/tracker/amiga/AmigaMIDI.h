#ifndef MILKYTRACKER_AMIGA_MIDI_H
#define MILKYTRACKER_AMIGA_MIDI_H

class PlayerController;
class MidiStream;
class MEDMidiCapture;

// One CAMD node per application, separate queues per playing document.
// Ports are opt-in. The library is not needed for local playback.
class AmigaMIDI
{
public:
	~AmigaMIDI();
	const char *open(const char *input,const char *output,bool syncIn,unsigned divisor);
	static MidiStream *createStream();
	static const char *beginCapture(MEDMidiCapture &buffer);
	static void endCapture(MEDMidiCapture &buffer);
	static bool configure(PlayerController &player,bool input,unsigned divisor);
	static void closeStream(MidiStream *stream);
	typedef void (*NoteHandler)(void *context,int midiKey,int volume);
	static bool service(PlayerController &player,void *context,NoteHandler handler);
};
#endif
