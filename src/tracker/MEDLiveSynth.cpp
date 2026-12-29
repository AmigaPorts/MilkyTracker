#include "MEDLiveSynth.h"
#include "MEDPlayLayout.h"
#include "MEDWaveBank.h"
#include "ModuleEditor.h"
#include "SampleEditor.h"

using namespace TrackerActions;

const MEDProgram *LiveSynthController::programFor(ModuleEditor &editor,TXMSample *base)
{
	auto &m=*editor.getModule();
	int index=editor.getCurrentInstrumentIndex();
	return m.medBank && base && index>=0 && index<editor.getNumInstruments() ?
		m.medBank->find(index+1,*base) : NULL;
}

void LiveSynthController::readSynth(ModuleEditor &editor,SynthView &s,bool reset)
{
	auto *base=editor.getSampleEditor()->getSample();
	auto *program=programFor(editor,base);
	if (reset) {
		s.index=s.row=s.column=s.speedTable=0;
		transformStart=0;
		undoSide=anchor=-1;
	}
	s.count=program ? program->count : 0;
	s.hybrid=program && program->hybrid;
	if (s.index>=s.count) s.index=0;
	if (program) {
		s.tables[0]=program->volume;
		s.tables[1]=program->waveform;
	} else s.tables[0]=s.tables[1]={};
	if (reset) s.selectField();
	s.waves[1]=editor.workWave.size ? editor.workWave : MEDWave{128,{}};
	auto &w=s.waves[0];
	w.size=0;
	if (s.count && (s.index || !s.hybrid)) {
		auto &wave=s.index ? program->extra[s.index-1] : *base;
		if (MEDWaveBank::editable(wave)) {
			w.size=wave.samplen;
			for (int i=0;i<w.size;++i) w.points[i]=wave.getSampleValue(i);
		}
	}
	if (reset || !s.waves[s.right].size || s.end>=s.waves[s.right].size) {
		s.right=!w.size;
		s.start=0;
		s.end=s.waves[s.right].size-1;
	}
}

void LiveSynthController::refresh(ModuleEditor &editor,SynthView &s,bool edited)
{
	int current=editor.getCurrentInstrumentIndex();
	if (current!=instrument || edited) readSynth(editor,s,current!=instrument);
	instrument=current;
}

void LiveSynthController::apply(ModuleEditor &editor,SynthView &s,bool entry,Action a,int input)
{
	int index=editor.getCurrentInstrumentIndex();
	auto *base=editor.getSampleEditor()->getSample();
	auto *program=programFor(editor,base);
	if (!program || instrument!=index) return;
	if (a>=WaveIndex) {
		waveCommand(editor,s,*base,a,input);
		return;
	}
	if (!s.editTable(a,input,entry,notice)) return;
	if (!editor.setMEDProgram(index,*base,s.tables[0],s.tables[1],program->hold,program->decay))
		readSynth(editor,s,true);
}

void LiveSynthController::bankCommand(ModuleEditor &editor,SynthView &s,TXMSample &base,Action a,int input)
{
	using Op=MEDWaveEdit;
	int pos=s.index, next=s.index, arg=0;
	const int len=s.waves[0].size;
	Op op;
	switch (a) {
	case WaveInsert: case WaveAppend:
		if (s.count>=64) return;
		if (a==WaveAppend) pos=s.count;
		if (!pos && s.hybrid) return;
		arg=s.hybrid && !s.index ? 128 : len;
		if (!arg) return;
		next=pos;
		op=Op::Insert;
		break;
	case WaveDelete: case WaveDropLast:
		if (s.count<2) return;
		if (a==WaveDropLast) pos=s.count-1;
		if (!pos && s.hybrid) return;
		next=std::min(next,s.count-2);
		op=Op::Erase;
		break;
	case WaveLength: case WaveShorter: case WaveLonger:
		arg=a==WaveLength ? SynthView::waveLength(input) : len+(a==WaveShorter ? -2 : 2);
		if (!len || arg<2 || arg>128 || arg==len) return;
		op=Op::Resize;
		break;
	case WaveTransform:
		if (!len || transformStart>=s.count || (!transformStart && s.hybrid) ||
		    std::abs(transformStart-pos)<2) return;
		arg=transformStart;
		op=Op::Transform;
		break;
	case WaveReset:
		if (s.hybrid) return;
		pos=next=0;
		op=Op::Reset;
		break;
	default: return;
	}
	if (!editor.editMEDWaveBank(instrument,base,op,pos,arg)) {
		message("Could not edit this MED wave bank.");
		return;
	}
	undoSide=anchor=-1;
	s.index=next;
	readSynth(editor,s,op==Op::Reset);
	s.right=!s.waves[0].size;
	s.start=0;
	s.end=s.waves[s.right].size-1;
	if (op==Op::Reset) s.end=0;
}

void LiveSynthController::waveCommand(ModuleEditor &editor,SynthView &s,TXMSample &base,Action a,int input)
{
	if (a>=WaveLength && a<=WaveReset) {
		bankCommand(editor,s,base,a,input);
		return;
	}
	if (a==WaveMark) {
		if (s.waves[0].size) transformStart=s.index;
		return;
	}
	if (a==WaveNext || a==WavePrev || a==WaveIndex) {
		int next=a==WaveIndex ? input : s.index+(a==WaveNext?1:-1);
		if (next<0 || next>=s.count) return;
		s.index=next;
		readSynth(editor,s,false);
		a=s.waves[0].size ? WaveEditLeft : WaveEditRight;
		undoSide=-1;
	}
	if (a==WaveEditLeft || a==WaveEditRight || a==WaveDraw || a==WaveDrawRight) {
		bool right=a==WaveEditRight || a==WaveDrawRight;
		if (!s.waves[right].size) return;
		if (s.right!=right || a==WaveEditLeft || a==WaveEditRight) {
			s.right=right;
			s.start=0;
			s.end=s.waves[right].size-1;
			anchor=-1;
		}
		if (a==WaveEditLeft || a==WaveEditRight) return;
	}
	if (a!=WaveDraw && a!=WaveDrawRight) anchor=-1;
	if (a==WavePixel || a==WaveLine) { s.line=a==WaveLine; return; }
	if (a==WaveBlend) { s.blend=!s.blend; return; }
	bool right=s.right;
	if (a==WaveUndo) right=undoSide==1;
	else if (a==WaveCopyRight) right=true;
	else if (a>=WaveCopyLeft && a<=WaveAdd) right=false;
	auto &w=s.waves[right];
	if (!w.size) return;
	switch (a) {
	case WaveFirst: case WaveMiddle: case WaveLast:
		s.start=s.end=a==WaveFirst ? 0 : a==WaveMiddle ? w.size/2 : w.size-1;
		return;
	case WaveAll: s.start=0; s.end=w.size-1; return;
	case WaveStartDown: if (s.start) --s.start; return;
	case WaveStartUp: if (s.start<s.end) ++s.start; return;
	case WaveEndDown: if (s.end>s.start) --s.end; return;
	case WaveEndUp: if (s.end<w.size-1) ++s.end; return;
	default: break;
	}
	MEDWave result=w;
	auto *first=result.points+std::min(s.start,w.size-1);
	auto *limit=result.points+std::min(s.end+1,w.size);
	if (a>=WaveSine && a<=WaveZero) result.generate(MEDWave::Shape(a-WaveSine),noiseSeed);
	else switch (a) {
	case WaveCopyRight:
		if (!s.waves[0].size) return;
		result=s.waves[0];
		break;
	case WaveCopyLeft: case WaveExchange:
		if (w.size!=s.waves[1].size) { message("The two waves must have equal lengths."); return; }
		result=s.waves[1];
		break;
	case WaveAdd: case WaveMix: result.mix(s.waves[1],a==WaveAdd); break;
	case WaveUndo:
		if (undoSide<0) return;
		result=beforeWave;
		break;
	case WaveDraw: case WaveDrawRight: {
		const int x=input&127,level=124-4*(input>>8);
		if (x>=w.size) return;
		if (s.line && anchor>=0 && anchor<w.size) result.line(anchor,x,level);
		else result.points[x]=s.blend ? (level+result.points[x])>>1 : level;
		anchor=x;
		break;
	}
	case WaveCut: case WaveCopy:
		if (right) return;
		s.waves[1].copyRange(w,s.start,s.end);
		editor.workWave=s.waves[1];
		if (a==WaveCopy) return;
		// A fixed-size MED wave keeps its loop length.
		std::fill(first,limit,0);
		break;
	case WavePaste:
		if (right) return;
		result.paste(s.waves[1],s.start);
		break;
	case WaveVolume: result.volume(s.start,s.end,input); break;
	case WaveStretch:
		if (!result.stretch(s.start,input)) return;
		s.start+=input;
		s.end=s.start;
		break;
	case WaveClear: std::fill(first,limit,0); break;
	case WaveDouble: result.doubleCycle(s.start,s.end); break;
	case WaveReverse: std::reverse(first,limit); break;
	case WaveRotateLeft: std::rotate(first,first+1,limit); break;
	case WaveRotateRight: std::rotate(first,limit-1,limit); break;
	default: return;
	}
	if (!right && !editor.setMEDWave(instrument,base,s.index,result)) return;
	if (a==WaveExchange) s.waves[1]=w;
	beforeWave=w;
	undoSide=right;
	w=result;
	if (right || a==WaveExchange) editor.workWave=s.waves[1];
	if (s.end>=s.waves[s.right].size) { s.start=0; s.end=s.waves[s.right].size-1; }
}

LiveSynthController::Result LiveSynthController::command(ModuleEditor &editor,SynthView &s,
	bool entry,Action a,int input,bool approved)
{
	if (!s.count || instrument!=editor.getCurrentInstrumentIndex()) return {};
	if (a==WaveReset && !s.hybrid && !approved)
		return {"Clear all waves and reset both synth tables?",nullptr};
	notice=nullptr;
	apply(editor,s,entry,a,input);
	return {nullptr,notice};
}

bool MEDTablePanel::drawPoint(TrackerUIUpdates &ui,int point)
{
	if (page!=Wave || point<0 || (point>>8)>=64 ||
	    (point&255)>=view.waves[view.right].size) return false;
	const bool undo=controller.canUndo();
	controller.command(doc,view,entry,view.right ? WaveDrawRight : WaveDraw,point);
	if (!undo && controller.canUndo()) ui.setEnabled(WaveUndo,true);
	return true;
}

const char *MEDTablePanel::handle(TrackerUIUpdates &ui,Action action,const char *text,bool approved)
{
	if (!view.count) return nullptr;
	if (action==SynthWavePage || action==SynthBankPage || action==ToggleEntry) {
		if (action==ToggleEntry) entry=!entry;
		else if (action==SynthBankPage) page=Bank;
		else page=page==Wave ? Tables : Wave;
		update(ui);
		return nullptr;
	}
	int input=0;
	const Action field=MEDTableDialog::field(action);
	if (field!=None) {
		action=field;
		const char *error=nullptr;
		if (!SynthView::numeric(text,input)) error="Enter a number";
		else if (field==WaveIndex && (input<0 || input>=view.count)) error="No such wave";
		else if (field==WaveLength && !SynthView::waveLength(input)) error="Length 2-128";
		else if (field==WaveStretch && (view.start+input<0 || view.start+input>=view.waves[view.right].size))
			error="Outside wave";
		if (error) { update(ui,error); return nullptr; }
	}
	if (action>=SynthCell && action<=SynthCellLast)
		action=SynthView::cell(action-SynthCell,input);
	if (action>=SynthDigit && action<=SynthDigitLast && view.field==SynthCommand)
		action=Action(SynthOpcode+action-SynthDigit);
	auto result=controller.command(doc,view,entry,action,input,approved);
	if (!result.question) update(ui,result.notice);
	return result.question;
}
