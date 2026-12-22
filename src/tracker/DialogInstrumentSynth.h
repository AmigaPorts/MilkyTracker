#ifndef MILKYTRACKER_DIALOG_INSTRUMENT_SYNTH_H
#define MILKYTRACKER_DIALOG_INSTRUMENT_SYNTH_H
#include "DialogBase.h"
#include "TrackerActions.h"
#include "SynthEditorModel.h"

class DialogInstrumentSynth : public PPDialogBase
{
	SynthEditorModel model;
	using Messages=MEDMessageEditor;
	using Map=MEDMapEditor;
	enum { MessageItem=MESSAGEBOX_CONTROL_USER1+70, MapItem=MessageItem+Messages::Items };
	class PPButton *mapButtons[Map::Buttons]={};
	class PPControl *items[Messages::Items]={};
	class FilePicker;
	std::unique_ptr<FilePicker> picker;
	class PPUIMEDBrowser *browser=nullptr;
	class PPControl *grid=nullptr;
	PPSystemString overwritePath;
	const char *transferFile(int action,const PPSystemString &path,bool confirmed);
	const char *editorFile(int action);
	void createMessageControls();
	const char *readMessages(bool leaving);
	class PPStaticText *status,*mode;
	class PPSlider *sliders[SynthEditorModel::Rows];
	class PPStaticText *labels[SynthEditorModel::Rows],*values[SynthEditorModel::Rows];
	void refresh();
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override;
public:
	~DialogInstrumentSynth() override;
	void useFilePage(PPControl *pattern,PPUIMEDBrowser *files) { grid=pattern; browser=files; }
	void show(bool visible=true) override;
	DialogInstrumentSynth(PPScreen *screen,DialogResponder *responder,ModuleEditor &module,PlayerMaster &master,
	                      TrackerActions::Action action=TrackerActions::SynthEditor);
};
#endif
