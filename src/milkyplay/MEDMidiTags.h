#ifndef MILKYPLAY_MED_MIDI_TAGS_H
#define MILKYPLAY_MED_MIDI_TAGS_H

// Private, optional MMD expansion tags. MTM0 and MTM1 use the low
// 29 bits so none of PTR, MUSTKNOW or MUSTWARN is set. Each bit
// selects MIDI-only playback without removing an instrument's PCM.
namespace MEDMidiTags {
enum { Offset=76, Low=0x0d544d30, High=0x0d544d31 };
}
#endif
