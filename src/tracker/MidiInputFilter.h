#ifndef TRACKER_MIDI_INPUT_FILTER_H
#define TRACKER_MIDI_INPUT_FILTER_H

// Input is a local monitor preference. MMD stores output only.
struct MidiInputFilter {
	unsigned char channel[255]={};
	unsigned char held[128]={};
	bool acceptNote(int instrument,unsigned source,unsigned key,bool down)
	{
		if (source<1 || source>16 || key>=128) return false;
		if (down) {
			if (instrument<0 || instrument>=255) return false;
			if (channel[instrument] && channel[instrument]!=source) return false;
			held[key]=source;
		} else {
			// Release the original key even if the user selected another slot.
			if (held[key]!=source) return false;
			held[key]=0;
		}
		return true;
	}
};

#endif
