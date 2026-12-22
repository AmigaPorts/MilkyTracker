#ifndef MILKYTRACKER_DIALOG_INSTRUMENT_SYNTH_H
#define MILKYTRACKER_DIALOG_INSTRUMENT_SYNTH_H
#include "DialogBase.h"
#include "SynthEditorModel.h"

class DialogInstrumentSynth : public PPDialogBase
{
	SynthEditorModel model;
	class PPStaticText *status,*mode;
	class PPSlider *sliders[SynthEditorModel::Rows];
	class PPStaticText *labels[SynthEditorModel::Rows],*values[SynthEditorModel::Rows];
	void refresh();
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override;
public:
	DialogInstrumentSynth(PPScreen *screen,DialogResponder *responder,ModuleEditor &module,PlayerMaster &master);
};
#endif
