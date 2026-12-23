#include "MEDSampleEditor.h"
#include "MEDSampleTools.h"
#include "PlayerSTD.h"
#include "PatternTools.h"
#include <cstdio>

using namespace TrackerActions;

void MEDSampleView::update(TrackerUIUpdates &ui) const
{
	auto field=[&](Action id,int value) {
		char text[16];
		std::snprintf(text,sizeof(text),"%d",value);
		ui.setLabel(id,text);
	};
	if (synth) ui.setLabel(PCMLength,"SYNTH");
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
		bool enabled=length>0;
		switch (a) {
		case PCMLoad: enabled=true; break;
		case PCMLength: enabled=!synth; break;
		case PCMMonitor: enabled=true; break;
		case PCMRecord: enabled=length>0 && length<=MEDRecorder::MaxLength; break;
		case PCMUndo: enabled=undo; break;
		case PCMRedo: enabled=redo; break;
		case PCMDiscard: enabled=clipboard; break;
		case PCMChangeRate: case PCMOctaveUp: case PCMOctaveDown: {
			const auto n=MEDSampleTools::conversion(Action(a),pitch,destination).length(length);
			enabled=n && n!=unsigned(length);
			break;
		}
		case PCMPaste: case PCMMix: enabled=length && clipboard; break;
		case PCMEcho: enabled=end-start>delay; break;
		case PCMNoise: enabled=length && end>start; break;
		case PCMLoop: enabled=length>=4; break;
		case PCMDelete: case PCMCut: enabled=length-(end-start+1)>=2; break;
		case PCMFilter: case PCMBoost: enabled=end-start>=2*phase; break;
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
