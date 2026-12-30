#ifndef MILKYTRACKER_MED_INPUT_MAP_H
#define MILKYTRACKER_MED_INPUT_MAP_H

#include <vector>

// An input map is a keyboard setting. It has its own file and is never
// included in a module or sent to a MIDI device.
class MEDInputMap
{
public:
	enum Function {
		Note, PlaySong, PlayBlock, ContinueSong, ContinueBlock, Stop,
		Up, Down, Left, Right, PreviousTrack, NextTrack, PreviousBlock,
		NextBlock, Edit, Space, Erase, Hold, PreviousInstrument, NextInstrument,
		Chord, FirstRow, LastRow
	};
	enum { Keys=128, RecordSize=10 };
	using Byte=unsigned char;
	struct Entry {
		Function function=Note;
		Byte data[4]={0,0,0,0};
		Byte keep[4]={0,63,255,255};

		// The v4 mask is per bit, including the two instrument digits.
		Byte merge(int field,Byte original) const
		{
			return (original&keep[field]) | (data[field]&~keep[field]);
		}
		bool identity(int key) const
		{
			return function==Note && !keep[0] && data[0]==key+1 &&
			       keep[1]==63 && keep[2]==255 && keep[3]==255;
		}
	};
	bool active=false;
	std::vector<Entry> keys;

	void create()
	{
		keys.resize(Keys);
		for (int i=0;i<Keys;++i) reset(i);
		active=true;
	}
	void reset(int key)
	{
		keys[key]=Entry();
		keys[key].data[0]=key+1;
	}
	const Entry *lookup(int key) const
	{
		if (!active || key<0 || key>=Keys || keys.size()!=Keys || keys[key].identity(key)) return nullptr;
		return &keys[key];
	}
	static const char *label(Function fn)
	{
		static const char *const names[]={
			"Note","Play song","Play block","Continue song","Continue block","Stop",
			"Cursor up","Cursor down","Cursor left","Cursor right","Previous track","Next track",
			"Previous block","Next block","Edit","Spacing","Erase","Hold","Previous inst",
			"Next instrument","Chord","First row","Last row"
		};
		return fn>=Note && fn<=LastRow ? names[fn] : "";
	}
};
#endif
