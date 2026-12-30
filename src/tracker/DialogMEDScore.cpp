#include "Tracker.h"
#include "MEDScoreEditor.h"
#include "PPUIMEDScore.h"
#include "ControlIDs.h"
#include "DialogBase.h"
#include "MessageBoxContainer.h"
#include "ModuleEditor.h"
#include "PatternEditor.h"
#include "PlayerController.h"
#include "PlayerLogic.h"
#include "RecorderLogic.h"
#include "PPSavePanel.h"
#include "TrackerConfig.h"
#include "VirtualKeys.h"

using namespace TrackerActions;

class Tracker::ScoreDialog final : public PPDialogBase, private TrackerUI,
                                   private TrackerUIUpdates, private DialogResponder
{
	Tracker &tracker;
	MEDScoreEditor model;
	PPUIMEDScore::StaffView *staff;
	PPListBox *fields[3];
	std::unique_ptr<PPDialogBase> prompt,notice;
	std::string destination;
	bool confirming=false;

	void create(const Item &item) override
	{
		auto *box=getMessageBoxContainer();
		const auto at=box->getLocation();
		const PPPoint p(at.x+item.x,at.y+item.y);
		const PPSize size(item.width,item.height);
		const int id=MESSAGEBOX_CONTROL_USER1+item.id;
		if (item.kind==Staff) {
			staff=new PPUIMEDScore::StaffView(id,parentScreen,this,p,size,
				{TrackerConfig::colorThemeMain,TrackerConfig::colorPatternEditorNote,
				 TrackerConfig::colorPatternEditorBackground,TrackerConfig::colorPatternEditorCursorLine},true,model.window().compact);
			box->addControl(staff);
		} else if (item.kind==Button) {
			auto *key=new PPButton(id,parentScreen,this,p,size);
			key->setFont(PPFont::getFont(PPFont::FONT_TINY));
			key->setText(item.text);
			box->addControl(key);
		} else if (item.kind==Label) {
			auto *label=new PPStaticText(id,parentScreen,this,PPPoint(p.x,p.y+3),item.text,true);
			label->setFont(PPFont::getFont(PPFont::FONT_TINY));
			box->addControl(label);
		} else if (item.kind==Entry) {
			auto *field=new PPListBox(id,parentScreen,this,p,size,true,true,false);
			field->showSelection(false);
			field->setSingleButtonClickEdit(true);
			field->setMaxEditSize(3);
			field->addItem(item.text);
			fields[item.id-ScoreTranspose]=field;
			box->addControl(field);
		}
	}
	void endPanel() override {}
	PPControl *find(int id) const { return getMessageBoxContainer()->getControlByID(MESSAGEBOX_CONTROL_USER1+id); }
	void select(int id,bool on) override { static_cast<PPButton *>(find(id))->setPressed(on); }
	void setValue(int,int,int) override {}
	void setLabel(int id,const char *label) override
	{
		if (id>=ScoreTranspose && id<=ScoreEnd) {
			auto *field=fields[id-ScoreTranspose];
			if (!field->isEditing()) field->updateItem(0,label);
		} else static_cast<PPStaticText *>(find(id))->setText(label);
	}
	void refresh(const char *error=nullptr)
	{
		staff->settings=model.settings();
		staff->bar=model.bar;
		staff->row=model.window().row;
		model.update(*this,error);
		if (parentScreen->getModalControl()==getMessageBoxContainer())
			parentScreen->paintControl(getMessageBoxContainer());
	}
	void ask(const char *text,bool confirm)
	{
		confirming=confirm;
		show(false);
		auto &dialog=confirm ? prompt : notice;
		dialog.reset(new PPDialogBase(parentScreen,this,PP_DEFAULT_ID,text,confirm ? MessageBox_OKCANCEL : MessageBox_OK));
		dialog->show();
	}
	pp_int32 resume(bool accepted)
	{
		(confirming ? prompt : notice)->show(false);
		show();
		if (accepted && confirming) {
			const auto result=model.print(destination,true);
			if (result.notice) ask(result.notice,false);
		}
		return 1;
	}
	pp_int32 ActionOkay(PPObject *) override { return resume(true); }
	pp_int32 ActionCancel(PPObject *) override { return resume(false); }
	void print()
	{
		destination.clear();
		if (model.settings().print.toFile) {
			const bool notes=model.settings().print.notes;
			PPSavePanel panel(parentScreen,"Export score",notes ? "Score.html" : "Score.txt");
			panel.addExtension(notes ? "html" : "txt",notes ? "Score" : "Listing");
			const auto result=panel.runModal();
			if (parentScreen->getModalControl()!=getMessageBoxContainer()) show();
			if (result!=PPModalDialog::ReturnCodeOK || !panel.getFileName().length()) return;
			std::unique_ptr<char[]> name(panel.getFileName().toASCIIZ());
			destination=name.get();
		}
		auto result=model.print(destination);
		if (result.question) ask(result.question,true);
		else if (result.notice) ask(result.notice,false);
	}
	bool perform(Action action,int value)
	{
		const auto *error=model.fields(fields[0]->getItem(0),fields[1]->getItem(0),fields[2]->getItem(0));
		if (!error && action==ScorePrint) { print(); return true; }
		if (!error) error=model.command(action,value);
		refresh(error);
		return !error;
	}
	void close()
	{
		show(false);
		tracker.updatePattern(false);
		tracker.updateWindowTitle();
		parentScreen->paint();
	}
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		if (event->getID()==eCommand) {
			const int id=static_cast<PPControl *>(sender)->getID();
			if (id==PP_MESSAGEBOX_BUTTON_YES) { if (perform(None,0)) close(); return 0; }
			const auto action=Action(id-MESSAGEBOX_CONTROL_USER1);
			int value=0;
			if (action==StaffClick) {
				if (event->getDataSize()!=sizeof(value)) return 0;
				std::memcpy(&value,event->getDataPtr(),sizeof(value));
			} else if (action>=ScoreValue && action<=ScoreValueLast) value=getKeyModifier()&KeyModifierSHIFT;
			perform(action,value);
			return 0;
		}
		if (event->getID()==eKeyDown || event->getID()==eKeyChar || event->getID()==eKeyUp) {
			const int key=event->getID()==eKeyDown ? *static_cast<const pp_uint16 *>(event->getDataPtr()) : 0;
			auto *focused=getMessageBoxContainer()->getFocusedControl();
			if (key==VK_ESCAPE) close();
			else if (key==VK_RETURN) perform(None,0);
			else if (key==VK_TAB) {
				const int next=focused==fields[0] ? 1 : focused==fields[1] ? 2 : 0;
				getMessageBoxContainer()->setFocus(fields[next]);
				fields[next]->placeCursorAtStart();
				parentScreen->paintControl(fields[next]);
			} else if (focused && focused->isListBox()) focused->dispatchEvent(event);
			event->cancel();
			return 0;
		}
		return PPDialogBase::handleEvent(sender,event);
	}
public:
	explicit ScoreDialog(Tracker &t):tracker(t),model(t.medState(),*t.moduleEditor,
		t.screen->getWidth()<MEDScoreDialog::WideWidth,t.recorderLogic->getRecordMode())
	{
		const bool compact=model.window().compact;
		initDialog(t.screen,nullptr,MESSAGEBOX_MEDSCORE,"Score",
		           compact ? MEDScoreDialog::Width : MEDScoreDialog::WideWidth,MEDScoreDialog::Height,19,"Close");
		MEDScoreDialog::build(*this,compact);
		refresh();
	}
};

void Tracker::openScore()
{
	if (screen->getModalControl() || !moduleEditor->getPatternEditor()->getPattern()) return;
	if (playerController->isPlaying()) playerLogic->stopSong();
	delete dialog;
	dialog=new ScoreDialog(*this);
	dialog->show();
}
