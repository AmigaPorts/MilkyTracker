#ifndef MILKYTRACKER_SYNTH_EDITOR_MODEL_H
#define MILKYTRACKER_SYNTH_EDITOR_MODEL_H

#include "MEDSynth.h"
class ModuleEditor;
class SampleEditor;

// One editor for both toolkits. Parameter edits stay in this document until
// Apply. MED table bytes never go through MilkySynth's sample-name presets.
class SynthEditorModel
{
public:
	enum { Rows=10, BytesPerPage=6 };
	enum Mode { FM, Cycle, Sonant, Unz, MEDVolume, MEDWaveform, ModeCount };
	struct Field {
		char name[48];
		int min,max,value;
		bool hex;
	};
	explicit SynthEditorModel(ModuleEditor &module);
	static const char *label(int mode);
	int mode() const { return selected; }
	int page() const { return current; }
	int pages() const;
	bool live() const { return selected>=MEDVolume; }
	void select(int mode);
	void selectMED(MEDProgram::Type type);
	void turn(int delta);
	Field field(int row) const;
	void change(int row,int value);
	const char *apply();
	void describe(char *text,unsigned size) const;
private:
	ModuleEditor &module;
	SampleEditor &editor;
	int selected,current,instrument;
	int values[MEDVolume][32];
	MEDProgram::Table tables[2];
	unsigned hold,decay,waves;
	bool existing;
	MEDProgram::Type requested=MEDProgram::Type::Automatic;
};
#endif
