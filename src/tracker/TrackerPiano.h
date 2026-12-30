// The small editor uses the same absolute piano notes in every toolkit.
// Key indices start at C-0. Pattern pitches start at 1.
#ifndef TRACKER_PIANO_H
#define TRACKER_PIANO_H

struct TrackerPiano
{
	enum {
		Octaves=8, Notes=12*Octaves, FirstOctave=4,
		KeyHeight=25, ScrollSpace=12, LargeHeight=3*KeyHeight+ScrollSpace,
		CompactHeight=KeyHeight+ScrollSpace, HeightChange=LargeHeight-CompactHeight,
		JamTop=107, InputTop=121, ExtendedTop=108, ToolbarTop=160, ToolbarBottom=224
	};
	static int xScale(bool large) { return large ? 6 : 3; }
	static int yScale(bool large) { return large ? 3 : 1; }

	// A gadget keyboard scrolls by octave so the sharps always stay
	// between their neighbours. Both sizes reach the full note range.
	int first=FirstOctave;
	bool large=false;
	int visible() const { return large ? 1 : 2; }
	void scroll(int octave)
	{
		first=octave<0 ? 0 : octave>Octaves-visible() ? Octaves-visible() : octave;
	}
	void resize(bool expanded) { large=expanded; scroll(first); }
	int pitch(int key) const
	{
		return key>=0 && key<12*visible() ? 12*first+key+1 : 0;
	}
	struct Key { int x,y,width,height; };
	Key keyBounds(int key,int width,int height) const
	{
		if (!pitch(key)) return {0,0,0,0};
		// Half white-key units, starting at the left edge of C.
		static const int positions[]={0,1,2,3,4,6,7,8,9,10,11,12};
		int pos=14*(key/12)+positions[key%12], scale=14*visible();
		bool sharp=pos&1;
		int left=width*pos/scale, right=width*(pos+2)/scale;
		int split=height/2;
		return {left,sharp?0:split,right-left,sharp?split:height-split};
	}
};
#endif
