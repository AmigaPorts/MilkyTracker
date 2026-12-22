#include "DialogInstrumentSynth.h"
#include "Screen.h"
#include "Button.h"
#include "StaticText.h"
#include "MessageBoxContainer.h"
#include "Slider.h"
#include "ListBox.h"
#include "PPSavePanel.h"
#include <cstdio>

DialogInstrumentSynth::DialogInstrumentSynth(PPScreen *screen,DialogResponder *responder,ModuleEditor &module,PlayerMaster &master,TrackerActions::Action action)
	: model(module,master)
{
	if (action==TrackerActions::MEDSynth) model.selectMED(MEDProgram::Type::Synth);
	if (action==TrackerActions::MEDHybrid) model.selectMED(MEDProgram::Type::Hybrid);
	if (action==TrackerActions::MessageEditor) model.select(SynthEditorModel::MidiMessages);
	initDialog(screen,responder,PP_DEFAULT_ID,"Instrument synth",320,229,26,"Apply","Cancel");
	auto *box=getMessageBoxContainer();
	int x=box->getLocation().x+8, y=box->getLocation().y+22;
	const char *buttons[]={"<",">","Prev","Next"};
	const int left[]={0,180,212,258};
	for (int i=0;i<4;++i) {
		auto *b=new PPButton(MESSAGEBOX_BUTTON_KEYS_BASE+i,screen,this,PPPoint(x+left[i],y),PPSize(i<2?20:44,12));
		b->setText(buttons[i]);
		box->addControl(b);
	}
	box->addControl(mode=new PPStaticText(MESSAGEBOX_STATICTEXT_USER1,screen,this,PPPoint(x+26,y+2),"",true));
	box->addControl(status=new PPStaticText(MESSAGEBOX_STATICTEXT_USER2,screen,this,PPPoint(x,y+17),"",true));
	y+=31;
	for (int i=0;i<SynthEditorModel::Rows;++i,y+=14) {
		labels[i]=new PPStaticText(MESSAGEBOX_CONTROL_USER1+20+i,screen,this,PPPoint(x,y+2),"",true);
		sliders[i]=new PPSlider(MESSAGEBOX_CONTROL_USER1+i,screen,this,PPPoint(x+130,y),135,true,false);
		sliders[i]->setBarSize(8192);
		values[i]=new PPStaticText(MESSAGEBOX_CONTROL_USER1+40+i,screen,this,PPPoint(x+270,y+2),"",true);
		box->addControl(labels[i]);
		box->addControl(sliders[i]);
		box->addControl(values[i]);
	}
	refresh();
}

void DialogInstrumentSynth::createMessageControls()
{
	auto *box=getMessageBoxContainer();
	for (const auto &spec:Messages::layout()) {
		int i=spec.id;
		int id=MessageItem+i;
		PPPoint pos(box->getLocation().x+8+spec.x,box->getLocation().y+53+spec.y*15);
		PPSize size(spec.width,13);
		if (i<Messages::Fields) {
			auto *field=new PPListBox(id,parentScreen,this,pos,size,true,true,false);
			field->showSelection(false);
			field->setSingleButtonClickEdit(true);
			field->setBorderColor(box->getColor());
			field->setMaxEditSize(spec.limit);
			if (i>=Messages::Hex) field->setFont(PPFont::getFont(PPFont::FONT_TINY));
			field->addItem("");
			items[i]=field;
		} else if (i<Messages::NumberLabel) {
			auto *button=new PPButton(id,parentScreen,this,pos,size);
			button->setText(spec.label);
			items[i]=button;
		} else {
			pos.y+=2;
			items[i]=new PPStaticText(id,parentScreen,this,pos,spec.label,true);
		}
		box->addControl(items[i]);
	}
}

const char *DialogInstrumentSynth::readMessages(bool leaving)
{
	const char *fields[Messages::Fields];
	for (int i=0;i<Messages::Fields;++i) {
		auto *field=static_cast<PPListBox *>(items[i]);
		fields[i]=field->getItem(0).getStrBuffer();
	}
	const char *error=model.messageEditor()->read(fields);
	return !error && leaving ? model.leaveError() : error;
}

const char *DialogInstrumentSynth::editorFile(int action)
{
	auto *map=model.mapEditor();
	const bool save=map ? action==Map::Save : action==Messages::SaveFile;
	PPSystemString path;
	if (save && overwritePath.length()) {
		path=overwritePath;
		overwritePath="";
	} else {
		std::unique_ptr<PPOpenPanel> panel;
		if (map && save) panel.reset(new PPSavePanel(parentScreen,"Save input map","Input.map"));
		else if (map) panel.reset(new PPOpenPanel(parentScreen,"Load input map"));
		else if (save) panel.reset(new PPSavePanel(parentScreen,"Save MIDI message","Message.msg"));
		else panel.reset(new PPOpenPanel(parentScreen,"Load MIDI message"));
		if (map) panel->addExtension("map","OctaMED input map");
		else panel->addExtension("msg","OctaMED MIDI message");
		auto result=panel->runModal();
		// Platforms using an in-app chooser replace the current modal.
		if (parentScreen->getModalControl()!=getMessageBoxContainer()) show(true);
		if (result!=PPModalDialog::ReturnCodeOK) return nullptr;
		path=panel->getFileName();
		if (!path.length()) return nullptr;
		if (save && XMFile::exists(path.getStrBuffer())) {
			overwritePath=path;
			return "File exists. Press Overwrite to replace it.";
		}
	}
	if (map) return map->transfer(save,path.getStrBuffer());
	const char *error=model.messageEditor()->transfer(action,path.getStrBuffer());
	return error ? error : save ? "MIDI message saved." : nullptr;
}

void DialogInstrumentSynth::show(bool visible)
{
	if (!visible) model.cancelCapture();
	PPDialogBase::show(visible);
}

void DialogInstrumentSynth::refresh()
{
	char text[80];
	mode->setText(model.label(model.mode()));
	model.describe(text,sizeof(text));
	status->setText(text);
	status->setFont(PPFont::getFont(PPFont::FONT_TINY));
	auto *box=getMessageBoxContainer();
	for (int i=0;i<4;++i)
		box->getControlByID(MESSAGEBOX_BUTTON_KEYS_BASE+i)->enable(!model.capturing());
	box->getControlByID(PP_MESSAGEBOX_BUTTON_YES)->enable(!model.capturing());
	auto *map=model.mapEditor();
	if (map || mapButtons[0]) for (int i=0;i<Map::Buttons;++i) {
		auto *&button=mapButtons[i];
		if (!button) {
			auto pos=box->getLocation();
			pos.x+=8+i%Map::Columns*76;
			pos.y+=53+(SynthEditorModel::Rows-Map::Rows+i/Map::Columns)*14;
			button=new PPButton(MapItem+i,parentScreen,this,pos,PPSize(74,13));
			box->addControl(button);
		}
		button->show(map!=nullptr);
		if (!map) continue;
		button->enable(map->enabled(i));
		button->setText(i==Map::Save && overwritePath.length() ? "Overwrite" : map->label(i));
	}
	auto *messages=model.messageEditor();
	if (messages && !items[0]) createMessageControls();
	if (messages) static_cast<PPButton *>(items[Messages::SaveFile])->setText(overwritePath.length()?"Overwrite":"Save MSG");
	if (items[0]) for (int i=0;i<Messages::Items;++i) {
		items[i]->show(messages!=nullptr);
		if (!messages) continue;
		if (i<Messages::NumberLabel) items[i]->enable(messages->enabled(i));
		if (const char *label=messages->buttonText(i)) static_cast<PPButton *>(items[i])->setText(label);
		if (i<Messages::Fields || i>=Messages::Address) {
			messages->format(i,text,sizeof(text));
			if (i<Messages::Fields) static_cast<PPListBox *>(items[i])->updateItem(0,text);
			else static_cast<PPStaticText *>(items[i])->setText(text);
		}
	}
	for (int i=0;i<SynthEditorModel::Rows;++i) {
		bool visible=!messages && (!map || i<SynthEditorModel::Rows-Map::Rows);
		labels[i]->show(visible);
		values[i]->show(visible);
		auto f=model.field(i);
		labels[i]->setText(f.name);
		labels[i]->setFont(PPFont::getFont(strlen(f.name)>15 ? PPFont::FONT_TINY : PPFont::FONT_SYSTEM));
		sliders[i]->show(*f.name && f.min<f.max);
		if (*f.name) {
			if (f.min<f.max) {
				sliders[i]->setMinValue(f.min);
				sliders[i]->setMaxValue(f.max);
				sliders[i]->setCurrentValue(f.value);
			}
			snprintf(text,sizeof(text),f.hex?"%02X":"%d",f.value);
			values[i]->setText(text);
		} else values[i]->setText("");
	}
}

pp_int32 DialogInstrumentSynth::handleEvent(PPObject *sender,PPEvent *event)
{
	if (event->getID()==eTimer && model.captureComplete()) {
		refresh();
		parentScreen->paintControl(getMessageBoxContainer());
	} else if (event->getID()==eTimer && model.statusChanged()) {
		char text[80];
		model.describe(text,sizeof(text));
		status->setText(text);
		parentScreen->paintControl(getMessageBoxContainer());
	}
	if (event->getID()!=eCommand && event->getID()!=eValueChanged)
		return PPDialogBase::handleEvent(sender,event);
	const int id=static_cast<PPControl *>(sender)->getID();
	const char *notice=nullptr;
	auto *map=model.mapEditor();
	if (overwritePath.length() && id!=(map ? MapItem+Map::Save : MessageItem+Messages::SaveFile)) {
		overwritePath="";
		if (map) mapButtons[Map::Save]->setText(map->label(Map::Save));
		else static_cast<PPButton *>(items[Messages::SaveFile])->setText("Save MSG");
	}
	if (model.messageEditor()) {
		const bool header=id>=MESSAGEBOX_BUTTON_KEYS_BASE && id<MESSAGEBOX_BUTTON_KEYS_BASE+4;
		const bool action=id>=MessageItem+Messages::Fields && id<MessageItem+Messages::NumberLabel;
		if (!header && !action && event->getID()!=eValueChanged && id!=PP_MESSAGEBOX_BUTTON_YES)
			return PPDialogBase::handleEvent(sender,event);
		if (const char *error=readMessages(header && id<MESSAGEBOX_BUTTON_KEYS_BASE+2)) {
			status->setText(error);
			parentScreen->paintControl(getMessageBoxContainer());
			return 0;
		}
	}
	if (event->getID()==eValueChanged) {
		const int row=id-MESSAGEBOX_CONTROL_USER1;
		if (row>=0 && row<SynthEditorModel::Rows) model.change(row,sliders[row]->getCurrentValue());
	} else if (map && id>=MapItem && id<MapItem+Map::Buttons) {
		int item=id-MapItem;
		if (item==Map::Save || item==Map::Load) notice=editorFile(item);
		else map->action(item);
	} else if (id>=MessageItem+Messages::Fields && id<MessageItem+Messages::NumberLabel && model.messageEditor()) {
		if (id>=MessageItem+Messages::LoadNew) notice=editorFile(id-MessageItem);
		else model.messageAction(id-MessageItem);
	} else if (id>=MESSAGEBOX_BUTTON_KEYS_BASE && id<MESSAGEBOX_BUTTON_KEYS_BASE+4) {
		const int b=id-MESSAGEBOX_BUTTON_KEYS_BASE;
		if (b<2 && model.leaveError()) notice=model.leaveError();
		else if (b<2) model.select((model.mode()+SynthEditorModel::ModeCount+(b?1:-1))%SynthEditorModel::ModeCount);
		else model.turn(b==2?-1:1);
	} else if (id==PP_MESSAGEBOX_BUTTON_YES) {
		const char *error=model.apply();
		if (!error) return PPDialogBase::handleEvent(sender,event);
		status->setText(error);
		parentScreen->paintControl(getMessageBoxContainer());
		return 0;
	} else return PPDialogBase::handleEvent(sender,event);
	refresh();
	if (notice) status->setText(notice);
	parentScreen->paintControl(getMessageBoxContainer());
	return 0;
}
