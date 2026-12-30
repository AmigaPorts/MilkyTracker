#ifndef TRACKER_DESKTOP_MIDI_PORT_H
#define TRACKER_DESKTOP_MIDI_PORT_H

namespace DesktopMidiPort {
	using Receive=void (*)(const unsigned char *,unsigned);
	const char *open(Receive receive);
	void poll();
	bool send(const unsigned char *data,unsigned length);
	void close();
}

#endif
