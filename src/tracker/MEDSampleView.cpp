#include "MEDSampleEditor.h"
#include "MEDPlayLayout.h"
#include "MEDSampleTools.h"
#include "PlayerSTD.h"
#include "PatternTools.h"
#include <cstdio>

using namespace TrackerActions;

const char *MEDSampleView::rangeError(Action action) const
{
	switch (action) {
	case PCMChangeRate: case PCMOctaveUp: case PCMOctaveDown: {
		const auto n=MEDSampleTools::conversion(action,pitch,destination).length(length);
		if (!n || n==unsigned(length)) return "Choose a different rate";
		break;
	}
	case PCMCut: case PCMDelete:
		if (length-(end-start+1)<2) return "Leave at least two samples";
		break;
	case PCMFilter: case PCMBoost:
		if (end-start<2*phase) return "Range too short for phase";
		break;
	case PCMEcho:
		if (end-start<=delay) return "Range too short for delay";
		break;
	case PCMNoise:
		if (end<=start) return "Select at least two samples";
		break;
	default: break;
	}
	return nullptr;
}

void MEDSampleView::update(TrackerUIUpdates &ui,bool tools) const
{
	auto field=[&](Action id,int value) {
		char text[16];
		std::snprintf(text,sizeof(text),"%d",value);
		ui.setLabel(id,text);
	};
	if (tools) {
		char status[48];
		if (loop) std::snprintf(status,sizeof(status),"Len %d  Loop %d..%d",length,loopStart,loopEnd-1);
		else std::snprintf(status,sizeof(status),"Length %d  Loop off",length);
		ui.setLabel(PCMStatus,synth ? "Use SYNTH for a pure synth wave" : !length ? "Set size to create a sample" : status);
		field(PCMLength,length);
		ui.setEnabled(PCMResize,!synth);
		ui.setEnabled(PCMWavePage,true);
		ui.setEnabled(PCMGraph,length>0 || mode>=MEDRecorder::Monitor);
	} else if (synth) ui.setLabel(PCMLength,"SYNTH");
	else field(PCMLength,length);
	field(PCMStart,start);
	field(PCMEnd,end);
	field(PCMGain,gain);
	field(PCMGainEnd,gainEnd);
	field(PCMDelay,delay);
	field(PCMDecay,decay);
	field(PCMEchoCount,echoCount);
	field(PCMNoiseLevel,noiseLevel);
	auto period=[&](Action entry,Action key,int value) {
		field(entry,value);
		if (tools) return;
		char label[4]="---";
		for (int note=13;note<=48;++note) {
			if (PlayerSTD::getMEDPeriod(note+24,0)==value*4) {
				PatternTools::getNoteName(label,note);
				break;
			}
		}
		ui.setButtonText(key,label);
		ui.select(key,picking==key);
	};
	period(PCMPitch,PCMPickPitch,pitch);
	period(PCMDestination,PCMPickDestination,destination);
	field(PCMDepth,depth);
	field(PCMPhase,phase);
	ui.select(PCMDots,dots);
	ui.select(PCMFreehand,freehand);
	ui.select(PCMMonitor,mode==MEDRecorder::Monitor);
	ui.select(PCMRecord,mode==MEDRecorder::Armed || mode==MEDRecorder::Recording);
	ui.select(PCMLoop,loop);
	ui.select(PCMLoopStart,!editEnd);
	ui.select(PCMLoopEnd,editEnd);
	for (int a=PCMLength;a<=PCMFromLoop;++a) {
		if (tools && !MEDSampleDialog::includes(a)) continue;
		bool enabled=length>0;
		switch (a) {
		case PCMLoad: enabled=true; break;
		case PCMLength: enabled=!synth; break;
		case PCMMonitor: enabled=true; break;
		case PCMRecord: enabled=length>0 && length<=MEDRecorder::MaxLength; break;
		case PCMUndo: enabled=undo; break;
		case PCMRedo: enabled=redo; break;
		case PCMDiscard: enabled=clipboard; break;
		case PCMChangeRate: case PCMEcho: case PCMNoise: case PCMDelete: case PCMCut:
		case PCMFilter: case PCMBoost:
			// The standard dialog accepts edits and the command in one click.
			enabled=length && (tools || !rangeError(Action(a)));
			break;
		case PCMOctaveUp: case PCMOctaveDown: enabled=!rangeError(Action(a)); break;
		case PCMPaste: case PCMMix: enabled=length && clipboard; break;
		case PCMLoop: enabled=length>=4; break;
		case PCMZoomIn: enabled=span>1; break;
		case PCMZoomOut: enabled=span<length; break;
		case PCMFromLoop: enabled=loopEnd>loopStart; break;
		case PCMPrevZero: case PCMNextZero: case PCMLoopInc: case PCMLoopDec:
			enabled=loop && loopEnd-loopStart>=4;
			break;
		}
		ui.setEnabled(a,enabled);
	}
}
