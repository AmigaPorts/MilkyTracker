#include "CompactSample.h"

using namespace TrackerActions;

namespace {
struct ByteSample {
	enum { type=0 };
	unsigned char *bytes;
	int getSampleValue(int index) const { return static_cast<signed char>(bytes[index]); }
	void setSampleValue(int index,int value) { bytes[index]=static_cast<unsigned char>(value); }
};
}

void CompactSample::refresh(const CompactMOD &song,int instrument)
{
	const auto &s=song.sample(instrument);
	auto &v=view;
	if (source!=instrument) {
		history.reset();
		source=instrument;
		v={};
		v.span=v.length=s.words*2;
		v.gain=v.gainEnd=200;
		v.depth=16;
		v.phase=1;
		v.delay=400;
		v.echoCount=2;
		v.pitch=v.destination=428;
		v.noiseLevel=20;
	}
	v.loop=s.repeat>1;
	v.loopStart=v.loop?s.loop*2:0;
	v.loopEnd=v.loop?(s.loop+s.repeat)*2:0;
	ByteSample pcm{s.data};
	if (v.length) v.trace(pcm);
}

void CompactSample::update(TrackerUIUpdates &ui) const
{
	view.updateFields(ui);
	auto field=[&](int id,int n) {
		char text[16];
		std::sprintf(text,"%d",n);
		ui.setLabel(id,text);
	};
	field(PCMLength,view.length);
	field(PCMPitch,view.pitch);
	field(PCMDestination,view.destination);
	ui.setEnabled(PCMUndo,view.undo);
	ui.setEnabled(PCMRedo,view.redo);
	ui.setEnabled(PCMZoomIn,view.span>1);
	ui.setEnabled(PCMZoomOut,view.span<view.length);
	ui.setEnabled(PCMFromLoop,view.loop);
}

bool CompactSample::supports(int id)
{
	switch (id) {
	case PCMStart: case PCMEnd: case PCMGraph: case PCMDots: case PCMFreehand:
	case PCMPlayDisplay: case PCMPlayRange: case PCMPitch:
	case PCMRangeAll: case PCMZoomIn: case PCMZoomOut: case PCMShowRange: case PCMShowAll:
	case PCMUndo: case PCMRedo: case PCMClear: case PCMReverse: case PCMFilter: case PCMBoost:
	case PCMDepth: case PCMPhase: case PCMVolume: case PCMGain: case PCMGainEnd:
	case PCMEcho: case PCMDelay: case PCMDecay: case PCMEchoCount:
	case PCMLoop: case PCMLoopStart: case PCMLoopEnd: case PCMLoopRange: case PCMFromLoop:
	case PCMPrevZero: case PCMNextZero: case PCMLoopInc: case PCMLoopDec: return true;
	default: return false;
	}
}

const char *CompactSample::command(CompactMOD &song,Action a,int value,bool &dirty,const MEDSampleStroke *stroke)
{
	auto &v=view;
	if (!v.length) return "Empty sample";
	MEDSampleWindow window={v.offset,v.span,v.dots,v.freehand};
	if (window.navigate(a,value,v.length,v.columns,v.start,v.end)) {
		refresh(song,source);
		return nullptr;
	}
	ByteSample pcm{song.sample(source).data};
	auto field=[&](int &target,int low,int high)->const char * {
		if (value<low || value>high) return "Value outside range";
		target=value;
		return nullptr;
	};
	switch (a) {
	case PCMPitch: return field(v.pitch,113,999);
	case PCMDepth: return field(v.depth,1,9999);
	case PCMPhase: return field(v.phase,1,9999);
	case PCMGain: return field(v.gain,1,1000);
	case PCMGainEnd: return field(v.gainEnd,1,1000);
	case PCMDelay: return field(v.delay,1,99999);
	case PCMDecay: return field(v.decay,0,256);
	case PCMEchoCount: return field(v.echoCount,1,999);
	case PCMLoopStart: case PCMLoopEnd: v.editEnd=a==PCMLoopEnd; return nullptr;
	case PCMFromLoop:
		if (!v.loop) return "Loop is off";
		v.start=v.loopStart;
		v.end=v.loopEnd-1;
		return nullptr;
	case PCMLoopRange: case PCMLoop: case PCMPrevZero: case PCMNextZero: case PCMLoopDec: case PCMLoopInc: {
		int start=v.loopStart,end=v.loopEnd;
		if (a==PCMLoopRange) {
			start=v.start;
			end=v.end+1;
			if ((start|end)&1) return "Align loop to Paula words";
		} else if (a==PCMLoop) {
			start=0;
			end=v.loop ? 0 : v.length;
		} else {
			if (!v.loop) return "Loop is off";
			int step=a==PCMLoopInc || a==PCMNextZero ? 2 : -2;
			bool search=a==PCMNextZero || a==PCMPrevZero;
			if (v.editEnd) end=MEDSampleTools::loopPoint(pcm,end,start+4,v.length,step,search);
			else start=MEDSampleTools::loopPoint(pcm,start,0,end-4,step,search);
		}
		if (end-start<4 && !(a==PCMLoop && v.loop)) return "Loop needs four bytes";
		song.setLoop(source,start/2,end ? (end-start)/2 : 1);
		break;
	}
	case PCMUndo: case PCMRedo:
		if (!history || !(a==PCMUndo?v.undo:v.redo)) return "No saved edit";
		for (int i=0;i<savedLength;++i) std::swap(history.get()[i],pcm.bytes[savedStart+i]);
		v.undo=!v.undo;
		v.redo=!v.redo;
		v.start=savedStart;
		v.end=savedStart+savedLength-1;
		break;
	case PCMGraph: case PCMClear: case PCMReverse: case PCMFilter: case PCMBoost: case PCMVolume: case PCMEcho: {
		if (a==PCMGraph) {
			if (!stroke || stroke->active || stroke->preview.columns!=v.columns ||
			    stroke->preview.length!=v.length ||
			    stroke->preview.offset!=v.offset || stroke->preview.span!=v.span ||
			    stroke->preview.freehand!=v.freehand || stroke->first<v.offset ||
			    stroke->last>=v.offset+v.span || stroke->first>stroke->last) return "Selection changed";
			v.start=stroke->first;
			v.end=stroke->last;
			if (!v.freehand) return nullptr;
		}
		int first=v.start,limit=v.end+1,count=limit-first;
		if ((a==PCMFilter || a==PCMBoost) && count<=2*v.phase) return "Range too short for phase";
		if (a==PCMEcho && count<=v.delay+1) return "Range too short for delay";
		// If there is no space for undo, leave the original audio intact.
		if (count>savedLength || !history) {
			auto *copy=static_cast<unsigned char *>(std::malloc(count));
			if (!copy) return "No RAM for undo";
			history.reset(copy);
		}
		std::memcpy(history.get(),pcm.bytes+first,count);
		savedStart=first;
		savedLength=count;
		v.undo=true;
		v.redo=false;
		if (a==PCMGraph) {
			for (int i=first;i<limit;++i)
				pcm.setSampleValue(i,(int(stroke->preview.y[v.column(i)])-32)*4);
		} else if (a==PCMClear) std::memset(pcm.bytes+first,0,count);
		else if (a==PCMReverse) MEDSampleTools::reverse(pcm,first,limit);
		else if (a==PCMVolume) MEDSampleTools::volume(pcm,first,limit,v.gain,v.gainEnd,song.channels>4);
		else if (a==PCMEcho) MEDSampleTools::echo(pcm,first,limit,v.delay,v.decay,v.echoCount);
		else MEDSampleTools::filter(pcm,first,limit,v.depth,v.phase,a==PCMBoost);
		break;
	}
	default: return "Unavailable for MOD";
	}
	refresh(song,source);
	dirty=true;
	return nullptr;
}
