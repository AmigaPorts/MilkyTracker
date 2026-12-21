#ifndef MILKYTRACKER_MED_TRACK_MASK_H
#define MILKYTRACKER_MED_TRACK_MASK_H

#include <bitset>

// The v4 panel shows sixteen toggles at a time. MilkyTracker modules
// can have 256 channels. The same mask drives paste, chords and TRANS.
using MEDTrackMask=std::bitset<256>;

#endif
