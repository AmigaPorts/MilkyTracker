#include "Tracker.h"
#include "MidiPage.h"
#include "DialogBase.h"
#include "MessageBoxContainer.h"
#include "Screen.h"
#include "Slider.h"
#include "StaticText.h"
#include "Font.h"
#include <cstdio>
#include <cstring>

namespace {
class DialogMidi final : public PPDialogBase, private DialogResponder, private TrackerUI
{
	MidiPage page;
	PPStaticText *status;
	PPStaticText *number[MidiPage::MaxFields]={};
	void create(const Item &item) override
	{
		auto *box=getMessageBoxContainer();
		const auto &range=*item.range;
		const int x=box->getLocation().x+item.x,y=box->getLocation().y+item.y;
		auto *label=new PPStaticText(0,parentScreen,this,PPPoint(x,y+3),item.text,true);
		if (std::strlen(item.text)>16) label->setFont(PPFont::getFont(PPFont::FONT_TINY));
		box->addControl(label);
		auto *slider=new PPSlider(MESSAGEBOX_CONTROL_USER1+item.id,parentScreen,this,PPPoint(x+134,y),131,true,false);
		slider->setMinValue(range.min);
		slider->setMaxValue(range.max);
		slider->setBarSize(65536/(range.max+1));
		slider->setCurrentValue(range.initial);
		box->addControl(slider);
		number[item.id]=new PPStaticText(0,parentScreen,this,PPPoint(x+271,y+3),"",true);
		box->addControl(number[item.id]);
	}
	void endPanel() override {}
	void refresh()
	{
		char text[80];
		for (int i=0;i<page.count();++i) {
			const auto &f=page.field(i);
			if (f.range.max==1) std::snprintf(text,sizeof(text),"%s",f.value?"On":"Off");
			else std::snprintf(text,sizeof(text),"%d",f.value);
			number[i]->setText(text);
		}
		page.describe(text,sizeof(text));
		status->setText(text);
	}
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		if (event->getID()==eValueChanged) {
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
		initDialog(screen,this,PP_DEFAULT_ID,page.title(),320,72+17*page.count(),26,"Apply","Cancel");
		page.build(*this);
		auto *box=getMessageBoxContainer();
		auto p=box->getLocation();
		status=new PPStaticText(0,screen,this,PPPoint(p.x+8,p.y+27+17*page.count()),"",true);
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
