#include "DialogInstrumentSynth.h"
#include "Screen.h"
#include "Button.h"
#include "StaticText.h"
#include "MessageBoxContainer.h"
#include "Slider.h"
#include <cstdio>

DialogInstrumentSynth::DialogInstrumentSynth(PPScreen *screen,DialogResponder *responder,ModuleEditor &module,PlayerMaster &master)
	: model(module,master)
{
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

void DialogInstrumentSynth::refresh()
{
	char text[80];
	mode->setText(model.label(model.mode()));
	model.describe(text,sizeof(text));
	status->setText(text);
	status->setFont(PPFont::getFont(PPFont::FONT_TINY));
	for (int i=0;i<SynthEditorModel::Rows;++i) {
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
	if (event->getID()==eTimer && model.statusChanged()) {
		char text[80];
		model.describe(text,sizeof(text));
		status->setText(text);
		parentScreen->paintControl(getMessageBoxContainer());
	}
	if (event->getID()!=eCommand && event->getID()!=eValueChanged)
		return PPDialogBase::handleEvent(sender,event);
	const int id=static_cast<PPControl *>(sender)->getID();
	if (event->getID()==eValueChanged && id>=MESSAGEBOX_CONTROL_USER1 && id<MESSAGEBOX_CONTROL_USER1+SynthEditorModel::Rows) {
		const int row=id-MESSAGEBOX_CONTROL_USER1;
		model.change(row,sliders[row]->getCurrentValue());
	} else if (id>=MESSAGEBOX_BUTTON_KEYS_BASE && id<MESSAGEBOX_BUTTON_KEYS_BASE+4) {
		const int b=id-MESSAGEBOX_BUTTON_KEYS_BASE;
		if (b<2) model.select((model.mode()+SynthEditorModel::ModeCount+(b?1:-1))%SynthEditorModel::ModeCount);
		else model.turn(b==2?-1:1);
	} else if (id==PP_MESSAGEBOX_BUTTON_YES) {
		const char *error=model.apply();
		if (!error) return PPDialogBase::handleEvent(sender,event);
		status->setText(error);
		parentScreen->paintControl(getMessageBoxContainer());
		return 0;
	} else return PPDialogBase::handleEvent(sender,event);
	refresh();
	parentScreen->paintControl(getMessageBoxContainer());
	return 0;
}
