#ifndef MILKYPLAY_MIDI_ROUTE_H
#define MILKYPLAY_MIDI_ROUTE_H

// MMD stores both channel and preset one-based. A zero preset leaves the
// receiving synth's current patch alone. PCM presence is independent.
struct MidiRoute
{
	unsigned char channel,preset,suppressOff;
};

#endif
