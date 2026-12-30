#ifndef MILKYTRACKER_MED_CHORD_ENTRY_H
#define MILKYTRACKER_MED_CHORD_ENTRY_H

#include "MEDTrackMask.h"

// OctaMED v4 finishes a row on the first release. Only keys that wrote
// this chord participate. Later releases must not finish the next row.
class MEDChordEntry
{
public:
	enum { MidiBase=256, Sources=MidiBase+128 };

	int press(int source,int track)
	{
		if (unsigned(source)>=Sources) return track;
		// Hunk 6+$778 clears the track set at the first note of a
		// new chord. +$820 marks each track before moving the cursor.
		if (first<0) {
			first=track;
			tracks.reset();
		}
		// The guarded subscript avoids linking the exception machinery
		// of bitset::set(pos) into the 512 KiB build.
		if (unsigned(track)<tracks.size()) tracks[track]=true;
		keys[source]=true;
		return first;
	}

	int release(int source)
	{
		if (unsigned(source)>=Sources || !keys[source]) return -1;
		int track=first;
		keys.reset();
		first=-1;
		return track;
	}

	// Shift-Return can extend the same chord over several rows.
	const MEDTrackMask &heldTracks() const { return tracks; }

	void cancel()
	{
		tracks.reset();
		keys.reset();
		first=-1;
	}

private:
	MEDTrackMask tracks;
	std::bitset<Sources> keys;
	int first=-1;
};

#endif
