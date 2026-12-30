#ifndef MILKYPLAY_SAMPLEPOOL_H
#define MILKYPLAY_SAMPLEPOOL_H

#include "MilkyPlayCommon.h"

// Each padded allocation owns one stable entry. Voices borrow it until the
// tracker stops them for editing. Copying PCM or undo data never copies a bank.
class SamplePool
{
public:
	enum Target { Software, Paula, Arne };
	struct Bank;
	struct Entry { mp_sbyte *source; Bank *bank; };
	typedef const Entry *Handle;

	static Entry *fromPadded(mp_ubyte *data) { return data ? reinterpret_cast<Entry *>(data)-1 : NULL; }
	static mp_ubyte *allocate(mp_uint32 bytes, mp_uint32 prefix);
	static void release(Entry *entry);
#if defined(__AMIGA__) && !defined(MILKY_AMIGA_PPC)
	// Invalidates borrowed DMA triggers if the editor frees a sample.
	static mp_uint32 revision;
#endif
	static void prepare(Entry *entry, mp_uint32 frames, bool wide, Target target);
	static const mp_sbyte *pcm(Handle entry) { return entry ? entry->source : NULL; }
	static const mp_sbyte *version(Handle entry, unsigned shift, bool convert);
	static unsigned scale(Handle entry, mp_sint32 period, mp_uint32 span);
};

#endif
