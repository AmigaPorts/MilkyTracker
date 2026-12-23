#include "Tracker.h"
#include "MidiPage.h"
#include "DialogBase.h"
#include "MessageBoxContainer.h"
#include "Screen.h"
#include "Slider.h"
#include "Button.h"
#include "StaticText.h"
#include "Font.h"
#include <cstdio>
#include <cstring>

namespace {
class DialogMidi final : public PPDialogBase, private DialogResponder, private TrackerUI
{
	MidiPage page;
	PPStaticText *status;
	PPStaticText *labels[MidiPage::MaxFields]={};
	PPControl *controls[MidiPage::MaxFields]={};
	PPButton *choice[MidiPage::MaxFields]={};
	PPStaticText *number[MidiPage::MaxFields]={};
	void create(const Item &item) override
	{
		auto *box=getMessageBoxContainer();
		const auto &range=*item.range;
		const int x=box->getLocation().x+item.x,y=box->getLocation().y+item.y;
		auto *label=new PPStaticText(0,parentScreen,this,PPPoint(x,y+3),item.text,true);
		if (std::strlen(item.text)>16) label->setFont(PPFont::getFont(PPFont::FONT_TINY));
		box->addControl(labels[item.id]=label);
		if (item.kind==Choice) {
			auto *key=new PPButton(MESSAGEBOX_CONTROL_USER1+item.id,parentScreen,this,PPPoint(x+134,y),PPSize(131,13));
			box->addControl(controls[item.id]=choice[item.id]=key);
			return;
		}
		auto *slider=new PPSlider(MESSAGEBOX_CONTROL_USER1+item.id,parentScreen,this,PPPoint(x+134,y),131,true,false);
		slider->setMinValue(range.min);
		slider->setMaxValue(range.max);
		slider->setBarSize(65536/(range.max+1));
		slider->setCurrentValue(range.initial);
		box->addControl(controls[item.id]=slider);
		number[item.id]=new PPStaticText(0,parentScreen,this,PPPoint(x+271,y+3),"",true);
		box->addControl(number[item.id]);
	}
	void endPanel() override {}
	void refresh()
	{
		char text[80];
		for (int i=0;i<page.count();++i) {
			const bool visible=page.visible(i);
			labels[i]->show(visible);
			controls[i]->show(visible);
			if (number[i]) number[i]->show(visible);
			if (!visible) continue;
			const auto &f=page.field(i);
			if (choice[i]) {
				choice[i]->setText(page.choices(i)[f.value]);
				continue;
			}
			if (f.range.max==1) std::snprintf(text,sizeof(text),"%s",f.value?"On":"Off");
			else std::snprintf(text,sizeof(text),"%d",f.value);
			number[i]->setText(text);
		}
		page.describe(text,sizeof(text));
		status->setText(text);
	}
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		if (event->getID()==eTimer) {
			if (!page.statusChanged()) return 0;
		} else if (event->getID()==eCommand &&
		           static_cast<PPControl *>(sender)->getID()>=MESSAGEBOX_CONTROL_USER1 &&
		           static_cast<PPControl *>(sender)->getID()<MESSAGEBOX_CONTROL_USER1+page.count()) {
			const int i=static_cast<PPControl *>(sender)->getID()-MESSAGEBOX_CONTROL_USER1;
			if (i>=page.count() || !choice[i]) return 0;
			const auto &f=page.field(i);
			page.change(i,(f.value+1)%(f.range.max+1));
		} else if (event->getID()==eValueChanged) {
			auto *slider=static_cast<PPSlider *>(static_cast<PPControl *>(sender));
			page.change(slider->getID()-MESSAGEBOX_CONTROL_USER1,slider->getCurrentValue());
		} else if (event->getID()==eCommand &&
		           static_cast<PPControl *>(sender)->getID()==PP_MESSAGEBOX_BUTTON_YES) {
			const char *error=page.apply();
			if (!error) return PPDialogBase::handleEvent(sender,event);
			status->setText(error);
			parentScreen->paintControl(getMessageBoxContainer());
			return 0;
		} else return PPDialogBase::handleEvent(sender,event);
		refresh();
		parentScreen->paintControl(getMessageBoxContainer());
		return 0;
	}
public:
	DialogMidi(PPScreen *screen,ModuleEditor &doc,bool instrument)
		:page(doc,instrument?MidiPage::Instrument:MidiPage::Sync)
	{
		initDialog(screen,this,PP_DEFAULT_ID,page.title(),320,72+17*page.heightInRows(),26,"Apply","Cancel");
		page.build(*this);
		auto *box=getMessageBoxContainer();
		auto p=box->getLocation();
		status=new PPStaticText(0,screen,this,PPPoint(p.x+8,p.y+27+17*page.heightInRows()),"",true);
		status->setFont(PPFont::getFont(PPFont::FONT_TINY));
		box->addControl(status);
		refresh();
	}
};
}

void Tracker::showMidiPage(bool instrument)
{
	if (screen->getModalControl()) return;
	delete dialog;
	dialog=new DialogMidi(screen,*moduleEditor,instrument);
	dialog->show();
}
