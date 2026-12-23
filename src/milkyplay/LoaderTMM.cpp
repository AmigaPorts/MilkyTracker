#include "Loaders.h"

const char* LoaderTMM::identifyModule(const mp_ubyte* buffer)
{
	// 4-chn TMM
	if(buffer[0] == 232)
		return "TM4";

	// Extended TMM
	if(!memcmp(buffer, "Magic:", 6))
		return "TMM";

	// Not magic
	return NULL;
}

mp_sint32 LoaderTMM::load(XMFileBase& f, XModule* module)
{
	const mp_ubyte sig=f.readByte();
	// Both loaders expect the module header. Relative seeks use unsigned
	// offsets, so -1 advances by UINT32_MAX on 64-bit stdio.
	f.seekWithBaseOffset(0);
	if (sig==232)
		return LoaderMOD().load(f,module);
	return LoaderXM().load(f,module);
}
