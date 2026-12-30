#include "SynthEditorModel.h"
#include "MEDTableEditor.h"
#include "MEDWaveEditor.h"
#include "MEDWaveBank.h"
#include "PlayerMaster.h"
#ifdef MILKY_LINK
#include "TrackerLink.h"
#endif
#ifdef MILKY_MIDI
#include "MidiStream.h"
#ifdef MILKY_CAMD
#include "amiga/AmigaMIDI.h"
using MidiBackend=AmigaMIDI;
#else
#include "DesktopMIDI.h"
namespace MidiBackend=DesktopMIDI;
#endif
#endif
#include "PPSystem.h"
#include "ModuleEditor.h"
#include "SampleEditor.h"
#include "FilterParameters.h"
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <new>

namespace {
enum BankTool { ResizeWave,InsertHere,AppendWave,DeleteHere,DeleteLast,Interpolate,ClearBank,BankCount };
enum RangeTool { ChangeVolume,StretchWave,DrawLine,ReverseRange,DoubleRange,ClearRange,
                 RotateLeft,RotateRight,CopyFrom,MixFrom,AddFrom,RangeCount };
enum WorkTool { PasteWork,ReplaceWork,MixWork,AddWork,ExchangeWork,CopyToWork,WorkCount };
enum TableTool { InsertVolume,RemoveVolume,InsertWave,RemoveWave,FillTransition,TableCount };
}

static_assert(SynthEditorModel::MEDVolume==SYNTH_LAST+1,"Update the editor's generator list");
static_assert(SYN_PARAMS_MAX<=32,"Update the parameter storage");

const char *SynthEditorModel::label(int mode)
{
	static const char *labels[]={"MilkySynth FM","MilkySynth Cycle","MilkySynth Sonant","MilkySynth UNZ",
	                             "MED volume table","MED waveform table","MED table tools",
	                             "MED wave bank","MED wave tools","MED work wave","MED wave shapes","MED instrument type","MIDI routing"
#ifdef MILKY_MIDI
	                             ,"MIDI sync"
#endif
#ifdef MILKY_LINK
	                             ,"Ableton Link"
#endif
	                             ,"Input map","MIDI messages"
	};
	return mode>=0 && mode<ModeCount ? labels[mode] : "";
}

SynthEditorModel::SynthEditorModel(ModuleEditor &doc,PlayerMaster &audio) :
	module(doc),master(audio),editor(*doc.getSampleEditor()),selected(FM),current(0),
	instrument(doc.getCurrentInstrumentIndex()),values(),tables(),hold(0),decay(0),waves(1),existing(false)
{
	Synth &s=*editor.getSynth();
	TXMSample *sample=editor.getSample();
	XModule &m=*doc.getModule();
	const MEDProgram *program=m.medBank && sample ? m.medBank->find(instrument+1,*sample) : NULL;
	if (program) {
		existing=true;
		selected=MEDVolume;
		tables[0]=program->volume;
		tables[1]=program->waveform;
		hold=program->hold;
		decay=program->decay;
		waves=program->count;
		selectWave(program->hybrid && waves>1 ? 1 : 0);
	} else {
		for (auto &t:tables) {
			t.length=2;
			t.speed=1;
			t.bytes[1]=0xff;
		}
		tables[0].bytes[0]=64;
		if (sample) {
			if (instrument>=0 && instrument<63 && sample->venvnum && sample->venvnum<=m.numVEnvs) {
				const auto &gate=m.header.med.sampleGate[instrument];
				if (gate.matches(m.venvs[sample->venvnum-1])) {
					hold=gate.hold;
					decay=gate.decay;
				}
			}
			char preset[MP_MAXTEXT+1]={};
			memcpy(preset,sample->name,MP_MAXTEXT);
			if (s.ASCIISynthImport(PPString(preset))) selected=int(s.getParam(0).value);
		}
	}
	for (int i=0;i<MEDVolume;++i) {
		auto &generator=s.generator(i);
		values[i][0]=i;
		for (int j=1;j<generator.nparams;++j) {
			const auto &p=generator.param[j];
			values[i][j]=std::max(p.min,std::min(p.max,int(p.value)));
		}
	}
}

SynthEditorModel::~SynthEditorModel()
{
	cancelCapture();
}

void SynthEditorModel::endCapture(bool keep)
{
	if (!capturing()) return;
#ifdef MILKY_MIDI
	MidiBackend::endCapture(*messages->capture());
#endif
	captureError=messages->endCapture(keep);
}

void SynthEditorModel::cancelCapture()
{
	endCapture(false);
}

bool SynthEditorModel::captureComplete()
{
	if (!capturing() || !messages->capture()->finished()) return false;
	endCapture(true);
	return true;
}

void SynthEditorModel::messageAction(int id)
{
	if (!messages || !messages->enabled(id)) return;
	captureError=nullptr;
	if (id!=MEDMessageEditor::Capture) {
		messages->action(id);
		return;
	}
	if (capturing()) {
		endCapture(true);
		return;
	}
#ifdef MILKY_MIDI
	auto *buffer=messages->beginCapture();
	if (!buffer) return;
	captureError=MidiBackend::beginCapture(*buffer);
	if (captureError) messages->endCapture(false);
#endif
}

const char *SynthEditorModel::toolName() const
{
	static const char *bank[BankCount]={"Resize wave","Insert here","Add last","Delete here",
		"Delete last","Interpolate waves","Reset bank and tables"};
	static const char *range[RangeCount]={"Scale volume","Stretch","Draw line","Reverse","Double",
		"Clear range","Rotate left","Rotate right","Copy from wave","Mix with wave","Add wave"};
	static const char *work[WorkCount]={"Paste at start","Replace wave","Mix","Add","Exchange","Copy to work"};
	static const char *shapes[]={"Sine","Ramp down","Triangle","Ramp up","Square","Noise","Silence"};
	static const char *commands[TableCount]={"Insert volume byte","Delete volume byte",
		"Insert waveform byte","Delete waveform byte","Generate transition"};
	switch (selected) {
	case TableTools: return commands[current];
	case BankTools: return bank[current];
	case RangeTools: return range[current];
	case WorkWave: return work[current];
	case ShapeTools: return shapes[current];
	case InstrumentType: return current ? "Hybrid (PCM wave 0)" : "Synth (looped wave 0)";
	default: return "";
	}
}

const TXMSample *SynthEditorModel::wave(int index) const
{
	auto *base=editor.getSample();
	auto &m=*module.getModule();
	auto *p=m.medBank && base ? m.medBank->find(instrument+1,*base) : NULL;
	if (!p || (p->hybrid && !index)) return NULL;
	auto *w=p->wave(*base,index);
	return w && MEDWaveBank::editable(*w) ? w : NULL;
}

void SynthEditorModel::selectWave(int index)
{
	waveIndex=index;
	const auto *w=wave(index);
	waveLength=w ? w->samplen : 0;
	first=0;
	last=std::max(0,waveLength-1);
	otherWave=waves-1;
}

SynthEditorModel::Field SynthEditorModel::toolField(int row) const
{
	if (map) {
		if (!map->exists()) return {};
		if (!row) return {"Input key",0,127,map->key,false};
		const auto &e=map->entry();
		if (row==1) return {"Function",0,MEDInputMap::LastRow,e.function,false};
		if (row>5 || e.function!=MEDInputMap::Note) return {};
		int i=row-2;
		const char *names[]={"Note","Instrument","MED command","Parameter"};
		const int maximum[]={128,63,255,255};
		Field f={};
		snprintf(f.name,sizeof(f.name),"%s%s",map->masks?"Keep ":"",names[i]);
		f.value=map->masks ? e.keep[i] : e.data[i];
		f.max=map->masks ? 255 : std::max(maximum[i],f.value);
		f.hex=map->masks || i>=2;
		return f;
	}
	if (midiPage) {
		if (row>=midiPage->count()) return {};
		const auto &source=midiPage->field(row);
		Field f={};
		if (auto labels=midiPage->choices(row))
			std::snprintf(f.name,sizeof(f.name),"%s %s",source.label,labels[source.value]);
		else std::snprintf(f.name,sizeof(f.name),"%s",source.label);
		f.max=source.range.max;
		f.value=source.value;
		return f;
	}
	if (!existing || selected==InstrumentType) return {};
	if (selected==TableTools)
		return !row ? Field{"Table address",0,127,tableRow,true} : Field{};
	if (!row) return {"Wave",0,int(waves)-1,waveIndex,false};
	if (selected==BankTools && row==1) {
		if (current==ResizeWave && waveLength) return {"Length (bytes)",2,128,waveLength,false};
		if (current==Interpolate) return {"Other endpoint",0,int(waves)-1,otherWave,false};
	}
	if (!waveLength) return {};
	if (selected==WorkWave) {
		if (row==1 && (current==PasteWork || current==CopyToWork)) return {"Start",0,waveLength-1,first,false};
		if (row==2 && current==CopyToWork) return {"End",0,waveLength-1,last,false};
		return {};
	}
	if (selected!=RangeTools) return {};
	if (current>=CopyFrom)
		return row==1 ? Field{"Source wave",0,int(waves)-1,otherWave,false} : Field{};
	if (row==1) return {"Start",0,waveLength-1,first,false};
	if (row==2 && current!=StretchWave) return {"End",0,waveLength-1,last,false};
	if (row==3) {
		if (current==ChangeVolume) return {"Percent",-999,999,volume,false};
		if (current==StretchWave) return {"Point offset",-127,127,stretch,false};
		if (current==DrawLine) return {"End level",-128,127,level,false};
	}
	return {};
}

int SynthEditorModel::pages() const
{
	if (map) return map->exists() ? MEDInputMap::Keys : 1;
	if (messages) return messages->pages();
	if (selected>=MidiRouting) return 1;
	if (selected==InstrumentType) return 2;
	if (selected==BankTools) return BankCount;
	if (selected==RangeTools) return RangeCount;
	if (selected==WorkWave) return WorkCount;
	if (selected==ShapeTools) return MEDWave::Zero+1;
	if (selected==TableTools) return TableCount;
	if (live()) return (128+BytesPerPage-1)/BytesPerPage;
	return (editor.getSynth()->generator(selected).nparams-1+Rows-1)/Rows;
}

void SynthEditorModel::select(int mode)
{
	if (mode<0 || mode>=ModeCount || leaveError()) return;
	captureError=nullptr;
	map.reset();
	if (mode==InputMap) map.reset(new MEDMapEditor(module.inputMap));
	messages.reset();
	if (mode==MidiMessages) {
#ifdef MILKY_MIDI
		constexpr bool canCapture=true;
#else
		constexpr bool canCapture=false;
#endif
		messages.reset(new MEDMessageEditor(module.getModule()->medDumps,canCapture));
	}
	resetArmed=false;
	selected=mode;
	midiPage.reset();
	if (mode==MidiRouting) midiPage.reset(new MidiPage(module,MidiPage::Instrument));
#ifdef MILKY_MIDI
	if (mode==MidiSync) midiPage.reset(new MidiPage(module,MidiPage::ClockOnly));
#endif
#ifdef MILKY_LINK
	if (mode==LinkSync) midiPage.reset(new MidiPage(module,MidiPage::LinkOnly));
#endif
	current=0;
	if (waveTools()) selectWave(waveIndex);
	if (selected==InstrumentType) {
		auto &m=*module.getModule();
		const auto *base=editor.getSample();
		auto *p=m.medBank && base ? m.medBank->find(instrument+1,*base) : NULL;
		current=p && p->hybrid;
	}
}

void SynthEditorModel::selectMED(MEDProgram::Type type)
{
	requested=type;
	select(MEDVolume);
}

void SynthEditorModel::turn(int delta)
{
	resetArmed=false;
	if (messages) return messages->turn(delta);
	current=std::max(0,std::min(pages()-1,current+delta));
	if (map) map->key=current;
}

SynthEditorModel::Field SynthEditorModel::field(int row) const
{
	Field f={};
	if (messages || row<0 || row>=Rows) return f;
	if (selected>=TableTools) return toolField(row);
	if (!live()) {
		int i=current*Rows+row+1;
		const auto &s=editor.getSynth()->generator(selected);
		if (i>=s.nparams) return f;
		const auto &p=s.param[i];
		snprintf(f.name,sizeof(f.name),"%s",p.name.getStrBuffer());
		f.min=p.min;
		f.max=p.max;
		f.value=values[selected][i];
		return f;
	}
	const MEDProgram::Table &t=tables[selected-MEDVolume];
	f.max=255;
	switch (row) {
	case 0: strcpy(f.name,"Length"); f.value=t.length; f.max=128; break;
	case 1: strcpy(f.name,"Speed"); f.value=t.speed; break;
	case 2: strcpy(f.name,"Hold"); f.value=hold; break;
	case 3: strcpy(f.name,"Decay jump"); f.value=decay; f.hex=true; break;
	default: {
		int offset=current*BytesPerPage+row-4;
		if (offset>=128) return Field();
		const char *symbol=offset<t.length ? MEDTableEditor::mnemonic(selected==MEDWaveform,t.bytes[offset]) : "unused";
		snprintf(f.name,sizeof(f.name),"%s %02X %s",selected==MEDVolume?"VOL":"WAV",offset,
		         symbol ? symbol : "");
		f.value=t.bytes[offset];
		f.hex=true;
		break;
	}
	}
	return f;
}

void SynthEditorModel::change(int row,int value)
{
	Field f=field(row);
	if (!*f.name || value<f.min || value>f.max || value==f.value) return;
	resetArmed=false;
	if (map) {
		map->change(row,value);
		current=map->key;
		return;
	}
	if (midiPage) { midiPage->change(row,value); return; }
	if (selected==TableTools) { tableRow=value; return; }
	if (waveTools()) {
		if (!row) selectWave(value);
		else if (selected==BankTools && current==ResizeWave) waveLength=value;
		else if (selected==BankTools || (selected==RangeTools && current>=CopyFrom)) otherWave=value;
		else if (row==1) first=value;
		else if (row==2) last=value;
		else if (current==ChangeVolume) volume=value;
		else if (current==StretchWave) stretch=value;
		else level=value;
		return;
	}
	if (!live()) {
		values[selected][current*Rows+row+1]=value;
		return;
	}
	auto &t=tables[selected-MEDVolume];
	switch (row) {
	case 0: t.length=value; break;
	case 1: t.speed=value; break;
	case 2: hold=value; break;
	case 3: decay=value; break;
	default: t.bytes[current*BytesPerPage+row-4]=value; break;
	}
}

bool SynthEditorModel::statusChanged() const
{
	if (capturing()) return displayedBytes!=messages->capture()->count();
	return midiPage && midiPage->statusChanged();
}

void SynthEditorModel::describe(char *text,unsigned size)
{
	if (capturing()) {
		displayedBytes=messages->capture()->count();
		snprintf(text,size,"Capturing MIDI: %u / %u bytes",displayedBytes,messages->capture()->limit());
		return;
	}
	if (captureError) {
		snprintf(text,size,"%s",captureError);
		captureError=nullptr;
		return;
	}
	if (messages) return messages->describe(text,size);
	if (map) {
		if (!map->exists()) snprintf(text,size,"New or Load MAP to assign keyboard and MIDI keys.");
		else {
			const auto &e=map->entry();
			if (e.function!=MEDInputMap::Note)
				snprintf(text,size,"Key %d   %s",map->key,MEDInputMap::label(e.function));
			else snprintf(text,size,"Key %d   Note   Keep %02X %02X %02X %02X",map->key,
			              e.keep[0],e.keep[1],e.keep[2],e.keep[3]);
		}
		return;
	}
	if (midiPage) return midiPage->describe(text,size);
	if (selected>=TableTools && selected!=InstrumentType && !existing)
		snprintf(text,size,"Apply a MED program first.");
	else if (selected==WorkWave)
		snprintf(text,size,"%s / %d bytes / %d of %d",toolName(),module.workWave.size,current+1,pages());
	else if (selected>=TableTools)
		snprintf(text,size,"%s  /  %d of %d",toolName(),current+1,pages());
	else if (live())
		snprintf(text,size,"MED %s  /  %u wave%s  /  %d of %d",
			requested==MEDProgram::Type::Hybrid ? "live hybrid" :
			requested==MEDProgram::Type::Synth ? "live synth" : "live playback",
			waves,waves==1?"":"s",current+1,pages());
	else
		snprintf(text,size,"Generate PCM sample  /  %d of %d",current+1,pages());
}

const char *SynthEditorModel::applyTool(TXMSample &base)
{
	if (!existing) return "Apply a MED program first.";
	if (selected==TableTools) {
		auto vol=tables[0],wav=tables[1];
		MEDTableEditor edit(vol,wav,current>=InsertWave);
		bool ok=current==FillTransition ? edit.transition(tableRow) :
			(current==InsertVolume || current==InsertWave) ? edit.insert(tableRow) : edit.remove(tableRow);
		if (!ok) return "Check table length and address.";
		if (!module.setMEDProgram(instrument,base,vol,wav,hold,decay,requested))
			return "Could not update the MED tables.";
		return NULL;
	}
	// Applying one wave operation must not discard edits on the table pages.
	auto &bank=module.getModule()->medBank;
	const auto *p=bank ? bank->find(instrument+1,base) : NULL;
	if (!p || p->count!=waves) return "Reopen the changed instrument.";
	if (hold!=p->hold || decay!=p->decay ||
	    std::memcmp(&tables[0],&p->volume,sizeof(p->volume)) ||
	    std::memcmp(&tables[1],&p->waveform,sizeof(p->waveform)))
		return "Apply the table edits first.";
	const auto *w=wave(waveIndex);
	if (selected==BankTools) {
		using Op=MEDWaveEdit;
		unsigned pos=waveIndex,arg=0;
		Op op;
		switch (current) {
		case InsertHere: case AppendWave:
			if (waves>=64) return "The bank already has 64 waves.";
			if (current==AppendWave) pos=waves;
			if (!w && (waveIndex || !pos)) return "Select an editable wave.";
			arg=w ? w->samplen : 128;
			op=Op::Insert;
			break;
		case DeleteHere: case DeleteLast:
			if (waves<2) return "Keep at least one wave.";
			if (current==DeleteLast) pos=waves-1;
			op=Op::Erase;
			break;
		case ResizeWave:
			if (!w) return "Select an editable wave.";
			arg=waveLength&~1;
			if (arg==w->samplen) return NULL;
			op=Op::Resize;
			break;
		case Interpolate:
			if (!w || !wave(otherWave) || std::abs(waveIndex-otherWave)<2)
				return "Leave a wave between endpoints.";
			arg=otherWave;
			op=Op::Transform;
			break;
		case ClearBank:
			if (!wave(0)) return "Hybrid PCM is protected.";
			if (!resetArmed) {
				resetArmed=true;
				return "Apply again to erase bank and tables.";
			}
			pos=0;
			op=Op::Reset;
			break;
		default: return "Select a bank operation.";
		}
		if (auto *player=module.getPlayerController()) player->stop();
		const bool running=master.isRunning();
		if (running && !master.stop(false)) return "Could not stop audio.";
		const bool ok=module.editMEDWaveBank(instrument,base,op,pos,arg);
		if (running && !master.start()) return "Audio restart failed.";
		return ok ? NULL : "Check wave type and bank size.";
	}
	if (!w && p->hybrid && !waveIndex)
		return waves==1 ? "Use MED wave bank > Add last." : "Select wave 1 or higher.";
	if (!w) return "Select an editable 8-bit wave.";
	MEDWave result={int(w->samplen),{}};
	std::copy_n(w->sample,result.size,result.points);
	if (selected==WorkWave) {
		auto &work=module.workWave;
		if (current==CopyToWork) {
			if (first>last || last>=result.size) return "Check the wave range.";
			work.copyRange(result,first,last);
			return NULL;
		}
		if (!work.size) return "Copy a range with R>SY first.";
		if (current==PasteWork) {
			if (first>=result.size) return "Wave length changed.";
			result.paste(work,first);
		} else if (current==MixWork || current==AddWork) {
			result.mix(work,current==AddWork);
		} else {
			if (work.size!=result.size) return "Use waves of equal length.";
			if (!module.setMEDWave(instrument,base,waveIndex,work)) return "Could not edit this wave.";
			if (current==ExchangeWork) work=result;
			return NULL;
		}
	} else if (selected==ShapeTools) {
		unsigned seed=PPGetTickCount();
		result.generate(MEDWave::Shape(current),seed);
	} else if (current>=CopyFrom) {
		const auto *src=wave(otherWave);
		if (!src) return "Select a source wave.";
		MEDWave source={int(src->samplen),{}};
		std::copy_n(src->sample,source.size,source.points);
		if (current==CopyFrom) {
			if (result.size!=source.size) return "Use waves of equal length.";
			result=source;
		} else result.mix(source,current==AddFrom);
	} else {
		if (first>=result.size || last>=result.size) return "Wave length changed.";
		if (first>last && current!=StretchWave) return "Start must precede end.";
		auto *begin=result.points+first,*end=result.points+last+1;
		switch (current) {
		case ChangeVolume: result.volume(first,last,volume); break;
		case StretchWave:
			if (!result.stretch(first,stretch)) return "Offset outside the wave.";
			break;
		case DrawLine: result.line(first,last,level); break;
		case ReverseRange: std::reverse(begin,end); break;
		case DoubleRange: result.doubleCycle(first,last); break;
		case ClearRange: std::fill(begin,end,0); break;
		case RotateLeft: std::rotate(begin,begin+1,end); break;
		case RotateRight: std::rotate(begin,end-1,end); break;
		}
	}
	return module.setMEDWave(instrument,base,waveIndex,result) ? NULL : "Could not edit this wave.";
}

const char *SynthEditorModel::apply()
{
	if (map) {
		if (map->changed()) map->publish(module.inputMap);
		return nullptr;
	}
	if (messages) {
		if (capturing()) return "Stop capture first.";
		module.applyMidiMessages(*messages);
		return nullptr;
	}
	if (midiPage) return midiPage->apply();
	if (module.getCurrentInstrumentIndex()!=instrument) return "Select an instrument first.";
	TXMSample *sample=editor.getSample();
	if (!sample) return "Select a sample first.";
	if (live()) {
		if (!sample->sample || !sample->samplen) return "Generate or load wave zero first.";
		if (selected>=TableTools && selected!=InstrumentType) return applyTool(*sample);
		auto type=selected==InstrumentType ? (current ? MEDProgram::Type::Hybrid : MEDProgram::Type::Synth) : requested;
		if (!module.setMEDProgram(instrument,*sample,tables[0],tables[1],hold,decay,type))
			return type==MEDProgram::Type::Synth ?
				"Use a fully looped even 8-bit wave or choose HYBRID." :
				"Use instrument 1-63 and its first mapped sample.";
		existing=true;
	} else {
		if (existing) return "Choose another sample to keep the MED program.";
		Synth &s=*editor.getSynth();
		s.selectSynth(selected);
		s.setSampleEditor(&editor);
		FilterParameters params(s.getMaxParam());
		for (int i=0;i<s.getMaxParam();++i)
			params.setParameter(i,FilterParameters::Parameter(float(values[selected][i])));
		editor.tool_synth(&params);
	}
	module.setChanged();
	return NULL;
}
