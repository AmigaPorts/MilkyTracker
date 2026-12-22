#ifndef MILKYPLAY_LINK_PULSE_WINDOW_H
#define MILKYPLAY_LINK_PULSE_WINDOW_H

#include <cstdint>

// A short projection of the measured Link timeline. Express the deadline
// in fractions of a microsecond, so adding a beat period advances one tick
// with no accumulated rounding error or division in the audio callback.
struct LinkPulseWindow
{
	enum { TicksPerBeat=24, HorizonUs=125000 };
	uint32_t origin,deadline,period,end;
	bool reset;
	uint32_t resolution=TicksPerBeat;
};

#endif
