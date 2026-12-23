#ifndef MILKYPLAY_MIDI_ROUTE_H
#define MILKYPLAY_MIDI_ROUTE_H

// MMD stores both channel and preset one-based. A zero preset leaves the
// receiving synth's current patch alone. PCM presence is independent.
struct MidiRoute
{
	unsigned char channel,preset,suppressOff;
	// Only MIDI-only instruments lack a sample volume. Zero means new slot.
	unsigned char volumePlusOne;
	// Keep an attached sample or synth available when routing only to MIDI.
	// Older songs with both a local instrument and a route are hybrids.
	bool midiOnly;
	bool externalOnly() const { return channel && channel<=16 && midiOnly; }
	unsigned volume() const { return volumePlusOne ? volumePlusOne-1 : 64; }
};

#endif
