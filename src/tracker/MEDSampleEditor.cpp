#include "MEDSampleEditor.h"
#include "MEDSampleTools.h"
#include "MEDPlayLayout.h"
#include "ModuleEditor.h"
#include "SampleEditor.h"
#include "PlayerController.h"
#include "PlayerSTD.h"
#include <memory>
#include <cstdio>
#include <cstring>
#if defined(__AMIGA__) && defined(__mc68000__)
#include <proto/graphics.h>
#endif

using namespace TrackerActions;

namespace {
using MEDSampleTools::clamp;

void addNoise(TXMSample &s,int first,int limit,int level,bool split)
{
#if defined(__AMIGA__) && defined(__mc68000__)
	const auto address=reinterpret_cast<mp_uint32>(s.sample)+first;
	MEDSampleTools::noise(s,first,limit,level,split,address,[]{ return VBeamPos(); });
#else
	// Without a beam counter, use a varying PAL scanline and a relative
	// sample address. Keep the v4 arithmetic and clipping unchanged.
	unsigned seed=PPGetTickCount();
	MEDSampleTools::noise(s,first,limit,level,split,first,[&]{
		seed=1664525u*seed+1013904223u;
		return (seed>>16)*312u>>16;
	});
#endif
}

MEDProgram *liveProgram(ModuleEditor &doc,TXMSample *base)
{
	const int i=doc.getCurrentInstrumentIndex();
	auto *bank=doc.getModule()->medBank.get();
	return bank && base && i>=0 && bank->find(i+1,*base) ? bank->programs[i].get() : nullptr;
}

void selectRange(SampleEditor &editor,int first,int last)
{
	editor.setSelectionStart(first);
	editor.setSelectionEnd(last+1);
}
}

void MEDSampleEditor::monitor(MEDSampleView &v) const
{
	std::copy_n(recorder.levels(),columns,v.y);
}

void MEDSampleEditor::refresh(ModuleEditor &doc,MEDSampleView &v,bool waveform)
{
	auto &e=*doc.getSampleEditor();
	auto *s=e.getSample();
	// Hunk 32+$472 follows the embedded PCM pointer of a hybrid.
	// Pure synth waves have their own length and loop rules in SYNTH.
	auto *program=liveProgram(doc,s);
	v.synth=program && !program->hybrid;
	const int n=!v.synth && e.isEditableSample() ? e.getSampleLen() : 0;
	if (source!=s || length!=n || (recorder.mode()!=MEDRecorder::Idle && (!s || s->sample!=original))) {
		leave();
		source=s;
		length=span=n;
		offset=0;
		freehand=false;
	}
	v.mode=mode();
	v.notice=v.mode==MEDRecorder::Idle ? notice : recorder.prompt();
	v.length=n;
	v.columns=columns;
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
	v.noiseLevel=noiseLevel;
	v.pitch=pitch;
	v.destination=destination;
	v.picking=picking;
	v.depth=depth;
	v.phase=phase;
	v.undo=!v.synth && e.canUndo();
	v.redo=!v.synth && e.canRedo();
	v.clipboard=!e.clipBoardIsEmpty();
	if (!waveform) return;
	if (recorder.live()) return monitor(v);
	if (!n) return;
	// floor(x * span / columns), without a multiply and divide for every
	// column on 68k. The v4 trace has positive amplitudes below zero.
	const int step=span/columns,rest=span%columns,shift=s->type&16 ? 10 : 2;
	int index=offset,error=0;
	for (int x=0;x<columns;++x) {
		v.y[x]=32+(s->getSampleValue(index)>>shift);
		index+=step;
		error+=rest;
		if (error>=columns) { ++index; error-=columns; }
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
	picking=0;
}

bool MEDSampleEditor::editsSample(Action a)
{
	return a==PCMUndo || a==PCMRedo ||
	       a==PCMLength || a==PCMResize || a==PCMBlank || a==PCMRetain || a==PCMFinish ||
	       (a>=PCMChangeRate && a<=PCMLoopRange && a!=PCMCopy && a!=PCMLoopStart && a!=PCMLoopEnd);
}

const char *MEDSampleEditor::command(ModuleEditor &doc,PlayerController &player,Action a,int value,
                                     const MEDSampleStroke *stroke)
{
	auto &e=*doc.getSampleEditor();
	notice=nullptr;
	if (a==PCMCancel || a==PCMInputError) {
		leave();
		if (a==PCMInputError) notice="Audio input failed.";
		return nullptr;
	}
	if (a==PCMDiscard) { SampleEditor::ClipBoard::getInstance()->clear(); return nullptr; }
	auto *base=e.getSample();
	if (!base || base!=source || (mode()!=MEDRecorder::Idle && original!=base->sample)) {
		leave();
		return nullptr;
	}
	auto *program=liveProgram(doc,base);
	if (a==PCMMonitor || a==PCMRecord) {
		leave();
		if (a==PCMRecord && (!length || length>MEDRecorder::MaxLength ||
		    e.getSampleLen()!=length || !e.isEditableSample() || (program && !program->hybrid)))
			return "Set BUFF SIZE before recording.";
#ifdef MILKY_NO_SAMPLE_INPUT
		return "Audio capture is unavailable on this build.";
#else
		original=base->sample;
		auto input=MEDInput::open(MEDRecorder::rate(a==PCMRecord ? pitch : 160));
		if (!recorder.open(std::move(input),a==PCMRecord ? length : 0,PPGetTickCount()))
			notice="Cannot open audio input.";
		return nullptr;
#endif
	}
	if (e.getSampleLen()!=length || (program && !program->hybrid)) { leave(); return nullptr; }
	if (a==PCMStartTake) {
		if (!recorder.trigger(PPGetTickCount())) notice="Audio input failed.";
		return nullptr;
	}
	if (a==PCMFinish) {
		const int count=recorder.recorded();
		if (mode()==MEDRecorder::Recording && count>0 && count<=length) {
			// Close the device before editor notifications can re-enter the UI.
			auto take=recorder.finish();
			e.recordPCM(take.get(),count);
			offset=0;
			span=length;
			freehand=false;
		}
		leave();
		notice=count ? "Recording finished." : "No audio recorded.";
		return nullptr;
	}
	if (a==PCMLength || a==PCMBlank || a==PCMRetain) {
		if (a==PCMLength) {
			leave();
			if (value<2 || value>MEDRecorder::MaxLength) {
				notice="Size must be 2..131072.";
				return nullptr;
			}
			original=base->sample;
			recorder.resize(value);
			if (length) return nullptr;
		}
		if (mode()!=MEDRecorder::Resize) return nullptr;
		const int count=recorder.length();
		leave();
		const int bits=base->type&16 ? 16 : 8;
		std::unique_ptr<SampleEditor::WorkSample> output(e.createWorkSample(count,bits,0));
		if (!output) return "Not enough memory to resize this sample.";
		auto *data=static_cast<mp_ubyte *>(output->getBuffer());
		unsigned start,size;
		MEDSampleTools::resize(*base,data,count,a==PCMRetain,start,size);
		e.replacePCM(*output,start,size);
		if (program) program->identity=base->sample;
		offset=0;
		span=count;
		freehand=false;
		return nullptr;
	}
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
	picking=0;
	if (a==PCMPitch || a==PCMDestination) {
		if (value>=113 && value<=999) (a==PCMPitch ? pitch : destination)=value;
		return nullptr;
	}
	if (a==PCMChangeRate || a==PCMOctaveUp || a==PCMOctaveDown) {
		const auto rate=MEDSampleTools::conversion(a,pitch,destination);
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
		if (!stroke || stroke->active) break;
		const auto &v=stroke->preview;
		if (v.columns!=columns || v.length!=length || v.span!=span || v.offset!=offset || v.freehand!=freehand ||
		    stroke->first<offset || stroke->last>=offset+span) break;
		selectRange(e,stroke->first,stroke->last);
		if (freehand) e.transformSelection([&](TXMSample &s,int start,int limit) {
			const int scale=s.type&16 ? 1024 : 4;
			for (int i=start;i<limit;++i)
				s.setSampleValue(i,(int(v.y[v.column(i)])-32)*scale);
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
		if (span>columns) freehand=false;
		break;
	case PCMDots: dots=!dots; break;
	case PCMFreehand:
		freehand=!freehand;
		if (freehand && span>columns) span=columns;
		break;
	case PCMCopy: e.copy(); break;
	case PCMToSynth:
		MEDSampleTools::toSynth(*base,first,last+1,doc.workWave);
		notice="Copied to synth editor.";
		break;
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
	case PCMNoiseLevel: noiseLevel=clamp(value,0,9999); break;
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
	case PCMNoise: case PCMEcho: case PCMVolume: case PCMClear: case PCMReverse: case PCMFilter: case PCMBoost:
		if (a==PCMNoise && first==last) break;
		e.transformSelection([&](TXMSample &s,int start,int limit) {
			if (a==PCMVolume || a==PCMNoise) {
				const int channels=doc.getModule()->header.med.channels;
				const bool split=channels>=5 && channels<=8;
				if (a==PCMNoise) addNoise(s,start,limit,noiseLevel,split);
				else MEDSampleTools::volume(s,start,limit,gain,gainEnd,split);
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

void MEDSampleToolEditor::update(TrackerUIUpdates &ui,const char *error)
{
	stroke.active=false;
	editor.refresh(doc,view,wave);
	view.update(ui,true);
	ui.select(PCMWavePage,wave);
	if (error || view.notice) ui.setLabel(PCMStatus,error ? error : view.notice);
	else if (picking()) {
		char status[36];
		std::snprintf(status,sizeof(status),"%s %d-%d  F1/F2 oct  Esc cancel",
		              view.picking==PCMPickPitch ? "Pitch" : "Dest",lowerOctave,lowerOctave+1);
		ui.setLabel(PCMStatus,status);
	}
}

// SMPED's 36 PAL periods cover two overlapping keyboard positions.
// Changing them here leaves the pattern editor's octave untouched.
void MEDSampleToolEditor::pick(TrackerUIUpdates &ui,Action key,int offset)
{
	if (!picking()) return;
	if (key==CancelNotePick) editor.pickNote(0);
	else if (key==Octave12 || key==Octave23) lowerOctave=key==Octave12 ? 1 : 2;
	else if (key==EnterNote && offset>=0 && lowerOctave*12+offset<48)
		editor.pickNote(lowerOctave*12+offset+1);
	else return;
	update(ui);
}

bool MEDSampleToolEditor::resizeQuestion(char (&question)[48]) const
{
	if (!editor.pendingLength()) return false;
	std::snprintf(question,sizeof(question),"Resize %d to %d samples?",view.length,editor.pendingLength());
	return true;
}

void MEDSampleToolEditor::resolveResize(TrackerUIUpdates &ui,MEDRecorder::Event choice)
{
	if (!editor.pendingLength()) return;
	const auto action=MEDRecorder::control(editor.mode(),choice);
	update(ui,editor.command(doc,player,action,0));
}

TrackerActions::Action MEDSampleToolEditor::poll(bool &updated)
{
	const Action action=editor.poll(PPGetTickCount(),&updated);
	if (action==None && updated) editor.monitor(view);
	return action;
}

void MEDSampleToolEditor::handle(TrackerUIUpdates &ui,Action key,Fields &fields)
{
	// An armed or running recorder owns the input until it closes. In
	// particular a second queued click cannot start an unrelated edit.
	if (live()) {
		if (MEDSampleDialog::inputCommand(key))
			update(ui,editor.command(doc,player,key,0));
		return;
	}
	if (!MEDSampleDialog::includes(key) || editor.pendingLength()) return;
	if (picking() && key!=PCMPickPitch && key!=PCMPickDestination) editor.pickNote(0);
	if (key==PCMLength || key==PCMResize) {
		int size;
		if (!editor.number(fields[PCMLength],size)) return update(ui,"Enter a numeric size");
		update(ui,editor.command(doc,player,PCMLength,size));
		return;
	}
	if (view.length) {
		// Validate the full set before changing the inclusive range or audio.
		const int previous[]={view.start,view.end,view.gain,view.gainEnd,view.delay,view.decay,
		                      view.echoCount,view.pitch,view.destination,view.noiseLevel,view.depth,view.phase};
		static_assert(sizeof(previous)/sizeof(*previous)==PCMPhase-PCMStart+1,"Missing SMPED field");
		int values[PCMPhase-PCMStart+1];
		for (int id=PCMStart;id<=PCMPhase;++id) {
			int &n=values[id-PCMStart];
			if (!editor.number(fields[id],n)) return update(ui,"Enter a numeric value");
			switch (id) {
			case PCMStart: case PCMEnd:
				if (n>=view.length) return update(ui,"Range outside sample");
				break;
			case PCMPitch: case PCMDestination:
				if (n<113 || n>999) return update(ui,"Period must be 113..999");
				break;
			case PCMGain: case PCMGainEnd:
				if (n<1 || n>1000) return update(ui,"Gain must be 1..1000");
				break;
			case PCMDecay:
				if (n>256) return update(ui,"Decay must be 0..256");
				break;
			case PCMNoiseLevel: break;
			default:
				if (!n) return update(ui,"Value must be positive");
			}
		}
		if (values[PCMEnd-PCMStart]<values[0] && !MEDSampleDialog::entry(key))
			return update(ui,"End must follow start");
		for (int id=PCMStart;id<=PCMPhase;++id) {
			const int n=values[id-PCMStart];
			if (n!=previous[id-PCMStart]) editor.command(doc,player,Action(id),n);
		}
	}
	// A string may still have focus when the user clicks an effect. Test
	// the new selection and parameters, not the last painted button state.
	editor.refresh(doc,view,false);
	if (const char *error=view.rangeError(key)) return update(ui,error);
	if (key==PCMWavePage) {
		wave=!wave;
		if (!wave && view.freehand) editor.command(doc,player,PCMFreehand,0);
	} else if (!MEDSampleDialog::entry(key)) {
		const auto *error=editor.command(doc,player,key,0,key==PCMGraph ? &stroke : nullptr);
		if (live()) wave=true;
		return update(ui,error);
	}
	update(ui);
}
