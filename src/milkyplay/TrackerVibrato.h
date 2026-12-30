#ifndef MILKY_TRACKER_VIBRATO_H
#define MILKY_TRACKER_VIBRATO_H

// Magnitude of MilkyPlay's 64-step sine. The player supplies the sign
// and scales the depth according to its period resolution.
inline int trackerVibratoSine(unsigned phase)
{
	static const unsigned char wave[32]={
		0,24,49,74,97,120,141,161,
		180,197,212,224,235,244,250,253,
		255,253,250,244,235,224,212,197,
		180,161,141,120,97,74,49,24
	};
	return wave[phase&31];
}
#endif
