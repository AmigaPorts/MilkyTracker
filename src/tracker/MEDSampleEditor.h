#ifndef TRACKER_MED_SAMPLE_EDITOR_H
#define TRACKER_MED_SAMPLE_EDITOR_H

#include "TrackerActions.h"
#include "MEDPlayLayout.h"
#include "MEDRecorder.h"
#include "MEDSampleEffects.h"
#include <cstdio>

class ModuleEditor;
class PlayerController;
struct TXMSample;

// The classic and compact sample editors both use inclusive endpoints.
// Neither the editor nor the view needs to own the other's selection.
struct MEDSampleWindow {
	int &offset,&span;
	bool &dots,&freehand;

	bool navigate(TrackerActions::Action a,int value,int length,int columns,int &first,int &last)
	{
		using namespace TrackerActions;
		using MEDSampleTools::clamp;
		if (length<=0) return false;
		switch (a) {
		case PCMStart:
			first=clamp(value,0,length-1);
			if (last<first) last=first;
			break;
		case PCMEnd:
			last=clamp(value,0,length-1);
			if (first>last) first=last;
			break;
		case PCMRangeAll: first=offset; last=offset+span-1; break;
		case PCMShowRange:
			offset=first;
			span=last-first+1;
			last=first;
			freehand=false;
			break;
		case PCMShowAll: span=length; offset=0; freehand=false; break;
		case PCMZoomIn:
			if (span>1) { span/=2; offset=clamp(offset+span/2,0,length-span); }
			break;
		case PCMZoomOut:
			span=span>length/2 ? length : span*2;
			offset=clamp(offset-span/4,0,length-span);
			if (span>columns) freehand=false;
			break;
		case PCMDots: dots=!dots; break;
		case PCMFreehand:
			freehand=!freehand;
			if (freehand && span>columns) span=columns;
			break;
		default: return false;
		}
		return true;
	}
};

// The UI never retains the sample's PCM buffer. The original waveform
// uses one signed byte per column and y=109 as its zero line.
struct MEDSampleView {
	enum { Width=640, Height=64 };
	const char *notice;
	MEDRecorder::Mode mode;
	int length,offset,span,start,end,loopStart,loopEnd;
	int gain,gainEnd,delay,decay,echoCount,depth,phase,noiseLevel;
	int pitch,destination,picking;
	bool loop,editEnd,dots,freehand,undo,redo,clipboard,synth;
	unsigned char y[Width];

	// Compact and classic views use the same sample-to-column mapping.
	int columns=Width;
	int position(int x) const
	{
		return offset+int(static_cast<long long>(span)*x/columns);
	}
	int column(int pos) const
	{
		if (pos<=offset) return 0;
		if (pos>=offset+span) return columns;
		if (span==columns) return pos-offset;
		return int((static_cast<long long>(pos-offset)*columns+span-1)/span);
	}
	template<class Sample> void trace(Sample &s)
	{
		// floor(x * span / columns), without a multiply and divide for every
		// column on 68k. The v4 trace has positive amplitudes below zero.
		const int step=span/columns,rest=span%columns,shift=s.type&16 ? 10 : 2;
		int index=offset,error=0;
		for (int x=0;x<columns;++x) {
			y[x]=32+(s.getSampleValue(index)>>shift);
			index+=step;
			error+=rest;
			if (error>=columns) { ++index; error-=columns; }
		}
	}
	void updateFields(TrackerUIUpdates &ui) const
	{
		using namespace TrackerActions;
		auto field=[&](Action id,int value) {
			char text[16];
			std::snprintf(text,sizeof(text),"%d",value);
			ui.setLabel(id,text);
		};
		field(PCMStart,start);
		field(PCMEnd,end);
		field(PCMGain,gain);
		field(PCMGainEnd,gainEnd);
		field(PCMDelay,delay);
		field(PCMDecay,decay);
		field(PCMEchoCount,echoCount);
		field(PCMNoiseLevel,noiseLevel);
		field(PCMDepth,depth);
		field(PCMPhase,phase);
		ui.select(PCMDots,dots);
		ui.select(PCMFreehand,freehand);
		ui.select(PCMMonitor,mode==MEDRecorder::Monitor);
		ui.select(PCMRecord,mode==MEDRecorder::Armed || mode==MEDRecorder::Recording);
		ui.select(PCMLoop,loop);
		ui.select(PCMLoopStart,!editEnd);
		ui.select(PCMLoopEnd,editEnd);
	}
	const char *rangeError(TrackerActions::Action action) const;
	void update(TrackerUIUpdates &ui,bool tools=false) const;
	template<class Paint> void plot(Paint &p) const
	{
		if (mode>=MEDRecorder::Monitor) { p.signal(y,true); return; }
		if (!length) return;
		const int left=column(start),right=column(end+1);
		if (left<right) p.range(left,right);
		p.baseline();
		if (loop) {
			if (loopStart>=offset && loopStart<offset+span) {
				const int x=column(loopStart);
				p.marker(x<columns ? x : columns-1);
			}
			if (loopEnd>offset && loopEnd<=offset+span) p.marker(column(loopEnd)-1);
		}
		p.signal(y,dots || freehand);
		p.overview(int(static_cast<long long>(offset)*(columns-1)/length),
		           int(static_cast<long long>(offset+span)*(columns-1)/length));
	}
};

// Keep the preview independent of the live sample. A drag can reverse
// direction many times and still commits as a single undo operation.
class MEDSampleStroke {
	int anchor=0,previous=0,level=0;
public:
	MEDSampleView preview={};
	bool active=false;
	int first=0,last=0,left=0,right=0;

	bool begin(const MEDSampleView &v,int x,int y)
	{
		active=false;
		if (v.span<=0 || (v.freehand && v.span>v.columns) || x<0 || x>=v.columns || y<0 || y>=v.Height) return false;
		preview=v;
		active=true;
		first=last=anchor=previous=v.position(x);
		level=y;
		move(x,y);
		return true;
	}
	bool move(int x,int y)
	{
		if (!active) return false;
		auto &v=preview;
		x=x<0 ? 0 : x>=v.columns ? v.columns-1 : x;
		y=y<0 ? 0 : y>=v.Height ? v.Height-1 : y;
		const int pos=v.position(x);
		if (!v.freehand) {
			first=pos<anchor ? pos : anchor;
			last=pos>anchor ? pos : anchor;
			if (first==v.start && last==v.end) return false;
			v.start=first;
			v.end=last;
			left=0;
			right=v.columns;
			return true;
		}
		// Hunk 32+$24c2 writes all columns for the touched sample.
		// Fill skipped samples between pointer events on slower displays.
		const int a=pos<previous ? pos : previous,b=pos>previous ? pos : previous;
		left=v.column(a);
		right=v.column(b+1);
		if (a==b && v.y[left]==y) return false;
		if (a<first) first=a;
		if (b>last) last=b;
		int column=left;
		for (int i=a;i<=b;++i) {
			const int row=a==b ? y : level+(y-level)*(i-previous)/(pos-previous);
			const int end=v.span==v.columns ? column+1 : v.column(i+1);
			while (column<end) v.y[column++]=static_cast<unsigned char>(row);
		}
		previous=pos;
		level=y;
		return true;
	}
	bool finish(int x,int y)
	{
		if (!active) return false;
		move(x,y);
		active=false;
		return true;
	}
};

class MEDSampleEditor {
	using Action=TrackerActions::Action;
	const TXMSample *source=nullptr;
	const void *original=nullptr;
	const int columns;
	MEDRecorder recorder;
	const char *notice=nullptr;
	int length=0,offset=0,span=0;
	int gain=200,gainEnd=200,delay=400,decay=0,echoCount=2,depth=16,phase=1;
	int noiseLevel=20;
	int pitch=428,destination=428,picking=0;
	bool editEnd=false,dots=false,freehand=false;
public:
	explicit MEDSampleEditor(bool compact=false):columns(compact ? int(MEDSampleDialog::GraphWidth) : int(MEDSampleView::Width)),recorder(columns) {}
	void reset() { source=nullptr; length=span=offset=0; leave(); }
	void leave() { recorder.close(); picking=0; notice=nullptr; }
	MEDRecorder::Mode mode() const { return recorder.mode(); }
	bool live() const { return recorder.live(); }
	Action poll(unsigned now,bool *updated=nullptr) { return recorder.poll(now,updated); }
	void monitor(MEDSampleView &v) const;
	int pendingLength() const { return mode()==MEDRecorder::Resize ? recorder.length() : 0; }
	bool pickingNote() const { return picking!=0; }
	void pickNote(int note);
	static bool editsSample(Action a);
	bool changesAudio(Action a) const { return (a==TrackerActions::PCMGraph && freehand) || editsSample(a); }
	static bool number(const char *text,int &value)
	{
		if (!text || !*text) return false;
		value=0;
		while (*text) {
			if (*text<'0' || *text>'9' || value>999999) return false;
			value=value*10+(*text++-'0');
		}
		return true;
	}
	void refresh(ModuleEditor &doc,MEDSampleView &v,bool waveform=true);
	const char *command(ModuleEditor &doc,PlayerController &player,Action a,int value,
	                    const MEDSampleStroke *stroke=nullptr);
};

// All numeric fields are read together. A click on a command can arrive
// without a Return key in the last edited string gadget.
class MEDSampleToolEditor {
	using Action=TrackerActions::Action;
	MEDSampleEditor editor{true};
	MEDSampleView view={};
	bool wave=false;
	int lowerOctave;
	ModuleEditor &doc;
	PlayerController &player;
public:
	MEDSampleStroke stroke;
	const MEDSampleView &graph() const { return view; }
	bool showingWave() const { return wave; }
	bool live() const { return editor.live(); }
	Action poll(bool &updated);
	void close() { editor.leave(); }
	bool changesAudio(Action key) const { return editor.changesAudio(key); }
	struct Fields {
		const char *text[TrackerActions::PCMPhase-TrackerActions::PCMLength+1]={};
		const char *&operator[](int id) { return text[id-TrackerActions::PCMLength]; }
	};
	MEDSampleToolEditor(ModuleEditor &doc,PlayerController &player,int octave):
		lowerOctave(octave<2 ? 1 : 2),doc(doc),player(player) {}
	bool picking() const { return editor.pickingNote(); }
	void pick(TrackerUIUpdates &ui,Action key,int offset=0);
	void update(TrackerUIUpdates &ui,const char *error=nullptr);
	void handle(TrackerUIUpdates &ui,Action key,Fields &fields);
	bool resizeQuestion(char (&question)[48]) const;
	void resolveResize(TrackerUIUpdates &ui,MEDRecorder::Event choice);
};
#endif
