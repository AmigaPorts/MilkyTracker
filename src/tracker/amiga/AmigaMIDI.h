#ifndef MILKYTRACKER_AMIGA_MIDI_H
#define MILKYTRACKER_AMIGA_MIDI_H

class PlayerController;
class MidiStream;

// One CAMD node per application, separate queues per playing document.
// Ports are opt-in. The library is not needed for local playback.
class AmigaMIDI
{
public:
	~AmigaMIDI();
	const char *open(const char *input,const char *output,bool syncIn,unsigned divisor);
	static MidiStream *createStream();
	static bool configure(PlayerController &player,bool input,unsigned divisor);
	static void closeStream(MidiStream *stream);
	typedef void (*NoteHandler)(void *context,int note,int volume);
	static bool service(PlayerController &player,void *context,NoteHandler handler);
};
#endif
