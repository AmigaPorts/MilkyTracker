#ifndef TRACKER_MED_SAMPLE_EDITOR_H
#define TRACKER_MED_SAMPLE_EDITOR_H

#include "TrackerActions.h"
#include "TrackerUI.h"

class ModuleEditor;
class PlayerController;
struct TXMSample;

// The UI never retains the sample's PCM buffer. The original waveform
// uses one signed byte per column and y=109 as its zero line.
struct MEDSampleView {
	enum { Width=640, Height=64 };
	int length,offset,span,start,end,loopStart,loopEnd;
	int gain,gainEnd,delay,decay,echoCount,depth,phase;
	int pitch,destination,picking;
	bool loop,editEnd,dots,freehand,undo,redo,clipboard,synth;
	unsigned char y[Width];

	static unsigned point(int x,int y) { return unsigned(x) | (unsigned(y)<<10); }
	static int stroke(unsigned first,unsigned last) { return int(first|(last<<16)); }
	static int position(int offset,int span,int x)
	{
		return offset+int(static_cast<long long>(span)*x/Width);
	}
	int column(int pos) const
	{
		if (pos<=offset) return 0;
		if (pos>=offset+span) return Width;
		return int((static_cast<long long>(pos-offset)*Width+span-1)/span);
	}
	void update(TrackerUIUpdates &ui) const;
	template<class Paint> void plot(Paint &p) const
	{
		if (!length) return;
		const int left=column(start),right=column(end+1);
		if (left<right) p.range(left,right);
		p.baseline();
		if (loop) {
			if (loopStart>=offset && loopStart<offset+span) {
				const int x=column(loopStart);
				p.marker(x<Width ? x : Width-1);
			}
			if (loopEnd>offset && loopEnd<=offset+span) p.marker(column(loopEnd)-1);
		}
		p.signal(y,dots);
		p.overview(int(static_cast<long long>(offset)*639/length),
		           int(static_cast<long long>(offset+span)*639/length));
	}
};

class MEDSampleEditor {
	using Action=TrackerActions::Action;
	const TXMSample *source=nullptr;
	int length=0,offset=0,span=0;
	int gain=200,gainEnd=200,delay=400,decay=0,echoCount=2,depth=16,phase=1;
	int pitch=428,destination=428,picking=0;
	bool editEnd=false,dots=false,freehand=false;
public:
	void reset() { source=nullptr; length=span=offset=picking=0; }
	void cancelPick() { picking=0; }
	bool pickingNote() const { return picking!=0; }
	void pickNote(int note);
	bool changesAudio(Action a) const;
	static bool number(const char *text,int &value);
	void refresh(ModuleEditor &doc,MEDSampleView &v);
	const char *command(ModuleEditor &doc,PlayerController &player,Action a,int value);
};
#endif
