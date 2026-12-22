#ifndef MILKYTRACKER_SYNTH_EDITOR_MODEL_H
#define MILKYTRACKER_SYNTH_EDITOR_MODEL_H

#include "MEDSynth.h"
#include "MidiRoute.h"
#include "MEDMessageEditor.h"
#include "MEDMapEditor.h"
class ModuleEditor;
class SampleEditor;
class PlayerMaster;
struct TXMSample;

// One editor for both toolkits. Parameter edits stay in this document until
// Apply. MED table bytes never go through MilkySynth's sample-name presets.
class SynthEditorModel
{
public:
	enum { Rows=10, BytesPerPage=6 };
	enum Mode { FM, Cycle, Sonant, Unz, MEDVolume, MEDWaveform, TableTools, BankTools, RangeTools, ShapeTools, InstrumentType, MidiRouting,
#ifdef MILKY_MIDI
		MidiSync,
#endif
#ifdef MILKY_LINK
		LinkSync,
#endif
		InputMap, MidiMessages, ModeCount };
	struct Field {
		char name[48];
		int min,max,value;
		bool hex;
	};
	SynthEditorModel(ModuleEditor &module,PlayerMaster &master);
	~SynthEditorModel();
	static const char *label(int mode);
	bool capturing() const { return messages && messages->capture(); }
	void messageAction(int id);
	void cancelCapture();
	bool captureComplete();
	int mode() const { return selected; }
	int page() const { return messages ? int(messages->page()) : current; }
	MEDMapEditor *mapEditor() const { return map.get(); }
	MEDMessageEditor *messageEditor() const { return messages.get(); }
	const char *leaveError() const
	{
		if (capturing()) return "Stop capture first.";
		if (map && map->changed()) return "Apply or cancel your map edits first.";
		return messages && messages->changed() ? "Apply or cancel your MIDI edits first." : nullptr;
	}
	int pages() const;
	bool waveTools() const { return selected>=BankTools && selected<=ShapeTools; }
	bool live() const { return selected>=MEDVolume; }
	void select(int mode);
	void selectMED(MEDProgram::Type type);
	void turn(int delta);
	Field field(int row) const;
	void change(int row,int value);
	const char *apply();
	void describe(char *text,unsigned size);
	bool statusChanged() const;
private:
	const char *toolName() const;
	const TXMSample *wave(int index) const;
	void selectWave(int index);
	Field toolField(int row) const;
	const char *applyTool(TXMSample &base);
	std::unique_ptr<MEDMapEditor> map;
	std::unique_ptr<MEDMessageEditor> messages;
	const char *captureError=nullptr;
	unsigned displayedBytes=0;
	void endCapture(bool keep);
	ModuleEditor &module;
	PlayerMaster &master;
	SampleEditor &editor;
	int selected,current,instrument;
	int values[MEDVolume][32];
	MEDProgram::Table tables[2];
	unsigned hold,decay,waves;
	MidiRoute midi={};
#ifdef MILKY_MIDI
	int syncIn=0,clockDiv=0;
	bool sendDumps=false;
#ifdef MILKY_DESKTOP_MIDI
	bool ports=false;
#endif
#endif
#ifdef MILKY_LINK
	bool linkIn=false,linkReceive=false,linkSend=false,linkCreate=false;
	unsigned sendBpm=0,displayedBpm=0,displayedPeers=0;
	unsigned linkRate() const;
#endif
	bool existing;
	bool resetArmed=false;
	int waveIndex=0,otherWave=0,waveLength=0,first=0,last=0;
	int volume=100,stretch=0,level=0,tableRow=0;
	MEDProgram::Type requested=MEDProgram::Type::Automatic;
};
#endif
