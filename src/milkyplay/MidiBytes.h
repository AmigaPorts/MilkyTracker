#ifndef MILKYPLAY_MIDI_BYTES_H
#define MILKYPLAY_MIDI_BYTES_H

#include <vector>

// MIDI 1.0 byte streams can cross packet boundaries. Realtime messages
// interrupt any other message, including SysEx, without changing its state.
class MidiBytes
{
	unsigned char status=0,data[3]={};
	unsigned used=0;
	bool overflow=false;
	std::vector<unsigned char> exclusive;
public:
	static unsigned length(unsigned status)
	{
		if (status<0x80) return 0;
		if (status<0xf0) return (status&0xe0)==0xc0 ? 2 : 3;
		switch (status) {
		case 0xf0: case 0xf4: case 0xf5: case 0xf7: return 0;
		case 0xf1: case 0xf3: return 2;
		case 0xf2: return 3;
		default: return 1;
		}
	}
	void reset()
	{
		status=used=0;
		overflow=false;
		exclusive.clear();
	}
	template<class Handler>
	void feed(unsigned char byte,Handler deliver)
	{
		if (byte>=0xf8) {
			deliver(&byte,1);
			return;
		}
		if (byte==0xf7 && status==0xf0) {
			if (overflow) deliver(nullptr,0);
			else {
				exclusive.push_back(byte);
				deliver(exclusive.data(),unsigned(exclusive.size()));
			}
			reset();
			return;
		}
		if (byte>=0x80) {
			reset();
			status=byte;
			if (status==0xf0) {
				exclusive.push_back(byte);
				return;
			}
			if (!length(status)) { reset(); return; }
			data[used++]=status;
		} else if (status==0xf0) {
			if (exclusive.size()>=65535) overflow=true;
			else exclusive.push_back(byte);
			return;
		} else if (status) data[used++]=byte;
		else return;

		if (used==length(status)) {
			deliver(data,used);
			if (status>=0xf0) reset();
			else used=1;
		}
	}
};
#endif
