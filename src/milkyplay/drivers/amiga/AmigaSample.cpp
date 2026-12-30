#include "SamplePool.h"
#include <proto/exec.h>
#include <exec/memory.h>

extern SamplePool::Target sampleTarget();

APTR AllocSample(ULONG size)
{
	return AllocVec(size,(sampleTarget()==SamplePool::Paula ? MEMF_CHIP : MEMF_PUBLIC) | MEMF_CLEAR);
}

void FreeSample(APTR mem)
{
	FreeVec(mem);
}
