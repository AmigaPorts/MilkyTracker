#include "SamplePool.h"
#include <new>
#if defined(__AMIGA__) && !defined(MILKY_AMIGA_PPC)
#include <exec/types.h>
extern APTR AllocSample(ULONG size);
extern void FreeSample(APTR mem);
mp_uint32 SamplePool::revision = 0;
#else
static void *AllocSample(mp_uint32 bytes) { return new(std::nothrow) mp_ubyte[bytes]; }
static void FreeSample(void *mem) { delete[] static_cast<mp_ubyte *>(mem); }
#endif

// Only a hardware target needs a bank. Offsets and PCM share one allocation.
// Samples are in native byte order, padded to DMA word boundaries.
struct SamplePool::Bank
{
	enum { MaxShift = 3 };
	mp_uint32 bytes, offset[MaxShift+1];
	unsigned first, last;
};

mp_ubyte *SamplePool::allocate(mp_uint32 bytes, mp_uint32 prefix)
{
	if (prefix > bytes || bytes > mp_uint32(-1)-sizeof(Entry)) return NULL;
	void *mem = AllocSample(sizeof(Entry)+bytes);
	if (!mem) return NULL;
	Entry *entry = new(mem) Entry();
	mp_ubyte *padded = reinterpret_cast<mp_ubyte *>(entry+1);
	entry->source = reinterpret_cast<mp_sbyte *>(padded+prefix);
	return padded;
}

void SamplePool::release(Entry *entry)
{
	if (!entry) return;
	#if defined(__AMIGA__) && !defined(MILKY_AMIGA_PPC)
	++revision;
#endif
	if (entry->bank) FreeSample(entry->bank);
	FreeSample(entry);
}

void SamplePool::prepare(Entry *entry, mp_uint32 frames, bool wide, Target target)
{
	if (!entry) return;
	// Paula needs a signed byte even at the original rate. AHI always
	// reads the original source, including on hybrid playback.
	const bool convert = target == Paula && wide;
	const bool outputWide = wide && !convert;
	Bank layout = {};
	layout.bytes = sizeof(Bank);
	layout.first = convert ? 0 : 1;
	if (target != Software && frames && frames <= 0x7fffffffu) {
		for (unsigned shift=layout.first; shift<=Bank::MaxShift; ++shift) {
			mp_uint32 count = frames >> shift;
			if (shift && count<2) break;
			if (count > ((mp_uint32(-1)-layout.bytes-1) >> outputWide)) break;
			layout.offset[shift] = layout.bytes;
			layout.bytes += ((count << outputWide)+1) & ~1u;
			layout.last = shift;
		}
	}
	Bank *&bank = entry->bank;
	if (bank && (!layout.offset[layout.first] || bank->bytes < layout.bytes)) {
		FreeSample(bank);
		bank = NULL;
	}
	if (!layout.offset[layout.first]) return;
	// On a low-memory machine keep the lowest scales that fit.
	while (!bank) {
		void *mem = AllocSample(layout.bytes);
		if (mem) bank = new(mem) Bank();
		else if (layout.last == layout.first) return;
		else layout.bytes = layout.offset[layout.last--];
	}
	*bank = layout;
	for (unsigned shift=bank->first; shift<=bank->last; ++shift) {
		mp_sbyte *out = reinterpret_cast<mp_sbyte *>(bank)+bank->offset[shift];
		const mp_uint32 step = 1u << shift, count = frames >> shift;
		for (mp_uint32 i=0; i<count; ++i) {
			// Average each group before decimation to reduce aliasing.
			mp_sint32 sum = 0;
			for (unsigned j=0; j<step; ++j)
				sum += wide ? reinterpret_cast<mp_sword *>(entry->source)[i*step+j]
				            : entry->source[i*step+j];
			if (outputWide) reinterpret_cast<mp_sword *>(out)[i] = sum >> shift;
			else out[i] = sum >> (shift + (convert ? 8 : 0));
		}
		if (!outputWide && (count & 1)) out[count]=0;
	}
}

const mp_sbyte *SamplePool::version(Handle entry, unsigned shift, bool convert)
{
	if (!shift && !convert) return pcm(entry);
	const Bank *bank = entry ? entry->bank : NULL;
	if (!bank || shift<bank->first || shift>bank->last || convert!=(bank->first==0)) return NULL;
	return reinterpret_cast<const mp_sbyte *>(bank)+bank->offset[shift];
}

unsigned SamplePool::scale(Handle entry, mp_sint32 period, mp_uint32 span)
{
	if (!entry || !entry->bank || period<=0) return 0;
	unsigned shift = 0;
	while (period < (124<<10) && shift<entry->bank->last && span>=4) {
		++shift;
		period *= 2;
		span >>= 1;
	}
	return shift;
}
