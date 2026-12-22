#ifndef MILKYPLAY_MED_MIDI_DUMP_H
#define MILKYPLAY_MED_MIDI_DUMP_H

#include <vector>

// MMD stores a raw byte stream, not a single three-byte MIDI message.
// Keep the original data and extension (including the 20-byte name) even
// when a device-specific stream cannot be played through a MIDI port.
struct MEDMidiDump
{
	typedef unsigned char Byte;
	std::vector<Byte> data,extension;
	typedef void (*Message)(unsigned);
	typedef void (*SysEx)(const Byte *,unsigned);

	// Validate the whole stream before handing any part to a device.
	// In particular PutSysEx takes a pointer without a length.
	bool valid() const { return !data.empty() && decode(nullptr,nullptr); }
	bool sendMessages(Message message,SysEx sysex) const
	{
		return valid() && decode(message,sysex);
	}
private:
	bool decode(Message message,SysEx sysex) const
	{
		unsigned running=0,pos=0;
		while (pos<data.size()) {
			unsigned status=data[pos];
			if (status>=128) {
				++pos;
				if (status>=0xf8) {
					if (status==0xf9 || status==0xfd) return false;
					if (message) message(status<<24);
					continue;
				}
				running=status<0xf0 ? status : 0;
			} else if (running) status=running;
			else return false;

			if (status==0xf0) {
				unsigned start=pos-1;
				while (pos<data.size() && data[pos]<128) ++pos;
				if (pos==data.size() || pos==start+1 || data[pos]!=0xf7) return false;
				++pos;
				if (sysex) sysex(data.data()+start,pos-start);
				continue;
			}
			unsigned count=2;
			if (status>=0xf0) {
				switch (status) {
				case 0xf1: case 0xf3: count=1; break;
				case 0xf2: break;
				case 0xf6: count=0; break;
				default: return false;
				}
			} else if ((status&0xe0)==0xc0) count=1;
			unsigned word=status<<24;
			for (unsigned i=0;i<count;++i) {
				if (pos==data.size() || data[pos]>=128) return false;
				word|=unsigned(data[pos++])<<(16-8*i);
			}
			if (message) message(word);
		}
		return true;
	}
};
#endif
