#ifndef TRACKER_PPUI_KEY_EVENT_H
#define TRACKER_PPUI_KEY_EVENT_H

#include "Event.h"

// Lock state travels with the physical event. Including it in the
// global Shift/Ctrl/Alt mask would disable ordinary typing shortcuts.
inline PPEvent ppKeyDown(pp_uint16 (&keys)[3],bool capsLock)
{
	return PPEvent(eKeyDown,keys,sizeof(keys),capsLock ? 1 : 0);
}

inline bool ppCapsLock(const PPEvent &event)
{
	return event.getID()==eKeyDown && (event.getMetaData()&1);
}

#endif
