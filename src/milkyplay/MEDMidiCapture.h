#ifndef MILKYPLAY_MED_MIDI_CAPTURE_H
#define MILKYPLAY_MED_MIDI_CAPTURE_H

#include "MEDMidiDump.h"
#include <algorithm>

// CAMD delivers complete events. Collect into a private, fixed-size copy so
// neither an incomplete packet nor an input error can damage the editor draft.
class MEDMidiCapture
{
	using Byte=MEDMidiDump::Byte;
	std::vector<Byte> buffer;
	unsigned used=0;
	bool automatic;
	const char *error=nullptr;
public:
	MEDMidiCapture(const std::vector<Byte> &original,bool autoTerminate)
		: buffer(original),automatic(autoTerminate) {}
	unsigned count() const { return used; }
	unsigned limit() const { return buffer.size(); }
	bool finished() const { return error || used==limit() || (automatic && used && buffer[used-1]==0xf7); }
	void inputError() { error="MIDI input error. Draft unchanged."; }
	void overflow() { error="Message too long. Increase Len and retry."; }

	void message(const Byte *bytes,unsigned length)
	{
		// The v4 recorder leaves real-time traffic to the clock handler.
		if (finished()) return;
		if (!length || !bytes) return inputError();
		if (bytes[0]>=0xf8) return;
		if (length>3 || bytes[0]<0x80 || bytes[0]==0xf0 || bytes[0]==0xf7) return inputError();
		for (unsigned i=1;i<length;++i) if (bytes[i]>=0x80) return inputError();
		if (length>limit()-used) { overflow(); return; }
		std::copy_n(bytes,length,buffer.begin()+used);
		used+=length;
	}

	template<class Reader>
	void sysEx(Reader read)
	{
		if (finished()) return;
		unsigned room=limit()-used;
		Byte *target=buffer.data()+used;
		unsigned length=read(target,room);
		if (length>room || (length==room && target[length-1]!=0xf7)) { overflow(); return; }
		if (length<3 || target[0]!=0xf0 || target[length-1]!=0xf7) return inputError();
		for (unsigned i=1;i+1<length;++i) if (target[i]>=0x80) return inputError();
		used+=length;
	}

	const char *finish(std::vector<Byte> &result)
	{
		if (error) return error;
		if (!used) return "No MIDI received. Draft unchanged.";
		if (automatic) buffer.resize(used);
		result.swap(buffer);
		return nullptr;
	}
};
#endif
