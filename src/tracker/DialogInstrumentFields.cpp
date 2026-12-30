#include "Tracker.h"
#include "ControlIDs.h"
#include "ModuleEditor.h"
#include "MEDInstrumentFields.h"
#include "PPUIMEDKeys.h"
#include "MEDNavigation.h"
#include "DialogBase.h"
#include "MessageBoxContainer.h"
#include "Screen.h"
#include "ListBox.h"
#include "StaticText.h"
#include "Font.h"

using namespace TrackerActions;

class Tracker::InstrumentDialog final : public PPDialogBase, private TrackerUI, private TrackerUIEntries
{
	Tracker &tracker;
	MEDInstrumentFields form;
	PPListBox *inputs[MEDInstrumentView::FieldCount]={};
	PPStaticText *status;
	void create(const Item &item) override
	{
		auto *box=getMessageBoxContainer();
		const int x=box->getLocation().x+item.x,y=box->getLocation().y+item.y;
		box->addControl(new PPStaticText(0,parentScreen,this,PPPoint(x,y+3),item.text,true));
		const int index=MEDInstrumentView::fieldIndex(item.id);
		auto *field=new PPListBox(MESSAGEBOX_LISTBOX_USER1+index,parentScreen,this,
		                          PPPoint(x+98,y),PPSize(item.width-98,item.height),true,true,false);
		field->showSelection(false);
		field->setSingleButtonClickEdit(true);
		field->setMaxEditSize(item.id==InstrumentName ? MEDInstrumentView::NameLength : MEDInstrumentView::NumericLength);
		field->addItem(form.initial(item.id));
		box->addControl(inputs[index]=field);
	}
	void endPanel() override {}
	void focusEntry(int id) override
	{
		auto *field=inputs[MEDInstrumentView::fieldIndex(id)];
		getMessageBoxContainer()->setFocus(field);
		field->placeCursorAtStart();
		parentScreen->paintControl(field);
	}
	void accept()
	{
		MEDInstrumentView::Fields values;
		for (int i=0;i<form.count();++i) {
			const int id=form.id(i);
			values[id]=inputs[MEDInstrumentView::fieldIndex(id)]->getItem(0);
		}
		if (const char *error=form.apply(values)) {
			status->setText(error);
			parentScreen->paintControl(getMessageBoxContainer());
			return;
		}
		show(false);
	}
	void keyDown(PPEvent *event)
	{
		const auto *data=static_cast<const pp_uint16 *>(event->getDataPtr());
		const auto key=data[0];
		if (key==VK_ESCAPE) { show(false); return; }
		if (key==VK_RETURN) { accept(); return; }
		auto *focused=getMessageBoxContainer()->getFocusedControl();
		if (key==VK_TAB) {
			const int count=form.count();
			const int step=getKeyModifier()&KeyModifierSHIFT ? count-1 : 1;
			for (int i=0;i<count;++i) if (inputs[MEDInstrumentView::fieldIndex(form.id(i))]==focused) {
				focusEntry(form.id((i+step)%count));
				break;
			}
			return;
		}
		const auto raw=medTypingKey(key,event->getDataSize()>=4 ? data[1] : 0);
		const auto command=medCommandKey(raw,getKeyModifier());
		if (command==ClearInstrumentName) {
			form.clearName();
			inputs[0]->clear();
			inputs[0]->addItem("");
		}
		if (MEDNavigation::instrumentShortcut(command)) {
			tracker.medCommandHeld=raw;
			form.focus(*this,command);
		} else if (focused) focused->dispatchEvent(event);
	}
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		if (event->getID()==eCommand && static_cast<PPControl *>(sender)->getID()==PP_MESSAGEBOX_BUTTON_YES) {
			accept();
			return 0;
		}
		// Keep keyboard input in the active entry even when the pointer is
		// still over the pattern editor.
		if (event->getID()==eKeyDown || event->getID()==eKeyChar || event->getID()==eKeyUp) {
			if (event->getID()==eKeyDown) keyDown(event);
			else if (auto *focused=getMessageBoxContainer()->getFocusedControl()) focused->dispatchEvent(event);
			event->cancel();
			return 0;
		}
		return PPDialogBase::handleEvent(sender,event);
	}
public:
	InstrumentDialog(Tracker &t,Action key)
		:tracker(t),form(t.medState(),*t.moduleEditor,*t.playerController,key)
	{
		initDialog(t.screen,nullptr,MESSAGEBOX_MEDINSTRUMENT,"Instrument",302,form.height(),18,"Apply","Cancel");
		form.build(*this);
		auto *box=getMessageBoxContainer();
		status=new PPStaticText(0,parentScreen,this,PPPoint(box->getLocation().x+8,box->getLocation().y+form.height()-33),"",true);
		status->setFont(PPFont::getFont(PPFont::FONT_TINY));
		box->addControl(status);
	}
	void show(bool visible=true) override
	{
		PPDialogBase::show(visible);
		if (visible) form.focus(*this,FocusInstrumentName);
		else {
			tracker.updateInstrumentsListBox();
			tracker.updateWindowTitle();
		}
	}
};

PPDialogBase *Tracker::createInstrumentFields(Action key)
{
	const int index=moduleEditor->getCurrentInstrumentIndex();
	if (index<0 || index>=moduleEditor->getNumInstruments()) return nullptr;
	return new InstrumentDialog(*this,key);
}

void Tracker::openInstrumentFields(Action key)
{
	if (screen->getModalControl()) return;
	delete dialog;
	dialog=createInstrumentFields(key);
	if (dialog) dialog->show();
}
