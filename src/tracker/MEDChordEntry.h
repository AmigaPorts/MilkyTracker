#ifndef MILKYTRACKER_MED_CHORD_ENTRY_H
#define MILKYTRACKER_MED_CHORD_ENTRY_H

#include <bitset>

// OctaMED v4 finishes a row on the first release. Only keys that wrote
// this chord participate. Later releases must not finish the next row.
class MEDChordEntry
{
public:
	enum { MidiBase=256, Sources=MidiBase+128 };

	int press(int source,int track)
	{
		if (unsigned(source)>=Sources) return track;
		if (first<0) first=track;
		keys[source]=true;
		return first;
	}

	int release(int source)
	{
		if (unsigned(source)>=Sources || !keys[source]) return -1;
		int track=first;
		cancel();
		return track;
	}

	void cancel()
	{
		keys.reset();
		first=-1;
	}

private:
	std::bitset<Sources> keys;
	int first=-1;
};

#endif
