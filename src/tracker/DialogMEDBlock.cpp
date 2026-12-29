#include "Tracker.h"
#include "ControlIDs.h"
#include "MEDPageState.h"
#include "MEDVolumeEditor.h"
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
#include <cstdio>
#include <memory>

using namespace TrackerActions;

class Tracker::BlockDialog final : public PPDialogBase, private TrackerUI, private TrackerUIUpdates, private DialogResponder
{
	Tracker &tracker;
	ModuleEditor &doc;
	MEDBlockMenu menu;
	PPStaticText *status=nullptr;
	PPListBox *first=nullptr,*second=nullptr;
	std::unique_ptr<PPDialogBase> confirmation;
	std::unique_ptr<BlockDialog> child;
	std::unique_ptr<MEDVolumeEditor> volume;

	void create(const Item &item) override
	{
		auto *box=getMessageBoxContainer();
		const auto origin=box->getLocation();
		const PPPoint p(origin.x+item.x,origin.y+item.y);
		const PPSize size(item.width,item.height);
		const int id=MESSAGEBOX_CONTROL_USER1+item.id;
		if (item.kind==Label) {
			box->addControl(new PPStaticText(item.id==None ? 0 : id,parentScreen,this,PPPoint(p.x,p.y+3),item.text,true));
		} else if (item.kind==Entry) {
			auto *field=new PPListBox(id,parentScreen,this,p,size,true,true,false);
			field->showSelection(false);
			field->setSingleButtonClickEdit(true);
			field->setMaxEditSize(volume ? 2 : menu.fieldDigits(item.id));
			field->addItem(item.text);
			if (!first) first=field;
			else second=field;
			box->addControl(field);
		} else if (item.kind==Button) {
			auto *button=new PPButton(id,parentScreen,this,p,size);
			button->setText(item.text);
			button->setPressed(item.style&Selected);
			box->addControl(button);
		}
	}
	void endPanel() override {}
	PPControl *find(int id) const { return getMessageBoxContainer()->getControlByID(MESSAGEBOX_CONTROL_USER1+id); }
	void setLabel(int id,const char *label) override { static_cast<PPStaticText *>(find(id))->setText(label); }
	void setButtonText(int id,const char *label) override { static_cast<PPButton *>(find(id))->setText(label); }
	void select(int id,bool on) override { static_cast<PPButton *>(find(id))->setPressed(on); }
	void setEnabled(int id,bool on) override { find(id)->enable(on); }
	void setValue(int id,int level,int) override
	{
		char text[12];
		std::snprintf(text,sizeof(text),"%d",level);
		static_cast<PPListBox *>(find(id))->updateItem(0,text);
	}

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
		if (tracker.moduleEditor!=&doc) return;
		if (volume) {
			const char *text=nullptr;
			if (key==SetTrackVolume || key==SetMasterVolume)
				text=static_cast<PPListBox *>(find(key))->getItem(0);
			volume->handle(*this,key,text);
			tracker.updateWindowTitle();
			parentScreen->paintControl(getMessageBoxContainer());
		} else if (const char *error=menu.choose(key,first->getItem(0),second->getItem(0))) {
			status->setText(error);
			parentScreen->paintControl(getMessageBoxContainer());
		} else if (menu.action==RangePage || menu.action==VolumePage) {
			show(false);
			child.reset(new BlockDialog(tracker,menu.action));
			child->show();
		} else if (menu.action==None) {
			auto *box=getMessageBoxContainer();
			for (int i=RangeTrack0;i<=ChordReset;++i) if (menu.switchIndex(i)>=0)
				select(i,menu.selected(i));
			parentScreen->paintControl(box);
		} else apply(false);
	}
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		if (event->getID()==eCommand || (volume && (event->getID()==eValueChanged || event->getID()==eCommandRepeat))) {
			const int id=static_cast<PPControl *>(sender)->getID();
			if (id>=MESSAGEBOX_CONTROL_USER1 && id<MESSAGEBOX_CONTROL_USER1+ActionCount) {
				const auto action=Action(id-MESSAGEBOX_CONTROL_USER1);
				if (event->getID()!=eCommandRepeat || MEDVolumeView::arrow(action)>=0) choose(action);
				return 0;
			}
		}
		if (event->getID()==eKeyDown || event->getID()==eKeyChar || event->getID()==eKeyUp) {
			auto *field=getMessageBoxContainer()->getFocusedControl();
			const int key=event->getID()==eKeyDown ? *static_cast<const pp_uint16 *>(event->getDataPtr()) : 0;
			if (key==VK_ESCAPE) show(false);
			else if (key==VK_TAB) {
				auto *next=field==first ? second : first;
				getMessageBoxContainer()->setFocus(next);
				next->placeCursorAtStart();
				parentScreen->paintControl(next);
			} else if (field==first || field==second) {
				if (!volume && key==VK_RETURN) choose(MEDBlockMenu::entryAction(field->getID()-MESSAGEBOX_CONTROL_USER1));
				else field->dispatchEvent(event);
			}
			event->cancel();
			return 0;
		}
		return PPDialogBase::handleEvent(sender,event);
	}
public:
	BlockDialog(Tracker &t,Action page):tracker(t),doc(*t.moduleEditor)
	{
		if (page==VolumePage) {
			volume.reset(new MEDVolumeEditor(t.medState(),doc,*t.playerController));
			initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,"Volume",MEDVolumeDialog::Width,MEDVolumeDialog::Height,19,"Close");
			MEDVolumeDialog::build(*this);
			volume->update(*this);
			return;
		}
		menu=t.medState().blockMenu(doc,page==RangePage,t.mapChord);
		initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,menu.rangeMode?"Range":"Block",menu.Width,menu.Height,19,"Close");
		menu.build(*this);
		auto *box=getMessageBoxContainer();
		const auto origin=box->getLocation();
		status=new PPStaticText(0,parentScreen,this,PPPoint(origin.x+8,origin.y+174),"",true);
		status->setFont(PPFont::getFont(PPFont::FONT_TINY));
		box->addControl(status);
	}
};

void Tracker::openBlockMenu(TrackerActions::Action page)
{
	if (screen->getModalControl()) return;
	delete dialog;
	dialog=new BlockDialog(*this,page);
	dialog->show();
}
