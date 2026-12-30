#ifndef TRACKER_INSTRUMENT_ROTATION_H
#define TRACKER_INSTRUMENT_ROTATION_H

// One-based instrument numbers. Zero means no instrument. Keep the last
// audition available until the pattern editor has written the same note.
class InstrumentRotation
{
	int first=0, last=0, sounding=0;
public:
	bool choosing() const { return first && !last; }
	bool active() const { return last!=0; }
	int start() const { return first; }
	int end() const { return last; }
	bool contains(int instrument) const { return first && instrument>=first && instrument<=last; }
	const char *label() const { return choosing() ? "?" : "%"; }
	void reset() { first=last=sounding=0; }
	void toggle(int instrument)
	{
		if (first) reset();
		else if (instrument>0) first=instrument;
	}
	void select(int instrument)
	{
		if (!choosing() || instrument<=0 || instrument==first) { reset(); return; }
		if (instrument<first) { last=first; first=instrument; }
		else last=instrument;
	}
	void limit(int count)
	{
		if (first>count || last>count) reset();
	}
	int current(int selected) const { return selected>0 && sounding ? sounding : selected; }
	int next(int selected)
	{
		if (active() && selected>0)
			sounding=(sounding && sounding<last) ? sounding+1 : first;
		return current(selected);
	}
};

#endif
