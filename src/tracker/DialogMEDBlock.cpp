#include "Tracker.h"
#include "ControlIDs.h"
#include "MEDPageState.h"
#include "MEDVolumeEditor.h"
#include "MEDPlayCommands.h"
#include "PPUIMEDSample.h"
#include "PPUIMEDSynth.h"
#include "PPUIMEDKeys.h"
#include "MEDLiveSynth.h"
#include "TrackerConfig.h"
#include "MEDPlayLayout.h"
#include "GlobalColorConfig.h"
#include "ModuleEditor.h"
#include "RecorderLogic.h"
#include "PlayerLogic.h"
#include "PlayerController.h"
#include "PatternEditorControl.h"
#include "Slider.h"
#include "DialogBase.h"
#include <cstring>
#include "MessageBoxContainer.h"
#include "Screen.h"
#include "Button.h"
#include "StaticText.h"
#include "ListBox.h"
#include "Font.h"
#include "VirtualKeys.h"
#include <cstdio>
#include <cstdlib>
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
	std::unique_ptr<PPDialogBase> child;
	std::unique_ptr<MEDVolumeEditor> volume;
	std::unique_ptr<MEDPlayEditor> play;
	std::unique_ptr<MEDSampleToolEditor> sample;
	std::unique_ptr<MEDTablePanel> tables;
	int effectStart=0,waveStart=0,bankStart=0;
	struct Misc : MEDMiscDialog { PPColor swatches[8]; };
	std::unique_ptr<Misc> misc;
	bool transpose,editing,files;
	bool entryOnClose=false;
	MEDTransposeView previous={};
	Action pending=None;

	void create(const Item &item) override
	{
		auto *box=getMessageBoxContainer();
		const auto origin=box->getLocation();
		const PPPoint p(origin.x+item.x,origin.y+item.y);
		const PPSize size(item.width,item.height);
		const int id=MESSAGEBOX_CONTROL_USER1+item.id;
		if (item.kind==Waveform && tables) {
			box->addControl(new PPUIMEDSynth::WaveView(id,parentScreen,this,p,tables->view,-1,
				{TrackerConfig::colorThemeMain,TrackerConfig::colorPatternEditorBackground,
				 TrackerConfig::colorPatternEditorNote,TrackerConfig::colorPatternEditorCursorLine,
				 TrackerConfig::colorSampleEditorWaveform}));
		} else if (item.kind==Waveform) {
			box->addControl(new PPUIMEDSample::Graph(id,parentScreen,this,p,sample->graph(),
				{TrackerConfig::colorThemeMain,TrackerConfig::colorPatternEditorBackground,
				 TrackerConfig::colorPatternEditorNote,TrackerConfig::colorPatternEditorCursorLine,
				 TrackerConfig::colorSampleEditorWaveform},sample->stroke,item.width));
		} else if (item.kind==Label) {
			box->addControl(new PPStaticText(item.id==None ? 0 : id,parentScreen,this,PPPoint(p.x,p.y+3),item.text,true));
		} else if (item.kind==Entry) {
			auto *field=new PPListBox(id,parentScreen,this,p,size,true,true,false);
			field->showSelection(false);
			field->setSingleButtonClickEdit(true);
			field->setMaxEditSize(tables ? 4 : sample ? MEDSampleDialog::digits(item.id) :
			                      transpose ? MEDTransposeView::AnnotationLength :
			                      (volume || editing) ? 2 : menu.fieldDigits(item.id));
			field->addItem(item.text);
			if (!first) first=field;
			else second=field;
			box->addControl(field);
		} else if (item.kind==Slider) {
			auto *slider=new PPSlider(id,parentScreen,this,PPPoint(p.x,p.y+(item.height-SLIDERBUTTONHEIGHT)/2),item.width,true);
			const auto &range=*item.range;
			slider->setMinValue(range.min);
			slider->setMaxValue(range.max);
			slider->setBarSize(65536/(range.max-range.min+1));
			slider->setCurrentValue(range.initial);
			box->addControl(slider);
		} else if (item.kind==Button) {
			auto *button=new PPButton(id,parentScreen,this,p,size);
			button->setText(item.text);
			button->setPressed(item.style&Selected);
			box->addControl(button);
		}
	}
	void endPanel() override {}
	PPControl *find(int id) const { return getMessageBoxContainer()->getControlByID(MESSAGEBOX_CONTROL_USER1+id); }
	void setLabel(int id,const char *label) override
	{
		if (tables && (id==SynthVolSpeed || id==SynthWaveSpeed || (id>=SynthCell && id<=SynthCellLast)))
			setButtonText(id,label);
		else if ((tables && MEDTableDialog::entry(id)) || (sample && MEDSampleDialog::entry(id))) {
			static_cast<PPListBox *>(find(id))->updateItem(0,label);
		} else if (id==SetAnnotation) {
			if (!first->isEditing()) first->updateItem(0,label);
		} else static_cast<PPStaticText *>(find(id))->setText(label);
	}
	void setButtonText(int id,const char *label) override { static_cast<PPButton *>(find(id))->setText(label); }
	void select(int id,bool on) override
	{
		static_cast<PPButton *>(find(id))->setPressed(on);
		if (id!=PCMWavePage) return;
		auto &items=getMessageBoxContainer()->getControls();
		for (int i=effectStart;i<items.size();++i) items.get(i)->show((i>=waveStart)==on);
	}
	void setEnabled(int id,bool on) override { find(id)->enable(on); }
	void setSwatch(int id,unsigned short rgb) override
	{
		auto &color=misc->swatches[id-Color0];
		color=PPColor(17*((rgb>>8)&15),17*((rgb>>4)&15),17*(rgb&15));
		static_cast<PPButton *>(find(id))->setColor(color);
	}
	void setValue(int id,int level,int maximum) override
	{
		if (id==SynthWavePage) {
			auto &items=getMessageBoxContainer()->getControls();
			for (int i=effectStart;i<items.size();++i) {
				const int page=i<waveStart ? MEDTablePanel::Tables : i<bankStart ? MEDTablePanel::Wave : MEDTablePanel::Bank;
				items.get(i)->show(page==level);
			}
			return;
		}
		if (id==SetBPM || id==SetTicks) {
			auto *slider=static_cast<PPSlider *>(find(id));
			if (slider->getMaxValue()!=maximum) {
				slider->setMaxValue(maximum);
				slider->setBarSize(65536/maximum);
			}
			slider->setCurrentValue(level);
			return;
		}
		if (id==SetPlayTranspose || (id>=RedLevel && id<=BlueLevel)) {
			static_cast<PPSlider *>(find(id))->setCurrentValue(level);
			return;
		}
		char text[12];
		std::snprintf(text,sizeof(text),"%d",level);
		static_cast<PPListBox *>(find(id))->updateItem(0,text);
	}

	void updateTranspose(bool initial=false,Action released=None)
	{
		const auto view=tracker.medState().transposeView(*doc.getModule(),false);
		view.update(*this,initial ? nullptr : &previous,released);
		previous=view;
		if (!initial) parentScreen->paintControl(getMessageBoxContainer());
	}
	void transform(Action action,bool approved=false)
	{
		if (tracker.moduleEditor!=&doc || (pending!=None && !approved)) return;
		const bool edit=MEDTransposeDialog::editsPattern(action);
		if (edit && tracker.playerController->isPlaying()) tracker.playerLogic->stopSong();
		const int value=action==SetPlayTranspose ? static_cast<PPSlider *>(find(action))->getCurrentValue() : 0;
		const char *text=action==SetAnnotation ? static_cast<const char *>(first->getItem(0)) : nullptr;
		auto reply=tracker.medState().execute(doc,*tracker.playerController,action,value,false,text,approved);
		if (reply.question) {
			pending=action;
			show(false);
			confirmation.reset(new PPDialogBase(parentScreen,this,PP_DEFAULT_ID,reply.question,MessageBox_OKCANCEL));
			confirmation->show();
			return;
		}
		status->setText(reply.notice ? reply.notice : "");
		if (edit && !reply.notice) {
			tracker.refreshMEDEdit(action);
			parentScreen->paint();
		} else tracker.updateWindowTitle();
		updateTranspose(false,action);
	}
	pp_int32 resumeTranspose(bool approved)
	{
		confirmation->show(false);
		show();
		if (approved) transform(pending,true);
		else updateTranspose(true);
		pending=None;
		parentScreen->paintControl(getMessageBoxContainer());
		return 1;
	}
	struct ResizeDialog : PPDialogBase {
		BlockDialog &owner;
		ResizeDialog(BlockDialog &owner,const char *question):owner(owner)
		{
			initDialog(owner.parentScreen,&owner,MESSAGEBOX_MEDBLOCK,question,290,54,26,"Retain","Clear","Cancel");
		}
		pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
		{
			if (event->getID()!=eKeyDown) return PPDialogBase::handleEvent(sender,event);
			const int key=*static_cast<const pp_uint16 *>(event->getDataPtr());
			event->cancel();
			if (key=='R') return owner.resumeResize(MEDRecorder::Retain);
			if (key=='C') return owner.resumeResize(MEDRecorder::Clear);
			if (key==VK_ESCAPE) return owner.resumeResize(MEDRecorder::Escape);
			return 0;
		}
	};
	pp_int32 resumeResize(MEDRecorder::Event choice)
	{
		confirmation->show(false);
		if (tracker.moduleEditor==&doc) {
			sample->resolveResize(*this,choice);
			tracker.updateWindowTitle();
			show();
		}
		return 1;
	}
	pp_int32 resumeWaveReset(bool approved)
	{
		confirmation->show(false);
		if (tracker.moduleEditor==&doc) {
			if (approved) {
				tracker.ensureSongStopped(true,false);
				tables->handle(*this,WaveReset,nullptr,true);
				tracker.updateWindowTitle();
			}
			show();
		}
		return 1;
	}
	pp_int32 ActionCancel(PPObject *) override
	{
		if (tables) return resumeWaveReset(false);
		if (sample) return resumeResize(MEDRecorder::Escape);
		return transpose ? resumeTranspose(false) : 0;
	}
	pp_int32 ActionNo(PPObject *) override { return sample ? resumeResize(MEDRecorder::Clear) : 0; }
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
		if (tables) return resumeWaveReset(true);
		if (sample) return resumeResize(MEDRecorder::Retain);
		if (transpose) return resumeTranspose(true);
		apply(true);
		return 0;
	}
	void updateEdit()
	{
		auto view=tracker.standardEditView();
		if (tracker.editMode==EditModeMilkyTracker) view.entry=entryOnClose;
		view.update(*this,nullptr,true);
	}
	void choose(Action key)
	{
		if (tracker.moduleEditor!=&doc) return;
		if (tables) {
			if (key==SynthEditor) {
				show(false);
				tracker.medAction(key);
				return;
			}
			if (MEDTableDialog::changesBank(key) && key!=WaveReset) tracker.ensureSongStopped(true,false);
			const auto id=MEDTableDialog::field(key);
			const char *text=id==None ? nullptr : static_cast<const char *>(static_cast<PPListBox *>(find(id))->getItem(0));
			if (const char *question=tables->handle(*this,key,text)) {
				show(false);
				confirmation.reset(new PPDialogBase(parentScreen,this,PP_DEFAULT_ID,question,MessageBox_OKCANCEL));
				confirmation->show();
				return;
			}
			tracker.updateWindowTitle();
			parentScreen->paintControl(getMessageBoxContainer());
		} else if (sample) {
			if (sample->changesAudio(key) || key==PCMMonitor || key==PCMRecord)
				tracker.ensureSongStopped(true,false);
			MEDSampleToolEditor::Fields fields;
			for (int i=PCMLength;i<=PCMPhase;++i) fields[i]=static_cast<PPListBox *>(find(i))->getItem(0);
			sample->handle(*this,key,fields);
			char question[48];
			if (sample->resizeQuestion(question)) {
				show(false);
				confirmation.reset(new ResizeDialog(*this,question));
				confirmation->show();
				return;
			}
			tracker.updateWindowTitle();
			parentScreen->paintControl(getMessageBoxContainer());
		} else if (files) {
			const auto command=tracker.standardFiles.handle(key,tracker.medOptions);
			if (command==SampleTools) {
				child.reset(new BlockDialog(tracker,command,entryOnClose));
				show(false);
				child->show();
				return;
			}
			if (command!=None) {
				show(false);
				if (command==AcceptFile) tracker.runMEDFileDialog();
				else tracker.medAction(command);
				return;
			}
			tracker.standardFiles.refresh(*this,tracker.medOptions);
			parentScreen->paintControl(getMessageBoxContainer());
		} else if (play) {
			const int level=key==SetBPM || key==SetTicks ? static_cast<PPSlider *>(find(key))->getCurrentValue() : 0;
			const auto command=play->handle(*this,key,level,getKeyModifier()&KeyModifierSHIFT);
			if (command!=None) {
				show(false);
				tracker.medAction(command);
				return;
			}
			tracker.updateSpeed(false);
			tracker.updateWindowTitle();
			parentScreen->paintControl(getMessageBoxContainer());
		} else if (misc) {
			const int level=key>=RedLevel && key<=BlueLevel ? static_cast<PPSlider *>(find(key))->getCurrentValue() : 0;
			const auto command=misc->handle(key,level,tracker.medOptions);
			if (command!=None && command!=PaletteChanged) {
				show(false);
				tracker.medAction(command);
				return;
			}
			const bool changed=command==PaletteChanged && misc->store(doc);
			misc->update(*this,tracker.medOptions);
			if (key==NoteB || key==MouseCursor || key==EightColumns) {
				tracker.getPatternEditorControl()->setGridOptions(tracker.medOptions);
				parentScreen->paint();
			} else if (changed) {
				tracker.updateSongPalette();
				tracker.updateWindowTitle();
				parentScreen->paint();
			} else parentScreen->paintControl(getMessageBoxContainer());
		} else if (editing) {
			int value=0;
			if (key==SetSpacing) value=std::atoi(first->getItem(0));
			if (key==AutoSpace || (key==SetSpacing && value>=1 && value<=16))
				tracker.enableEditNavigation(true);
			// MilkyTracker key bindings use grid focus for entry. Keep the
			// modal keyboard focus here until the user closes the dialog.
			if (key==ToggleEntry && tracker.editMode==EditModeMilkyTracker) entryOnClose=!entryOnClose;
			else tracker.medAction(key,value);
			updateEdit();
			parentScreen->paintControl(getMessageBoxContainer());
		} else if (transpose) transform(key);
		else if (volume) {
			const char *text=nullptr;
			if (key==SetTrackVolume || key==SetMasterVolume)
				text=static_cast<PPListBox *>(find(key))->getItem(0);
			volume->handle(*this,key,text);
			tracker.updateWindowTitle();
			parentScreen->paintControl(getMessageBoxContainer());
		} else if (const char *error=menu.choose(key,first->getItem(0),second->getItem(0))) {
			status->setText(error);
			parentScreen->paintControl(getMessageBoxContainer());
		} else if (MEDBlockMenu::opensDialog(menu.action)) {
			if (menu.action==FocusInstrumentName) {
				child.reset(tracker.createInstrumentFields(menu.action));
				if (!child) return;
			} else child.reset(new BlockDialog(tracker,menu.action,entryOnClose));
			show(false);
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
		if (sample && sample->live() && sender==parentScreen) {
			Action action=None;
			if (event->getID()==eTimer) {
				bool updated;
				action=sample->poll(updated);
				if (action==None && updated) parentScreen->paintControl(find(PCMGraph));
			} else if (!tracker.forwardingMidi) {
				action=PPUIMEDSample::recorderAction(sample->graph().mode,event);
			}
			if (event->getID()!=eAppQuit) event->cancel();
			if (action!=None) choose(action);
			return 0;
		}
		if (play && event->getID()==eTimer) {
			if (play->update(*this)) parentScreen->paintControl(getMessageBoxContainer());
			return 0;
		}
		if (event->getID()==eCommand || ((volume || transpose || editing || misc || play) && (event->getID()==eValueChanged || event->getID()==eCommandRepeat))) {
			const int id=static_cast<PPControl *>(sender)->getID();
			if (id>=MESSAGEBOX_CONTROL_USER1 && id<MESSAGEBOX_CONTROL_USER1+ActionCount) {
				const auto action=Action(id-MESSAGEBOX_CONTROL_USER1);
				if (tables && action==SynthWaveGraph) {
					int point;
					if (event->getDataSize()!=sizeof(point)) return 0;
					std::memcpy(&point,event->getDataPtr(),sizeof(point));
					if (tracker.moduleEditor==&doc && tables->drawPoint(*this,point)) {
						parentScreen->paintControl(find(SynthWaveGraph));
						parentScreen->paintControl(find(WaveUndo));
						tracker.updateWindowTitle();
					}
					return 0;
				}
				if (event->getID()!=eCommandRepeat || MEDPlayDialog::arrow(action) || MEDVolumeView::arrow(action)>=0 ||
				    action==PlayTransposeDown || action==PlayTransposeUp) choose(action);
				return 0;
			}
		}
		if (event->getID()==eKeyDown || event->getID()==eKeyChar || event->getID()==eKeyUp) {
			auto *field=getMessageBoxContainer()->getFocusedControl();
			const int key=event->getID()==eKeyDown ? *static_cast<const pp_uint16 *>(event->getDataPtr()) : 0;
			if (tables && tables->page!=MEDTablePanel::Bank && key!=VK_ESCAPE) {
				if (key && !(getKeyModifier()&~KeyModifierSHIFT)) {
					const auto *keys=static_cast<const pp_uint16 *>(event->getDataPtr());
					const int scan=event->getDataSize()>=2*sizeof(*keys) ? keys[1] : 0;
					const auto action=tables->shortcut(medSynthKey(key,scan),getKeyModifier()&KeyModifierSHIFT);
					if (action!=None) choose(action);
				}
			} else if (sample && sample->picking()) {
				if (event->getID()==eKeyDown) {
					const auto *keys=static_cast<const pp_uint16 *>(event->getDataPtr());
					if (key==VK_ESCAPE) sample->pick(*this,CancelNotePick);
					else if (key==VK_F1 || key==VK_F2) sample->pick(*this,key==VK_F1 ? Octave12 : Octave23);
					else if (event->getDataSize()>=2*sizeof(*keys))
						sample->pick(*this,EnterNote,PatternEditorControl::scanCodeToSemitone(keys[1]));
					parentScreen->paintControl(getMessageBoxContainer());
				}
			} else if (transpose && tracker.medState().trans.picking) {
				if (key==VK_ESCAPE) transform(CancelNotePick);
				else if (event->getID()==eKeyDown) {
					const auto *keys=static_cast<const pp_uint16 *>(event->getDataPtr());
					if (tracker.medState().pickTransposeNote(tracker.getPatternEditorControl()->ScanCodeToNote(keys[1])))
						updateTranspose();
				}
			} else if (key==VK_ESCAPE) show(false);
			else if (key==VK_TAB && first) {
				auto *next=field==first && second ? second : first;
				if (sample || tables) {
					// Follow creation order, like MUI's cycle chain. Command
					// numbers group related effects rather than screen rows.
					auto &items=getMessageBoxContainer()->getControls();
					const int count=items.size(),step=getKeyModifier()&KeyModifierSHIFT ? -1 : 1;
					int i=0;
					while (i<count && items.get(i)!=field) ++i;
					if (i==count) i=step<0 ? 0 : count-1;
					for (int n=0;n<count;++n) {
						i=(i+step+count)%count;
						auto *item=items.get(i);
						const int id=item->getID()-MESSAGEBOX_CONTROL_USER1;
						if (!(sample ? MEDSampleDialog::entry(id) : MEDTableDialog::entry(id)) ||
						    !item->isEnabled() || !item->isVisible()) continue;
						next=static_cast<PPListBox *>(item);
						break;
					}
					if (!next->isEnabled()) { event->cancel(); return 0; }
				}
				getMessageBoxContainer()->setFocus(next);
				next->placeCursorAtStart();
				parentScreen->paintControl(next);
			} else if (field && ((sample && MEDSampleDialog::entry(field->getID()-MESSAGEBOX_CONTROL_USER1)) ||
			                     (tables && MEDTableDialog::entry(field->getID()-MESSAGEBOX_CONTROL_USER1)))) {
				auto *box=static_cast<PPListBox *>(field);
				if (key==VK_HOME || key==VK_END) {
					if (key==VK_HOME) box->placeCursorAtStart();
					else box->placeCursorAtEnd();
					parentScreen->paintControl(box);
				} else if (event->getID()==eKeyChar && event->getDataSize()) {
					const int ch=event->getDataSize()==1 ? *static_cast<const pp_uint8 *>(event->getDataPtr())
					                                    : *static_cast<const pp_uint16 *>(event->getDataPtr());
					if ((ch>='0' && ch<='9') || (tables && ch=='-')) box->dispatchEvent(event);
				} else box->dispatchEvent(event);
				if (key==VK_RETURN) choose(Action(field->getID()-MESSAGEBOX_CONTROL_USER1));
			} else if (field && (field==first || field==second)) {
				if (!volume && !transpose && !editing && key==VK_RETURN) choose(MEDBlockMenu::entryAction(field->getID()-MESSAGEBOX_CONTROL_USER1));
				else field->dispatchEvent(event);
			}
			event->cancel();
			return 0;
		}
		return PPDialogBase::handleEvent(sender,event);
	}
public:
	void show(bool on=true) override
	{
		if (!on && sample && sample->live()) sample->close();
		if (!on && transpose && pending==None) tracker.medState().trans.picking=0;
		PPDialogBase::show(on);
		if (!on && editing && tracker.editMode==EditModeMilkyTracker && entryOnClose)
			parentScreen->setFocus(tracker.getPatternEditorControl());
	}
	BlockDialog(Tracker &t,Action page,bool entry):tracker(t),doc(*t.moduleEditor),
		transpose(page==TransposePage),editing(page==EditPage),files(page==FilePage),entryOnClose(entry)
	{
		if (page==LiveSynthPage) {
			tables.reset(new MEDTablePanel(doc));
			initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,"MED synth tables",MEDTableDialog::Width,MEDTableDialog::Height,19,"Close");
			auto &items=getMessageBoxContainer()->getControls();
			MEDTableDialog::build(*this,MEDTableDialog::Common);
			effectStart=items.size();
			MEDTableDialog::build(*this,MEDTableDialog::Tables);
			waveStart=items.size();
			MEDTableDialog::build(*this,MEDTableDialog::Wave);
			bankStart=items.size();
			MEDTableDialog::build(*this,MEDTableDialog::Bank);
			tables->update(*this);
			return;
		}
		if (page==SampleTools) {
			sample.reset(new MEDSampleToolEditor(doc,*t.playerController,t.getPatternEditor()->getCurrentOctave()-1));
			initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,"Sample tools",MEDSampleDialog::Width,MEDSampleDialog::Height,19,"Close");
			auto &items=getMessageBoxContainer()->getControls();
			MEDSampleDialog::build(*this,MEDSampleDialog::Common);
			effectStart=items.size();
			MEDSampleDialog::build(*this,MEDSampleDialog::Effects);
			waveStart=items.size();
			MEDSampleDialog::build(*this,MEDSampleDialog::Wave);
			sample->update(*this);
			return;
		}
		if (files) {
			initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,"Files",MEDFileDialog::Width,MEDFileDialog::Height,19,"Close");
			MEDFileDialog::build(*this);
			t.standardFiles.refresh(*this,t.medOptions);
			return;
		}
		if (page==PlayPage) {
			play.reset(new MEDPlayEditor(doc,*t.playerController));
			initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,"Play",MEDPlayDialog::Width,MEDPlayDialog::Height,19,"Close");
			MEDPlayDialog::build(*this);
			play->update(*this);
			return;
		}
		if (page==MiscPage) {
			misc.reset(new Misc);
			const auto &med=doc.getModule()->header.med;
			if (!med.hasPalette) GlobalColorConfig::getInstance()->getMEDColors(misc->colors);
			misc->begin(med.hasPalette ? med.colors : misc->colors,med.hasPalette);
			initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,"Misc",misc->Width,misc->Height,19,"Close");
			misc->build(*this);
			misc->update(*this,t.medOptions);
			return;
		}
		if (editing) {
			initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,"Edit",MEDEditDialog::Width,MEDEditDialog::Height,19,"Close");
			MEDEditDialog::build(*this);
			updateEdit();
			return;
		}
		if (page==VolumePage) {
			volume.reset(new MEDVolumeEditor(t.medState(),doc,*t.playerController));
			initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,"Volume",MEDVolumeDialog::Width,MEDVolumeDialog::Height,19,"Close");
			MEDVolumeDialog::build(*this);
			volume->update(*this);
			return;
		}
		if (transpose) {
			initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,"Transpose",MEDTransposeDialog::Width,MEDTransposeDialog::Height,19,"Close");
			MEDTransposeDialog::build(*this);
			updateTranspose(true);
		} else {
			menu=t.medState().blockMenu(doc,page==RangePage,t.mapChord);
			initDialog(t.screen,nullptr,MESSAGEBOX_MEDBLOCK,menu.rangeMode?"Range":"Block",menu.Width,menu.rangeMode?menu.RangeHeight:menu.Height,19,"Close");
			menu.build(*this);
		}
		auto *box=getMessageBoxContainer();
		const auto origin=box->getLocation();
		status=new PPStaticText(0,parentScreen,this,PPPoint(origin.x+8,origin.y+box->getSize().height-30),"",true);
		status->setFont(PPFont::getFont(PPFont::FONT_TINY));
		box->addControl(status);
	}
};

void Tracker::openBlockMenu(TrackerActions::Action page)
{
	if (screen->getModalControl()) return;
	blockDialog.reset(new BlockDialog(*this,page,screen->hasFocus(getPatternEditorControl())));
	blockDialog->show();
}
