#include "SynthEditorModel.h"
#include "MEDTableEditor.h"
#include "ModuleEditor.h"
#include "SampleEditor.h"
#include "FilterParameters.h"
#include <cstdio>
#include <algorithm>
#include <new>

static_assert(SynthEditorModel::MEDVolume==SYNTH_LAST+1,"Update the editor's generator list");
static_assert(SYN_PARAMS_MAX<=32,"Update the parameter storage");

const char *SynthEditorModel::label(int mode)
{
	static const char *labels[]={"MilkySynth FM","MilkySynth Cycle","MilkySynth Sonant","MilkySynth UNZ",
	                             "MED volume table","MED waveform table"};
	return mode>=0 && mode<ModeCount ? labels[mode] : "";
}

SynthEditorModel::SynthEditorModel(ModuleEditor &doc) :
	module(doc),editor(*doc.getSampleEditor()),selected(FM),current(0),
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

int SynthEditorModel::pages() const
{
	if (live()) return (128+BytesPerPage-1)/BytesPerPage;
	return (editor.getSynth()->generator(selected).nparams-1+Rows-1)/Rows;
}

void SynthEditorModel::select(int mode)
{
	if (mode<0 || mode>=ModeCount) return;
	selected=mode;
	current=0;
}

void SynthEditorModel::selectMED(MEDProgram::Type type)
{
	requested=type;
	select(MEDVolume);
}

void SynthEditorModel::turn(int delta)
{
	current=std::max(0,std::min(pages()-1,current+delta));
}

SynthEditorModel::Field SynthEditorModel::field(int row) const
{
	Field f={};
	if (row<0 || row>=Rows) return f;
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
	if (!*f.name || value<f.min || value>f.max) return;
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

void SynthEditorModel::describe(char *text,unsigned size) const
{
	if (live())
		snprintf(text,size,"MED %s  /  %u wave%s  /  %d of %d",
			requested==MEDProgram::Type::Hybrid ? "live hybrid" :
			requested==MEDProgram::Type::Synth ? "live synth" : "live playback",
			waves,waves==1?"":"s",current+1,pages());
	else
		snprintf(text,size,"Generate PCM sample  /  %d of %d",current+1,pages());
}

const char *SynthEditorModel::apply()
{
	TXMSample *sample=editor.getSample();
	if (!sample || module.getCurrentInstrumentIndex()!=instrument) return "Select an instrument first.";
	if (live()) {
		if (!sample->sample || !sample->samplen) return "Generate or load wave zero first.";
		if (!module.setMEDProgram(instrument,*sample,tables[0],tables[1],hold,decay,requested))
			return requested==MEDProgram::Type::Synth ?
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
