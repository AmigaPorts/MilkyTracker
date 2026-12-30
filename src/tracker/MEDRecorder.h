#ifndef TRACKER_MED_RECORDER_H
#define TRACKER_MED_RECORDER_H

#include "TrackerActions.h"
#include <algorithm>
#include <memory>
#include <new>

// Device callbacks never access a tracker sample. The UI thread drains
// signed mono PCM, at the requested rate, into a private take.
class MEDInput {
public:
	virtual ~MEDInput() {}
	virtual bool discard()=0;
	// Return zero while waiting, or -1 on device failure / lost audio.
	virtual int read(short *data,int capacity)=0;
	static std::unique_ptr<MEDInput> open(unsigned rate);
};

class MEDRecorder {
public:
	enum Mode { Idle, Resize, Monitor, Armed, Recording };
	enum Event { Left, Right, Escape, Clear, Retain };
	enum { Columns=640, MaxLength=131072 };
	using Action=TrackerActions::Action;
	static Action control(Mode mode,Event event)
	{
		using namespace TrackerActions;
		if (mode==Idle) return None;
		if (event==Escape) return PCMCancel;
		if (mode==Resize) {
			if (event==Clear) return PCMBlank;
			if (event==Retain) return PCMRetain;
			return event==Right ? PCMCancel : None;
		}
		if (event!=Left && event!=Right) return None;
		if (mode==Monitor) return PCMCancel;
		if (mode==Armed) return event==Left ? PCMStartTake : PCMCancel;
		return event==Right ? PCMFinish : None;
	}
	// V4 hunk 18+$11d2 clocks a duplicated pair of bytes at PITCH/2.
	static unsigned rate(int pitch)
	{
		const unsigned period=unsigned(pitch)&~1u;
		return period ? (3546895u+period/2)/period : 0;
	}
private:
	std::unique_ptr<MEDInput> device;
	std::unique_ptr<short[]> take;
	Mode state=Idle;
	const int width;
	int size=0,used=0,column=0;
	unsigned last=0;
	unsigned char trace[Columns];
public:
	explicit MEDRecorder(int columns=Columns):width(columns>0 && columns<=Columns ? columns : Columns) {}
	Mode mode() const { return state; }
	bool live() const { return device!=nullptr; }
	int length() const { return size; }
	int recorded() const { return used; }
	std::unique_ptr<short[]> finish()
	{
		auto result=std::move(take);
		close();
		return result;
	}
	const unsigned char *levels() const { return trace; }
	const char *prompt() const
	{
		switch (state) {
		case Resize: return "C clear, R retain, Esc cancel";
		case Monitor: return "Click mouse button to stop.";
		case Armed: return "LMB = start, RMB = cancel.";
		case Recording: return "RMB stop, Esc discard";
		default: return nullptr;
		}
	}
	void close()
	{
		device.reset();
		take.reset();
		state=Idle;
		size=used=column=0;
	}
	void resize(int n) { close(); state=Resize; size=n; }
	bool open(std::unique_ptr<MEDInput> source,int n,unsigned now)
	{
		close();
		if (!source || n<0 || n>MaxLength) return false;
		if (n) {
			take.reset(new(std::nothrow) short[n]);
			if (!take) return false;
		}
		device=std::move(source);
		state=n ? Armed : Monitor;
		size=n;
		last=now;
		std::fill_n(trace,Columns,32);
		return true;
	}
	bool trigger(unsigned now)
	{
		if (state!=Armed || !device->discard()) { close(); return false; }
		last=now;
		state=Recording;
		return true;
	}
	// A bounded drain lets slow displays catch up without blocking input.
	Action poll(unsigned now,bool *updated=nullptr)
	{
		using namespace TrackerActions;
		if (updated) *updated=false;
		if (!device) return None;
		if (state==Recording && used==size) return PCMFinish;
		short block[1024];
		for (int pass=0;pass<8;++pass) {
			const int n=device->read(block,1024);
			if (n<0 || n>1024 || (!n && now-last>3000)) return PCMInputError;
			if (!n) break;
			if (updated) *updated=true;
			last=now;
			for (int i=0;i<n;++i) {
				trace[column]=static_cast<unsigned char>((int(block[i])+32768)>>10);
				if (++column==width) column=0;
				if (state==Recording) {
					take[used++]=block[i];
					if (used==size) return PCMFinish;
				}
			}
		}
		return None;
	}
};
#endif
