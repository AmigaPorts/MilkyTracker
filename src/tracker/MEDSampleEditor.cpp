#include "MEDSampleEditor.h"
#include "MEDSampleTools.h"
#include "ModuleEditor.h"
#include "SampleEditor.h"
#include "PlayerController.h"
#include "PlayerSTD.h"
#include "PatternTools.h"
#include <memory>
#include <cstdio>

using namespace TrackerActions;

namespace {
using MEDSampleTools::clamp;

MEDProgram *liveProgram(ModuleEditor &doc,TXMSample *base)
{
	const int i=doc.getCurrentInstrumentIndex();
	auto *bank=doc.getModule()->medBank.get();
	return bank && base && i>=0 && bank->find(i+1,*base) ? bank->programs[i].get() : nullptr;
}

MEDSampleTools::Rate conversion(Action a,int pitch,int destination)
{
	if (a==PCMOctaveUp) return {2,1};
	if (a==PCMOctaveDown) return {1,2};
	return {unsigned(pitch),unsigned(destination)};
}

void selectRange(SampleEditor &editor,int first,int last)
{
	editor.setSelectionStart(first);
	editor.setSelectionEnd(last+1);
}
}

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
	ui.select(PCMLoop,loop);
	ui.select(PCMLoopStart,!editEnd);
	ui.select(PCMLoopEnd,editEnd);
	for (int a=PCMStart;a<PCMLength;++a) {
		bool enabled=length>0;
		switch (a) {
		case PCMLoad: case PCMMore: enabled=true; break;
		case PCMUndo: enabled=undo; break;
		case PCMRedo: enabled=redo; break;
		case PCMDiscard: enabled=clipboard; break;
		case PCMChangeRate: case PCMOctaveUp: case PCMOctaveDown: {
			const auto n=conversion(Action(a),pitch,destination).length(length);
			enabled=n && n!=unsigned(length);
			break;
		}
		case PCMPaste: case PCMMix: enabled=length && clipboard; break;
		case PCMEcho: enabled=end-start>delay; break;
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

void MEDSampleEditor::refresh(ModuleEditor &doc,MEDSampleView &v)
{
	auto &e=*doc.getSampleEditor();
	auto *s=e.getSample();
	// Hunk 32+$472 follows the embedded PCM pointer of a hybrid.
	// Pure synth waves have their own length and loop rules in SYNTH.
	auto *program=liveProgram(doc,s);
	v.synth=program && !program->hybrid;
	const int n=!v.synth && e.isEditableSample() ? e.getSampleLen() : 0;
	if (source!=s || length!=n) {
		source=s;
		length=span=n;
		offset=0;
		freehand=false;
	}
	v.length=n;
	v.offset=offset;
	v.span=span;
	v.start=v.end=0;
	if (n && e.hasValidSelection()) {
		v.start=clamp(e.getLogicalSelectionStart(),0,n-1);
		v.end=clamp(e.getLogicalSelectionEnd()-1,v.start,n-1);
	}
	v.loopStart=n ? e.getRepeatStart() : 0;
	v.loopEnd=n ? e.getRepeatEnd() : 0;
	v.loop=n && e.getLoopType();
	v.editEnd=editEnd;
	v.dots=dots;
	v.freehand=freehand;
	v.gain=gain;
	v.gainEnd=gainEnd;
	v.delay=delay;
	v.decay=decay;
	v.echoCount=echoCount;
	v.pitch=pitch;
	v.destination=destination;
	v.picking=picking;
	v.depth=depth;
	v.phase=phase;
	v.undo=!v.synth && e.canUndo();
	v.redo=!v.synth && e.canRedo();
	v.clipboard=!e.clipBoardIsEmpty();
	if (!n) return;
	// floor(x * span / 640), without a multiply and divide for every
	// column on 68k. The v4 trace has positive amplitudes below zero.
	const int step=span/v.Width,rest=span%v.Width,shift=s->type&16 ? 10 : 2;
	int index=offset,error=0;
	for (int x=0;x<v.Width;++x) {
		v.y[x]=32+(s->getSampleValue(index)>>shift);
		index+=step;
		error+=rest;
		if (error>=v.Width) { ++index; error-=v.Width; }
	}
}

bool MEDSampleEditor::number(const char *text,int &value)
{
	if (!text || !*text) return false;
	value=0;
	while (*text) {
		if (*text<'0' || *text>'9' || value>999999) return false;
		value=value*10+(*text++-'0');
	}
	return true;
}

// Hunk 6+$1312 passes the selected keyboard note to hunk 32+$2d8.
void MEDSampleEditor::pickNote(int note)
{
	if (picking && note>=13 && note<=48) {
		const int value=PlayerSTD::getMEDPeriod(note+24,0)/4;
		(picking==PCMPickPitch ? pitch : destination)=value;
	}
	cancelPick();
}

bool MEDSampleEditor::changesAudio(Action a) const
{
	return (a==PCMGraph && freehand) || a==PCMUndo || a==PCMRedo ||
	       (a>=PCMChangeRate && a<=PCMLoopRange && a!=PCMCopy && a!=PCMLoopStart && a!=PCMLoopEnd);
}

const char *MEDSampleEditor::command(ModuleEditor &doc,PlayerController &player,Action a,int value)
{
	auto &e=*doc.getSampleEditor();
	if (a==PCMDiscard) { SampleEditor::ClipBoard::getInstance()->clear(); return nullptr; }
	auto *base=e.getSample();
	if (!base || base!=source || e.getSampleLen()!=length) return nullptr;
	auto *program=liveProgram(doc,base);
	if (program && !program->hybrid) return nullptr;
	if (a==PCMUndo || a==PCMRedo) {
		if (a==PCMUndo && e.canUndo()) e.undo();
		if (a==PCMRedo && e.canRedo()) e.redo();
		if (program) program->identity=base->sample;
		return nullptr;
	}
	if (!length || !e.isEditableSample()) return nullptr;
	if (a==PCMPickPitch || a==PCMPickDestination) {
		picking=picking==a ? 0 : int(a);
		return nullptr;
	}
	cancelPick();
	if (a==PCMPitch || a==PCMDestination) {
		if (value>=113 && value<=999) (a==PCMPitch ? pitch : destination)=value;
		return nullptr;
	}
	if (a==PCMChangeRate || a==PCMOctaveUp || a==PCMOctaveDown) {
		const auto rate=conversion(a,pitch,destination);
		const unsigned count=rate.length(length);
		if (!count || count==unsigned(length)) return nullptr;
		std::unique_ptr<SampleEditor::WorkSample> output(e.createWorkSample(count,base->type&16 ? 16 : 8,0));
		if (!output) return "Not enough memory to convert this sample.";
		unsigned start,size;
		rate.loop(*base,count,start,size);
		MEDSampleTools::convertRate(*base,static_cast<mp_ubyte *>(output->getBuffer()),count);
		e.replacePCM(*output,start,size);
		if (program) program->identity=base->sample;
		return nullptr;
	}
	int first=e.hasValidSelection() ? clamp(e.getLogicalSelectionStart(),0,length-1) : 0;
	int last=e.hasValidSelection() ? clamp(e.getLogicalSelectionEnd()-1,first,length-1) : first;
	selectRange(e,first,last);
	switch (a) {
	case PCMStart:
		first=clamp(value,0,length-1);
		selectRange(e,first,last<first ? first : last);
		break;
	case PCMEnd:
		last=clamp(value,0,length-1);
		selectRange(e,first>last ? last : first,last);
		break;
	case PCMGraph: {
		unsigned p=unsigned(value)&65535,q=unsigned(value)>>16;
		if ((p&1023)>=640 || (q&1023)>=640) break;
		if ((p&1023)>(q&1023)) { unsigned tmp=p; p=q; q=tmp; }
		first=MEDSampleView::position(offset,span,p&1023);
		last=MEDSampleView::position(offset,span,q&1023);
		selectRange(e,first,last);
		if (freehand) e.transformSelection([&](TXMSample &s,int start,int limit) {
			const int scale=s.type&16 ? 1024 : 4;
			const int from=(int(p>>10)-32)*scale,to=(int(q>>10)-32)*scale;
			for (int i=start;i<limit;++i)
				s.setSampleValue(i,first==last ? to : from+(to-from)*(i-start)/(last-first));
		});
		break;
	}
	case PCMPlayRange: player.playSample(*source,0,first,last+1,pitch); break;
	case PCMPlayDisplay: player.playSample(*source,0,offset,offset+span,pitch); break;
	case PCMRangeAll: selectRange(e,offset,offset+span-1); break;
	case PCMShowRange:
		offset=first;
		span=last-first+1;
		selectRange(e,first,first);
		freehand=false;
		break;
	case PCMShowAll: span=length; offset=0; freehand=false; break;
	case PCMZoomIn:
		if (span>1) { span/=2; offset=clamp(offset+span/2,0,length-span); }
		break;
	case PCMZoomOut:
		span=span>length/2 ? length : span*2;
		offset=clamp(offset-span/4,0,length-span);
		if (span>640) freehand=false;
		break;
	case PCMDots: dots=!dots; break;
	case PCMFreehand:
		freehand=!freehand;
		if (freehand && span>640) span=640;
		break;
	case PCMCopy: e.copy(); break;
	case PCMCut: case PCMDelete: case PCMPaste:
		if (a==PCMPaste) {
			if (e.canPaste()) e.paste(true);
		} else if (length-(last-first+1)>=2) e.cut(a==PCMCut);
		// XModule detaches a program on freeing its PCM buffer. These
		// operations and undo replace wave zero on the same instrument.
		if (program) program->identity=base->sample;
		break;
	case PCMGain: if (value>=1 && value<=1000) gain=value; break;
	case PCMGainEnd: if (value>=1 && value<=1000) gainEnd=value; break;
	case PCMDelay: if (value>0) delay=value; break;
	case PCMDecay: decay=clamp(value,0,256); break;
	case PCMEchoCount: if (value>0) echoCount=value; break;
	case PCMDepth: depth=clamp(value,1,9999); break;
	case PCMPhase: phase=clamp(value,1,9999); break;
	case PCMMix: {
		auto &cb=*SampleEditor::ClipBoard::getInstance();
		if (cb.isEmpty()) break;
		// $ecc treats a single cursor as a mix extending to the tail.
		const int available=(first==last ? length : last+1)-first;
		const int count=cb.getWidth()<available ? cb.getWidth() : available;
		selectRange(e,first,first+count-1);
		e.transformSelection([&](TXMSample &s,int start,int limit) {
			for (int i=start;i<limit;++i) {
				const int other=s.type&16 ? cb.getSampleWord(i-start) : cb.getSampleByte(i-start);
				s.setSampleValue(i,(s.getSampleValue(i)+other)>>1);
			}
		});
		break;
	}
	case PCMEcho: case PCMVolume: case PCMClear: case PCMReverse: case PCMFilter: case PCMBoost:
		e.transformSelection([&](TXMSample &s,int start,int limit) {
			if (a==PCMVolume) {
				const int channels=doc.getModule()->header.med.channels;
				MEDSampleTools::volume(s,start,limit,gain,gainEnd,channels>=5 && channels<=8);
			} else if (a==PCMEcho) MEDSampleTools::echo(s,start,limit,delay,decay,echoCount);
			else if (a==PCMFilter || a==PCMBoost) MEDSampleTools::filter(s,start,limit,depth,phase,a==PCMBoost);
			else if (a==PCMReverse) {
				for (int i=start,j=limit-1;i<j;++i,--j) {
					const int left=s.getSampleValue(i);
					s.setSampleValue(i,s.getSampleValue(j));
					s.setSampleValue(j,left);
				}
			} else {
				for (int i=start;i<limit;++i) s.setSampleValue(i,0);
			}
		});
		break;
	case PCMLoop:
		if (e.getLoopType()) e.setLoopType(0);
		else if (length>=4) {
			e.setRepeatStart(0);
			e.setRepeatLength(length&~1);
			e.setLoopType(1);
		}
		break;
	case PCMLoopStart: editEnd=false; break;
	case PCMLoopEnd: editEnd=true; break;
	case PCMLoopInc: case PCMLoopDec: case PCMPrevZero: case PCMNextZero: {
		const int start=e.getRepeatStart(),end=e.getRepeatEnd();
		if (!e.getLoopType() || end-start<4 || end>length) break;
		const int step=(a==PCMLoopInc || a==PCMNextZero) ? 2 : -2;
		const bool search=a==PCMPrevZero || a==PCMNextZero;
		if (editEnd) e.setRepeatEnd(MEDSampleTools::loopPoint(*e.getSample(),end,start+4,length,step,search));
		else {
			e.setRepeatStart(MEDSampleTools::loopPoint(*e.getSample(),start,0,end-4,step,search));
			e.setRepeatEnd(end);
		}
		break;
	}
	case PCMLoopRange: e.loopRange(); break;
	case PCMFromLoop:
		if (e.getRepeatLength() && int(e.getRepeatEnd())<=length)
			selectRange(e,e.getRepeatStart(),e.getRepeatEnd()-1);
		break;
	default: break;
	}
	return nullptr;
}
