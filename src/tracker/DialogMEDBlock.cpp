#include "Tracker.h"
#include "ControlIDs.h"
#include "MEDPageState.h"
#include "MEDPlayLayout.h"
#include "ModuleEditor.h"
#include "RecorderLogic.h"
#include "DialogBase.h"
#include "MessageBoxContainer.h"
#include "Screen.h"
#include "Button.h"
#include "StaticText.h"
#include "ListBox.h"
#include "Font.h"
#include "VirtualKeys.h"
#include <memory>

using namespace TrackerActions;

class Tracker::BlockDialog final : public PPDialogBase, private TrackerUI, private DialogResponder
{
	Tracker &tracker;
	ModuleEditor &doc;
	MEDBlockMenu menu;
	PPStaticText *status;
	PPListBox *lines,*scale;
	std::unique_ptr<PPDialogBase> confirmation;
	std::unique_ptr<BlockDialog> rangeDialog;

	void create(const Item &item) override
	{
		auto *box=getMessageBoxContainer();
		const auto origin=box->getLocation();
		const PPPoint p(origin.x+item.x,origin.y+item.y);
		const PPSize size(item.width,item.height);
		const int id=MESSAGEBOX_CONTROL_USER1+item.id;
		if (item.kind==Label) {
			box->addControl(new PPStaticText(0,parentScreen,this,PPPoint(p.x,p.y+3),item.text,true));
		} else if (item.kind==Entry) {
			auto *field=new PPListBox(id,parentScreen,this,p,size,true,true,false);
			field->showSelection(false);
			field->setSingleButtonClickEdit(true);
			field->setMaxEditSize(menu.fieldDigits(item.id));
			field->addItem(item.text);
			(menu.firstField(item.id) ? lines : scale)=field;
			box->addControl(field);
		} else if (item.kind==Button) {
			auto *button=new PPButton(id,parentScreen,this,p,size);
			button->setText(item.text);
			button->setPressed(item.style&Selected);
			box->addControl(button);
		}
	}
	void endPanel() override {}

	void apply(bool approved)
	{
		if (tracker.moduleEditor!=&doc) return;
		auto reply=tracker.medState().applyBlockMenu(doc,*tracker.playerController,menu,approved,
		                                             tracker.recorderLogic->getRecordMode());
		if (reply.notice) {
			if (approved) show();
			status->setText(reply.notice);
			parentScreen->paintControl(getMessageBoxContainer());
			return;
		}
		if (!approved) show(false);
		if (reply.question) {
			confirmation.reset(new PPDialogBase(parentScreen,this,PP_DEFAULT_ID,reply.question));
			confirmation->show();
			return;
		}
		if (menu.rangeMode) tracker.setChordMode(menu.range.chord);
		tracker.refreshMEDEdit(menu.action);
		parentScreen->paint();
	}
	pp_int32 ActionOkay(PPObject *) override
	{
		apply(true);
		return 0;
	}
	void choose(Action key)
	{
		if (const char *error=menu.choose(key,lines->getItem(0),scale->getItem(0))) {
			status->setText(error);
			parentScreen->paintControl(getMessageBoxContainer());
		} else if (menu.action==RangePage) {
			show(false);
			rangeDialog.reset(new BlockDialog(tracker,true));
			rangeDialog->show();
		} else if (menu.action==None) {
			auto *box=getMessageBoxContainer();
			for (int i=RangeTrack0;i<=ChordReset;++i) if (menu.switchIndex(i)>=0)
				static_cast<PPButton *>(box->getControlByID(MESSAGEBOX_CONTROL_USER1+i))->setPressed(menu.selected(i));
			parentScreen->paintControl(box);
		} else apply(false);
	}
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		if (event->getID()==eCommand) {
			const int id=static_cast<PPControl *>(sender)->getID();
			if (id>=MESSAGEBOX_CONTROL_USER1 && id<MESSAGEBOX_CONTROL_USER1+ActionCount) {
				choose(Action(id-MESSAGEBOX_CONTROL_USER1));
				return 0;
			}
		}
		if (event->getID()==eKeyDown || event->getID()==eKeyChar || event->getID()==eKeyUp) {
			auto *field=getMessageBoxContainer()->getFocusedControl();
			const int key=event->getID()==eKeyDown ? *static_cast<const pp_uint16 *>(event->getDataPtr()) : 0;
			if (key==VK_ESCAPE) show(false);
			else if (key==VK_TAB) {
				auto *next=field==lines ? scale : lines;
				getMessageBoxContainer()->setFocus(next);
				next->placeCursorAtStart();
				parentScreen->paintControl(next);
			} else if (field==lines || field==scale) {
				if (key==VK_RETURN) choose(MEDBlockMenu::entryAction(field->getID()-MESSAGEBOX_CONTROL_USER1));
				else field->dispatchEvent(event);
			}
			event->cancel();
			return 0;
		}
		return PPDialogBase::handleEvent(sender,event);
	}
public:
	BlockDialog(Tracker &t,bool range):tracker(t),doc(*t.moduleEditor),menu(t.medState().blockMenu(doc,range,t.mapChord))
	{
		initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,range?"Range":"Block",menu.Width,menu.Height,19,"Close");
		menu.build(*this);
		auto *box=getMessageBoxContainer();
		const auto origin=box->getLocation();
		status=new PPStaticText(0,parentScreen,this,PPPoint(origin.x+8,origin.y+174),"",true);
		status->setFont(PPFont::getFont(PPFont::FONT_TINY));
		box->addControl(status);
	}
};

void Tracker::openBlockMenu(bool range)
{
	if (screen->getModalControl()) return;
	delete dialog;
	dialog=new BlockDialog(*this,range);
	dialog->show();
}
