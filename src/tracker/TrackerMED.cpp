#include "Tracker.h"
#include "TrackerConfig.h"
#include "MEDPageState.h"
#include "MEDEditView.h"
#include "MEDNavigation.h"
#include "SectionSwitcher.h"
#include "SectionDiskMenu.h"
#include "SectionHDRecorder.h"
#include "Font.h"
#include "GlobalColorConfig.h"
#include "Zapper.h"
#include "Button.h"
#include "DialogBase.h"
#include "SectionInstruments.h"
#include "PatternTools.h"
#include "ControlIDs.h"
#ifdef SYNTH
#include "DialogInstrumentSynth.h"
#endif
#include <memory>
#include <vector>
#include <string>
#include <cstdlib>
#include <algorithm>
#include "MEDPlayCommands.h"
#include "MEDShortcuts.h"
#include "MEDPreferences.h"
#include "PPUIMEDKeys.h"
#include "TrackerSettingsDatabase.h"
#include "PPSystem.h"
#include "Tools.h"
#include "PPUIMEDPage.h"
#include "PPUIMEDScore.h"
#include "PPUIMEDSynth.h"
#include "PPUIMEDSample.h"
#include "PPUIMEDGrid.h"
#include "PPUIMEDFooter.h"
#include "PPUIMEDLibrary.h"
#include "PPUIMEDBrowser.h"
#include "MessageBoxContainer.h"
#include "StaticText.h"
#include "XMFile.h"
#include "Screen.h"
#include "Container.h"
#include "Slider.h"
#include "ListBox.h"
#include "ListBoxFileBrowser.h"
#include "PPPath.h"
#include "ScopesControl.h"
#include "PatternEditorControl.h"
#include "PlayerLogic.h"
#include "RecorderLogic.h"
#include "SectionSamples.h"
#include "SampleEditorControl.h"
#include "SampleEditor.h"
#include "version.h"
#include <cstdio>
#include <cstring>

using namespace TrackerActions;

static FileTypes::Types medFileType(const MEDFileView &files)
{
	static const FileTypes::Types types[]={FileTypes::FileTypeSongMED,FileTypes::FileTypeSongXM,
	                                      FileTypes::FileTypeSongTMM,FileTypes::FileTypeSongMOD};
	switch (files.command) {
	case Save: return types[files.format-FormatMED];
	case SaveInstrument: return FileTypes::FileTypeInstrumentXI;
	case SaveSample: return files.sample==SampleIFF ? FileTypes::FileTypeSampleIFF : FileTypes::FileTypeSampleWAV;
	case LoadSample: return FileTypes::FileTypeSongAllSamples;
	case LoadInstrument: return FileTypes::FileTypeSongAllInstruments;
	default: return FileTypes::FileTypeSongAllModules;
	}
}

void Tracker::runMEDFileDialog()
{
	const Action command=standardFiles.command;
	if (command!=Open && command!=Save) {
		const int i=listBoxInstruments->getSelectedIndex();
		if (i<0 || i>=moduleEditor->getNumInstruments()) return;
		if (command==LoadSample || command==SaveSample) {
			const int s=listBoxSamples->getSelectedIndex();
			if (s<0 || s>=moduleEditor->getNumSamples(i)) return;
			if (command==SaveSample && !moduleEditor->getSampleEditor()->isEditableSample()) {
				showMessageBox(MESSAGEBOX_UNIVERSAL,"Select a non-empty sample.",MessageBox_OK);
				return;
			}
		}
	}
	if (playerController->isPlaying()) playerLogic->stopSong();
	if (standardFiles.saving()) saveTypeWithDialog(medFileType(standardFiles));
	else loadTypeWithDialog(medFileType(standardFiles));
}

struct FileConfirm : PPDialogBase {
	FileConfirm(PPScreen *screen,DialogResponder *owner,const char *question,const std::string &path)
	{
		const int width=std::min(552,int(screen->getWidth())-12);
		const int columns=(width-32)/8;
		const int lines=(path.size()+columns-1)/columns;
		initDialog(screen,owner,PP_DEFAULT_ID,question,width,54+lines*10,26,"Yes","No");
		const auto origin=messageBoxContainerGeneric->getLocation();
		for (int i=0;i<lines;++i) {
			const auto text=path.substr(i*columns,columns);
			messageBoxContainerGeneric->addControl(new PPStaticText(MESSAGEBOX_STATICTEXT_USER1+i,screen,this,
				PPPoint(origin.x+16,origin.y+26+i*10),text.c_str()));
		}
	}
};

class Tracker::LibraryCommand
{
public:
	static MEDPageState::Result run(Tracker &tracker,PPUILibrary &library,Action action,
	                               PPListBoxFileBrowser *browser,std::string &pendingText,bool approved)
	{
		auto &doc=*tracker.moduleEditor;
		auto &state=tracker.medState();
		MEDPageState::Result result={};
		std::string target;
		switch (action) {
		case None: break;
		case LoadInstrument: case LoadSample:
			tracker.playerController->suspendPlayer();
			result.notice=state.libraryLoad(doc,action,state.library.path(),state.library.entry(),tracker.medOptions.addPaths);
			tracker.playerController->resumePlayer(true);
			if (!result.notice) {
				tracker.updateInstrumentsListBox(false);
				tracker.updateSamplesListBox(false);
				tracker.updateSampleEditorAndInstrumentSection(false);
				tracker.updateWindowTitle();
			}
			break;
		case ListAddDir:
			if (!browser || !library.index(*browser))
				result.notice="Choose a directory first.";
			break;
		case ListDeleteFile:
			target=state.library.path();
			if (!library.isFile()) result.notice="Select an existing file.";
			else if (!approved) result.question="Delete this file from disk?";
			else if (!library.deleteSelected(pendingText)) result.notice="Could not delete the file.";
			break;
		case SavePathsHere: case SavePathsSystem:
			target=library.destination(action);
			if (!approved && XMFile::exists(PPSystemString(target.c_str()))) result.question="Replace MED_paths?";
			else if (!library.writeIndex(target.c_str())) result.notice="Check permissions and MED_paths.new.";
			break;
		case ListAddName: case ListSaveInstrument: case ListSaveAll:
			result=state.librarySave(doc,state.library.current(),action,approved);
			library.refresh();
			break;
		default: break;
		}
		if (result.question) pendingText=target;
		return result;
	}
};

// Only install this policy after an EDIT navigation choice. The ordinary
// tracker keeps its own key bindings, note numbering and pattern wrap.
class Tracker::StandardEditNavigation final : public PatternEditorControl::Navigation
{
	Tracker &tracker;
public:
	explicit StandardEditNavigation(Tracker &owner):tracker(owner) {}
	void setKeyboardOctave(pp_int32 octave) override { tracker.getPatternEditor()->setCurrentOctave(octave); }
	pp_int32 keyboardPitch(pp_int32 semitones) const override
	{
		return TONOTE(tracker.getPatternEditor()->getCurrentOctave()-1,semitones);
	}
	void beforeRowMove() override
	{
		if (tracker.standardKeys.audition)
			MEDPageState::auditionRow(*tracker.moduleEditor,*tracker.playerController,
			                          tracker.getPatternEditor()->getNumChannels(),tracker.muteChannels);
	}
	bool afterEntry() override
	{
		if (!tracker.standardKeys.useEditAdvance) return false;
		auto &edit=*tracker.getPatternEditor();
		auto &pos=edit.getCursor();
		auto *grid=tracker.getPatternEditorControl();
		tracker.standardKeys.step(pos,pos.inner,8,edit.getNumChannels(),edit.getNumRows(),
		                          grid->getRowInsertAdd(),grid->getWrapAround());
		return true;
	}
};

void Tracker::enableEditNavigation(bool advance)
{
	if (!editNavigation) editNavigation=new StandardEditNavigation(*this);
	standardKeys.useEditAdvance|=advance;
	getPatternEditorControl()->setNavigation(editNavigation);
}

MEDEditView Tracker::standardEditView()
{
	MEDEditView e={};
	static_cast<MEDKeySettings &>(e)=standardKeys;
	auto &edit=*getPatternEditor();
	const auto &h=moduleEditor->getModule()->header;
	const int step=getPatternEditorControl()->getRowInsertAdd();
	e.octave=edit.getCurrentOctave();
	e.entry=recorderLogic->getRecordMode();
	e.automatic=step!=0;
	e.spacing=step ? step : mapSpacing;
	e.readTracks(muteChannels,edit.getCursor().channel,h.channum);
	medState().describeProgram(e,h.flags&XModule::MODULE_MEDTIMING,h.med.decimalVolume);
	return e;
}

void Tracker::editorPreferences(bool save,MEDKeySettings &keys,bool *effects)
{
	const auto layout=medLayout ? MEDPreferences::Layout::Classic : MEDPreferences::Layout::Standard;
	const char *key=medLayout ? "MEDPANEL1" : "MEDSTANDARD1";
	unsigned char data[1+MEDPreferences::EditorSize];
	bool unused[4]={};
	if (!effects) effects=unused;
	auto *grid=getPatternEditorControl();
	if (!save) {
		auto *item=settingsDatabase->restore(key);
		if (!item) return;
		const auto &encoded=item->getStringValue();
		if (encoded.length()!=8+2*sizeof(data) || !PPTools::decodeByteArray(data,sizeof(data),encoded) ||
		    !MEDPreferences::decode(data[0],data+1,medOptions,keys,mapSpacing,effects,layout)) return;
		grid->setGridOptions(medOptions);
		if (!medLayout && (keys.useEditAdvance || keys.audition)) enableEditNavigation(keys.useEditAdvance);
		return;
	}
	int step=grid->getRowInsertAdd();
	int spacing=step>=1 && step<=16 ? step : mapSpacing;
	MEDPreferences::encode(data[0],data+1,medOptions,keys,spacing,effects,layout);
	settingsDatabase->store(key,PPTools::encodeByteArray(data,sizeof(data)));
	settingsDatabase->store("ROWINSERTADD",step);
	if (!settingsDatabase->save(System::getConfigFileName()))
		showMessageBox(MESSAGEBOX_UNIVERSAL,"Could not save settings",Tracker::MessageBox_OK);
}

class Tracker::MEDPanel : public EventListenerInterface, private MEDNavigation, private DialogResponder, private PatternEditorControl::Navigation, private PatternEditorControl::Presentation
{
	// Conventional tracker IDs and action IDs occupy separate ranges.
	static constexpr int base=0x10000;
	Tracker &tracker;
	PPUIControlPanel ui;
	PPControl *root;
	bool tools=false;
	static constexpr int welcomeBase=0x60000;
	std::unique_ptr<PPUIControlPanel> welcomePanel;
	MEDPlayOptions options={{true,true,true,false}};
	MEDStatusView view={};
	int octave=1;
	char title[64]={};
	unsigned muted=0;
	int shownBank=-1;
	PatternEditorTools::Position selectionStart={},selectionEnd={};
	static constexpr int pageBase=0x20000, stride=0x1000;
	static_assert(ActionCount<stride,"Panel IDs must not overlap");
	using Page=PPUIMEDPage;
	std::unique_ptr<Page> pages[RangePage-PlayPage+1];
	static constexpr int scoreBase=0x30000,libraryBase=0x40000;
	std::unique_ptr<PPUIMEDLibrary> library;
	std::unique_ptr<PPUIMEDScore> score;
	static constexpr int sampleBase=0x70000;
	std::unique_ptr<PPUIMEDSample> samples;
	MEDSampleEditor pcm;
	bool refreshSample=false;
	static constexpr int synthBase=0x50000;
	std::unique_ptr<PPUIMEDSynth> synth;
	LiveSynthController liveSynth;
	SynthView live={};
	ModuleEditor *synthOwner=nullptr;
	bool refreshSynth=false;
	MEDPageState &state;
	ClassicMeters meters;
	PPUIMEDFooter footer;
	int elapsed=-1;
	unsigned lastDecay=0,lastPaint=0;
	bool metersChanged=false,historyChanged=false,moving=false;
	int meterBank=-1;
	ModuleEditor *meterOwner=nullptr;
	void paintPattern(PPGraphicsAbstract &graphics,PPPoint origin,PPSize size) override
	{
		auto &doc=*tracker.moduleEditor;
		auto &edit=*doc.getPatternEditor();
		const auto *pattern=edit.getPattern();
		lastPaint=PPGetTickCount();
		metersChanged=false;
		const auto &module=*doc.getModule();
		const auto &h=module.header;
		const auto &pos=edit.getCursor();
		const int count=tracks();
		PPUIMEDGrid display(graphics,origin,size);
		const auto &viewport=display.view;
		ClassicGrid grid(count,tracker.medOptions.eightColumns,viewport.rows);
		const int first=pos.channel<count ? grid.bank(pos.channel) : 0;
		const int visible=std::min(grid.columns,count-first);
		const bool med=h.flags&XModule::MODULE_MEDTIMING;
		if (welcome) {
			display.welcome();
			return;
		}
		auto &range=edit.getSelection();
		for (int i=0;i<grid.rows;++i) {
			const int row=pos.row+i-viewport.center();
			if (!pattern || !pattern->patternData || row<0 || row>=pattern->rows) continue;
			const bool marked=module.highlighted(doc.getCurrentPatternIndex(),row);
			display.row(grid,i,row,marked);
			const bool selected=range.isValid() && row>=std::min(range.start.row,range.end.row) &&
			                    row<=std::max(range.start.row,range.end.row);
			for (int c=0;c<visible && first+c<pattern->channum;++c) {
				const int channel=first+c;
				const auto *slot=pattern->patternData+(row*pattern->channum+channel)*(2+pattern->effnum*2);
				char data[10];
				// Show the volume command while entering either volume digit.
				const bool volume=tracker.editMode!=EditModeOctaMED4 && pos.row==row && channel==pos.channel && (pos.inner==3 || pos.inner==4);
				MEDPageState::cell(data,slot,volume && pattern->effnum ? 1 : pattern->effnum,true,med,h.med.decimalVolume);
				if (!tracker.medOptions.noteB && data[0]=='B') data[0]='H';
				const bool inside=selected && channel>=std::min(range.start.channel,range.end.channel) &&
				                  channel<=std::max(range.start.channel,range.end.channel);
				display.cell(grid,i,c,inside,marked,data,volume);
			}
		}
		static const int fields[]={0,3,4,7,8,6,7,8};
		unsigned armed=0;
		for (int i=0;i<visible;++i)
			if (tracker.playerController->isChannelRecording(first+i)) armed|=1u<<i;
		const int offset=tracker.editMode==EditModeOctaMED4 ? MEDFields(h.insnum).offset(pos.inner) : fields[pos.inner&7];
		display.overlay(grid,count,first,visible,tracker.muteChannels,pos.channel,offset,armed);
		const bool trace=showTrace();
		for (int c=0;c<std::min<int>(visible,ClassicMeters::Channels);++c) {
			if (tracker.muteChannels[first+c]) continue;
			signed char samples[ClassicTrace::Samples]={};
			const bool audible=trace && tracker.playerController->getChannelLevel(first+c,samples)>0;
			display.signal(grid,c,options.effects[Meters-History] ? meters.channels[c] : 0,audible?samples:nullptr);
		}
	}
	void pointPattern(PPPoint pos,PPSize size,bool extend) override
	{
		if (welcome) { open(PlayPage); return; }
		auto &edit=*tracker.moduleEditor->getPatternEditor();
		auto *control=tracker.getPatternEditorControl();
		const auto cursor=edit.getCursor();
		const int count=tracks();
		const PPUIMEDGrid::Viewport viewport(size);
		ClassicGrid grid(count,tracker.medOptions.eightColumns,viewport.rows);
		const int first=cursor.channel<count ? grid.bank(cursor.channel) : 0;
		const auto p=PPUIMEDGrid::local(pos,size);
		int input=0;
		auto action=grid.click(p.x,p.y,count-first,extend,tracker.medOptions.mouseCursor,input);
		if (action==None) return;
		const int channel=first+input%grid.columns;
		if (action==MuteVisible) {
			tracker.medAction(Action(Mute0+(channel&15)));
		} else {
			const int row=cursor.row+input/grid.columns-viewport.center();
			if (row<0 || row>=edit.getNumRows()) return;
			if (action==SelectRange) {
				edit.setSelectionStart(cursor);
				edit.getSelection().start.inner=0;
				edit.getSelection().end={channel,row,7};
			} else {
				if (tracker.playerController->isPlaying()) tracker.medAction(Stop);
				edit.resetSelection();
				control->setChannel(channel,0);
				control->setRow(row);
			}
		}
		update(true);
	}
	bool showTrace() const
	{
		return options.effects[Trace-History] && moving && view.soundMode<=4;
	}
	void updateMeters(bool force)
	{
		if (force) advanceMeters();
		auto *control=tracker.getPatternEditorControl();
		if (historyChanged && !force) footer.repaint(false);
		historyChanged=false;
		if (force || metersChanged || (showTrace() && PPGetTickCount()-lastPaint>=16))
			ui.paintExposed(control);
		metersChanged=false;
	}
	void setKeyboardOctave(pp_int32 selected) override
	{
		// The regular tracker bindings number the upper keyboard row.
		octave=selected-1;
		update();
	}
	pp_int32 keyboardPitch(pp_int32 semitones) const override
	{
		const bool med=tracker.moduleEditor->getModule()->header.flags&XModule::MODULE_MEDTIMING;
		const int note=MEDKeys::notePitch(octave,semitones,med);
		return note<PatternTools::getNoteOffNote() ? note : -1;
	}
	void beforeRowMove() override
	{
		if (advance.audition)
			state.auditionRow(*tracker.moduleEditor,*tracker.playerController,tracks(),tracker.muteChannels);
	}
	bool afterEntry() override
	{
		auto &edit=*tracker.moduleEditor->getPatternEditor();
		auto &pos=edit.getCursor();
		auto *grid=tracker.getPatternEditorControl();
		// The PPUI grid exposes both volume digits alongside the effect.
		const int columns=tracker.editMode==EditModeOctaMED4 ? MEDFields(tracker.moduleEditor->getNumInstruments()).count : 8;
		advance.step(pos,pos.inner,columns,tracks(),edit.getNumRows(),grid->getRowInsertAdd(),grid->getWrapAround());
		return true;
	}
	Action pending=None;
	ModuleEditor *pendingDoc=nullptr;
	int pendingBlock=0,pendingValue=0;
	std::string pendingText;
	bool refreshFields=false;
	Page *page() const { return pages[active-PlayPage].get(); }

	struct Browser : PPUIMEDBrowser {
		MEDPanel *target;
		Browser(PPScreen *s,MEDPanel *owner)
			:PPUIMEDBrowser(s,owner,MEDPanel::base,&TrackerConfig::colorThemeMain),target(owner) {}
		void accept(const PPSystemString *selected=nullptr)
		{
			auto &t=target->tracker;
			if (!selected && name.empty()) return;
			auto full=list->getCurrentPathAsString();
			full.append(selected ? *selected : PPSystemString(name.c_str()));
			const auto type=medFileType(*this);
			if (saving()) {
				if (!full.compareToExtension(extension()+1) &&
				    !(command==SaveSample && sample==SampleIFF && full.compareToExtension("8svx")))
					full.append(extension());
				t.saveBrowserFile(type,full,target);
				return;
			}
			t.loadTypeFromFile(type,full);
		}
		bool handle(Action action,const std::string &text)
		{
			if (choose(action)) {
				if (operation(action)) {
					if (!name.empty()) accept();
					else {
						auto *file=static_cast<PPListBox *>(target->page()->find(AcceptFile));
						screen->setFocus(file,false);
						file->placeCursorAtStart();
					}
				}
				return true;
			}
			return navigate(action,text);
		}
	} browser;

	ModuleEditor *paletteOwner=nullptr;
	MEDMiscView palette;

	void beginPalette()
	{
		paletteOwner=tracker.moduleEditor;
		const auto &med=paletteOwner->getModule()->header.med;
		if (!med.hasPalette) GlobalColorConfig::getInstance()->getMEDColors(palette.colors);
		palette.begin(med.hasPalette ? med.colors : palette.colors,med.hasPalette);
	}
	bool misc(Action action,int value)
	{
		if (paletteOwner!=tracker.moduleEditor) beginPalette();
		if (action==SaveClassicPrefs) tracker.editorPreferences(true,advance,options.effects);
		else if (action>=RedLevel && action<=Color7) {
			if (!palette.change(action,value)) return true;
			if (!palette.store(*paletteOwner)) return true;
			tracker.updateSongPalette();
			tracker.updateWindowTitle();
			tracker.screen->paint();
		} else if (action>=ArmAll && action<=ConfirmMisc) {
			const auto command=miscCommand(palette.armed,action);
			if (command!=None) tracker.medAction(command);
		} else return false;
		return true;
	}

	void refresh()
	{
		auto *panel=page();
		if (!panel) return;
		auto &p=*panel;
		auto &doc=*tracker.moduleEditor;
		auto &edit=*doc.getPatternEditor();
		const auto &m=*doc.getModule();
		const auto &h=m.header;
		const auto *pattern=edit.getPattern();
		const int width=tracks();
		const int bank=state.firstTrack=edit.getCursor().channel&~15;
		switch (active) {
		case FilePage:
			browser.refresh(p);
			p.select(FileInfo,tracker.medOptions.includeInfo);
			break;
		case MiscPage:
			if (paletteOwner!=&doc) beginPalette();
			if (!h.med.hasPalette) GlobalColorConfig::getInstance()->getMEDColors(palette.colors);
			palette.updateColors(p);
			palette.updateChoices(p);
			MEDMiscView::updateOptions(p,tracker.medOptions);
			break;
		case BlockPage:
			for (int i=0;i<4;++i) {
				p.select(Width4+i,width==4*(i+1));
				p.find(Width4+i)->enable(pattern && pattern->channum>=4*(i+1));
			}
			p.number(SetBlockRows,edit.getNumRows());
			p.number(SetFactor,state.factor);
			break;
		case VolumePage:
			state.volumeView(h,bank).update(p);
			break;
		case RangePage:
			state.rangeView(edit,bank,tracker.mapChord).update(p);
			break;
		case TransposePage:
			state.transposeView(m).update(p);
			break;
		case InstrumentPage:
			MEDInstrumentView{view.ins,view.instrument,state.instrumentDetails(&doc)}.update(p);
			break;
		case EditPage: {
			MEDEditView e={};
			static_cast<MEDKeySettings &>(e)=advance;
			e.octave=view.octave;
			e.entry=view.entry;
			e.automatic=view.step!=0;
			e.spacing=view.step ? view.step : tracker.mapSpacing;
			e.readTracks(tracker.muteChannels,bank,width);
			state.describeProgram(e,h.flags&XModule::MODULE_MEDTIMING,view.decimal);
			e.update(p,nullptr,false);
			break;
		}
		default: break;
		}
	}

	void run(Action action,int value,const char *text=nullptr,bool approved=false)
	{
		auto &doc=*tracker.moduleEditor;
		auto &edit=*doc.getPatternEditor();
		state.firstTrack=edit.getCursor().channel&~15;
		state.chord=tracker.mapChord;
		const auto result=state.execute(doc,*tracker.playerController,action,value,
			tracker.recorderLogic->getRecordMode(),text,approved);
		tracker.setChordMode(state.chord);
		if (result.question || result.notice) {
			if (tracker.screen->getModalControl()) return;
			pending=result.question ? action : None;
			pendingDoc=&doc;
			pendingBlock=doc.getCurrentPatternIndex();
			pendingValue=value;
			pendingText=text ? text : "";
			delete tracker.dialog;
			tracker.dialog=new PPDialogBase(tracker.screen,this,PP_DEFAULT_ID,
				result.question ? result.question : result.notice,
				result.question ? PPDialogBase::MessageBox_OKCANCEL : PPDialogBase::MessageBox_OK);
			tracker.dialog->show();
			return;
		}
		// Held volume arrows can generate many commands between row
		// changes. Neither the pattern nor the other pages have changed.
		if (active==VolumePage && action>=VolumeTrack0 && action<=MasterUp10) {
			tracker.updateWindowTitle();
			refresh();
			tracker.screen->paintControl(page()->container);
			return;
		}
		tracker.refreshMEDEdit(action);
		update(true);
		tracker.screen->update();
	}
	const char *deferredNotice=nullptr;
	void libraryCommand(Action action,bool approved=false)
	{
		auto &doc=*tracker.moduleEditor;
		if (action==ListAddDir && !browser.list) {
			browser.layout(tracker.getPatternEditorControl());
			browser.show(tracker.getPatternEditorControl(),false);
		}
		auto result=LibraryCommand::run(tracker,*library,action,browser.list,pendingText,approved);
		if (result.question) {
			pending=action;
			pendingDoc=&doc;
			pendingValue=doc.getCurrentInstrumentIndex();
			delete tracker.dialog;
			tracker.dialog=new FileConfirm(tracker.screen,this,result.question,pendingText);
			tracker.dialog->show();
		}
		deferredNotice=result.notice;
		update(true);
		library->repaint();
	}
	void synthCommand(Action a,int input=0,bool approved=false)
	{
		auto &doc=*tracker.moduleEditor;
		if (MEDTableDialog::changesBank(a) && (a!=WaveReset || approved))
			tracker.ensureSongStopped(true,false);
		auto result=liveSynth.command(doc,live,tracker.recorderLogic->getRecordMode(),a,input,approved);
		if (result.question || result.notice) {
			if (tracker.screen->getModalControl()) return;
			pending=result.question ? a : None;
			pendingDoc=&doc;
			pendingValue=doc.getCurrentInstrumentIndex();
			delete tracker.dialog;
			tracker.dialog=new PPDialogBase(tracker.screen,this,PP_DEFAULT_ID,
				result.question ? result.question : result.notice,
				result.question ? PPDialogBase::MessageBox_OKCANCEL : PPDialogBase::MessageBox_OK);
			tracker.dialog->show();
			return;
		}
		synth->update(live);
		tracker.updateWindowTitle();
	}
	void synthEvent(Action a,PPControl *control,PPEvent *event)
	{
		int input=0;
		if (a==MEDSynth || a==MEDHybrid || a==SynthEditor) {
			liveSynth.leave();
			refreshSynth=true;
			tracker.medAction(a);
			return;
		}
		if (!live.count) return;
		if (a>=SynthCell && a<=SynthCellLast) {
			a=SynthView::cell(a-SynthCell,input);
		} else if (a==WaveDraw || a==WaveDrawRight) {
			if (event->getDataSize()!=sizeof(input)) return;
			std::memcpy(&input,event->getDataPtr(),sizeof(input));
		} else if (a==WaveIndex || a==WaveLength || a==WaveStretch || a==WaveVolume) {
			if (event->getID()!=eValueChanged) return;
			auto *field=static_cast<PPListBox *>(control);
			// PPListBox sends eValueChanged before it exits editing. Refresh
			// canonical lengths and indices once the field releases focus.
			refreshSynth=true;
			if (!SynthView::numeric(field->getItem(0).getStrBuffer(),input)) return;
		}
		synthCommand(a,input);
	}
	pp_int32 ActionOkay(PPObject *) override
	{
		if (pending!=None && pendingDoc==tracker.moduleEditor) {
			if (pending==ScorePrint) {
				if (shows(NotationPage)) scorePrint(pendingText,true);
			} else if (pending==WaveReset) {
				if (synth && lower==LiveSynthPage && pendingValue==pendingDoc->getCurrentInstrumentIndex())
					synthCommand(pending,0,true);
			} else if (pending>=ListAddName && pending<=SavePathsSystem) {
				if (library && lower==SampleList && pendingValue==pendingDoc->getCurrentInstrumentIndex())
					libraryCommand(pending,true);
			} else if (pendingBlock==pendingDoc->getCurrentPatternIndex())
				run(pending,pendingValue,pendingText.c_str(),true);
		}
		pending=None;
		return 0;
	}
public:
	MEDKeySettings advance;
	bool moveField(Action action)
	{
		auto &doc=*tracker.moduleEditor;
		auto pos=doc.getPatternEditor()->getCursor();
		const int count=tracks();
		if (!MEDFields(doc.getNumInstruments()).move(action,pos.channel,pos.inner,count,
		    ClassicGrid(count,tracker.medOptions.eightColumns).columns)) return false;
		auto *grid=tracker.getPatternEditorControl();
		grid->setChannel(pos.channel,pos.inner);
		tracker.screen->paintControl(grid);
		update();
		return true;
	}
	bool octaveCommand(Action action)
	{
		const int selected=MEDPageState::octaveCommand(*tracker.moduleEditor,action,octave,true);
		if (!selected) return false;
		octave=selected;
		update();
		return true;
	}
	bool sequenceCommand(Action action,int value)
	{
		auto &doc=*tracker.moduleEditor;
		using Result=MEDPageState::SequenceResult;
		auto result=state.sequenceCommand(doc,*tracker.playerController,action,value);
		if (result==Result::Unhandled) return false;
		if (result==Result::Ignored) return true;
		// Sync the regular order list without selecting the referenced block.
		if (result!=Result::Moved) {
			tracker.updateSongRepeat(false);
			tracker.updateSongLength(false);
			tracker.sectionHDRecorder->adjustOrders();
			tracker.updateWindowTitle();
		}
		tracker.listBoxOrderList->setSelectedIndex(doc.getCurrentOrderIndex());
		update();
		return true;
	}
	bool instrumentKey(Action action)
	{
		if (!requestInstrumentEntry(action)) return true;
		open(InstrumentPage);
		if (!shows(InstrumentPage) || !page()) return true;
		if (action==ClearInstrumentName) run(action,0);
		focusInstrumentEntry(*page());
		return true;
	}
	bool editKey(Action action)
	{
		auto &edit=*tracker.moduleEditor->getPatternEditor();
		if (advance.toggle(action)) { update(true); return true; }
		if (action==SpaceDelete) advance.spaceDelete=!advance.spaceDelete;
		else if (MEDPageState::handles(action)) { run(action,0); return true; }
		else if (action==HoldNote || action==HoldChord || (action>=WriteKey0 && action<=WriteKey9) ||
		         (action>=FieldDigit0 && action<=FieldAlt15)) {
			auto *grid=tracker.getPatternEditorControl();
			if (!grid->isVisible() || !tracker.recorderLogic->getRecordMode() || tracker.playerController->isPlaying()) return true;
			const bool written=action>=FieldDigit0 && action<=FieldAlt15 ?
				state.writeField(*tracker.moduleEditor,action,edit.getCursor().inner,tracks()) :
				state.writeEntry(*tracker.moduleEditor,action,tracks(),tracker.mapEntry);
			if (written) grid->advanceRow(true);
		} else if (!state.programCommand(edit,action)) return false;
		update(true);
		return true;
	}
	void resetDocument()
	{
		advance.alpha=false;
		if (welcome || (active==FilePage && tracker.medLayout)) {
			lower=PatternPage;
			open(PlayPage);
		}
		meterOwner=nullptr;
		synthOwner=nullptr;
		pcm.reset();
		refreshSample=true;
		paletteOwner=nullptr;
		pending=None;
		palette.armed=None;
		refreshFields=true;
	}
	bool editing() const
	{
		if (!root->isVisible()) return false;
		if (shows(NotationPage) && score && score->editing()) return true;
		if (shows(SamplePage) && samples && samples->editing()) return true;
		if (shows(LiveSynthPage) && synth && synth->editing()) return true;
		if (!page()) return false;
		if (active==FilePage && browser.focused()) return true;
		return page()->editing();
	}
	void sampleCommand(Action a,int input=0)
	{
		if (pcm.changesAudio(a) || a==PCMMonitor || a==PCMRecord)
			tracker.ensureSongStopped(true,false);
		if (const char *error=pcm.command(*tracker.moduleEditor,*tracker.playerController,a,input,
		                                  a==PCMGraph ? &samples->stroke : nullptr))
			tracker.showMessageBox(MESSAGEBOX_UNIVERSAL,error,Tracker::MessageBox_OK);
		update(true);
		tracker.updateWindowTitle();
	}
	void advanceMeters()
	{
		if (!root->isVisible()) return;
		auto &doc=*tracker.moduleEditor;
		auto &player=*tracker.playerController;
		const unsigned now=PPGetTickCount();
		auto &notes=player.displayNoteEvents();
		const bool running=player.isPlaying() && !player.isPaused();
		// Invalidate the last overlay even with no events left to decay.
		// Also discard triggers still queued when the transport stops.
		if (meterOwner!=&doc || (moving && !running)) {
			meterOwner=&doc;
			meters={};
			lastDecay=now;
			notes.discard();
			metersChanged=true;
		}
		moving=running;
		const auto &h=doc.getModule()->header;
		const int first=ClassicGrid(tracks(),tracker.medOptions.eightColumns).bank(doc.getPatternEditor()->getCursor().channel);
		const int offset=(h.flags&XModule::MODULE_MEDTIMING)?h.med.noteOffset:36;
		metersChanged|=meters.advance(notes,now,lastDecay,offset+h.med.playTranspose,first,meterBank!=first,
		                            options.effects[0],options.effects[Meters-History]);
		historyChanged|=metersChanged;
		meterBank=first;
	}
	void tick()
	{
		if (pcm.live()) {
			if (tracker.screen->getModalControl()) pcm.leave();
			else {
				Action a=pcm.poll(PPGetTickCount());
				if (a!=None) { sampleCommand(a); return; }
			}
			refreshSample=true;
		}
		update();
	}
	bool handleInput(PPEvent *event)
	{
		if (pcm.mode()!=MEDRecorder::Idle && !tracker.forwardingMidi) {
			auto id=event->getID();
			const Action a=PPUIMEDSample::recorderAction(pcm.mode(),event);
			if (a!=None) sampleCommand(a);
			return id!=eKeyUp;
		}
		// Cocoa may deliver eKeyChar before eKeyDown and SDL after it.
		// The classic grid handles each physical key just once, even if
		// field advance moves the cursor during the key press.
		const bool classicKeys=root->isVisible() && tracker.editMode==EditModeOctaMED4 &&
			!tracker.forwardingMidi && !welcome && shows(PatternPage) && !state.trans.picking &&
			!editing() && !tracker.isActiveEditing();
		if (classicKeys && event->getID()==eKeyChar) return true;
		if (event->getID()==eLMouseDown) return false;
		bool release=event->getID()==eKeyUp;
		if (!root->isVisible() || (!release && event->getID()!=eKeyDown) || event->getDataSize()<4) return false;
		const auto *keys=static_cast<const pp_uint16 *>(event->getDataPtr());
		// Directory lists own unmodified keys. Keep the v4 page keys
		// available after Ctrl-F1 gives the browser keyboard focus.
		if (!release && !tracker.forwardingMidi && tracker.editMode==EditModeOctaMED4 &&
		    shows(FilePage) && browser.focused() && !page()->editing() &&
		    getKeyModifier()==KeyModifierCTRL && keys[0]>=VK_F1 && keys[0]<=VK_F10)
			return tracker.medAction(MEDKeys::lookup(medRawKey(keys[0],0),8,true));
		if (editing()) return false;
		if (!release && !welcome && shows(LiveSynthPage) && synth && live.count && !tracker.forwardingMidi &&
		    !(getKeyModifier()&~KeyModifierSHIFT)) {
			auto a=live.shortcut(medSynthKey(keys[0],keys[1]),getKeyModifier()&KeyModifierSHIFT,
			                     tracker.recorderLogic->getRecordMode());
			if (a!=None) {
				synthCommand(a);
				return true;
			}
		}
		if (advance.alpha && !release && !tracker.forwardingMidi && !getKeyModifier() &&
		    tracker.editMode==EditModeOctaMED4 && !tracker.isActiveEditing()) {
			const Action selection=medAlphaKey(keys[0],keys[1]);
			if (selection!=None) return tracker.medAction(selection);
		}
		if (!release && !tracker.forwardingMidi && tracker.editMode==EditModeOctaMED4 &&
		    shows(SampleList) && library && getKeyModifier()==KeyModifierALT &&
		    library->shortcut(medRawKey(keys[0],0))) return true;
		if (tracker.medOptions.ptKeys && !tracker.forwardingMidi && !tracker.isActiveEditing() &&
		    shows(PatternPage)) {
			Action action=None;
			if (tracker.ptKeys.handle(keys[0],keys[1],getKeyModifier(),release,tracker.playerController->isPlaying(),action)) {
				if (action==None) return true;
				if (MEDPageState::handles(action)) run(action,0);
				else {
					tracker.medAction(action);
					update(true);
				}
				return true;
			}
		}
		if (release) return false;
		if (classicKeys && tracker.getPatternEditorControl()->getCursorPosInner() &&
		    !(getKeyModifier()&KeyModifierCTRL)) {
			const auto raw=keys[0]==VK_DELETE ? 0x46 : medTypingKey(keys[0],keys[1]);
			const unsigned qualifier=(getKeyModifier()&KeyModifierSHIFT ? 1:0) |
			                         (getKeyModifier()&KeyModifierALT ? 16:0);
			const Action field=MEDKeys::fieldKey(raw,qualifier);
			if (field!=None) return editKey(field);
			if (raw<0x40) return true;
		}
		if (welcome) {
			open(PlayPage);
			if (keys[0]==VK_RETURN || keys[0]==VK_ESCAPE) return true;
		}
		if (shows(SamplePage) && pcm.pickingNote() && !getKeyModifier()) {
			int note=tracker.getPatternEditorControl()->ScanCodeToNote(keys[1]);
			if (note<=0 && keys[0]!=VK_ESCAPE) return false;
			if (tracker.moduleEditor->getModule()->header.flags&XModule::MODULE_MEDTIMING) note-=24;
			pcm.pickNote(note);
			update(true);
			return true;
		}
		if (active!=TransposePage || !state.trans.picking) return false;
		if (keys[0]==VK_ESCAPE) {
			// The v4 key map toggles note entry independently of TRANS.
			if (tracker.editMode==EditModeOctaMED4) return false;
			state.trans.picking=0;
		}
		else if (!state.pickTransposeNote(tracker.getPatternEditorControl()->ScanCodeToNote(keys[1]))) return false;
		update(true);
		return true;
	}
	void showBody(bool on)
	{
		auto *grid=tracker.getPatternEditorControl();
		if (samples) samples->show(grid,on && shows(SamplePage));
		if (synth) synth->show(grid,on && shows(LiveSynthPage));
		if (score) score->show(grid,on && shows(NotationPage));
		if (library) library->show(grid,on && shows(SampleList));
		if (active==FilePage) {
			browser.show(grid,on);
			grid->show(!on);
		}
		else if (lower!=PatternPage) grid->show(!on);
		else if (on) grid->show(true);
	}
	void prepareBody(Action next)
	{
		if (next==SamplePage && !samples)
			samples.reset(new PPUIMEDSample(tracker.screen,this,sampleBase,tracker.getPatternEditorControl(),
				{TrackerConfig::colorThemeMain,TrackerConfig::colorPatternEditorBackground,
				 TrackerConfig::colorPatternEditorNote,TrackerConfig::colorPatternEditorCursorLine,
				 TrackerConfig::colorSampleEditorWaveform}));
		if (next==LiveSynthPage && !synth)
			synth.reset(new PPUIMEDSynth(tracker.screen,this,synthBase,tracker.getPatternEditorControl(),
				{TrackerConfig::colorThemeMain,TrackerConfig::colorPatternEditorBackground,
				 TrackerConfig::colorPatternEditorNote,TrackerConfig::colorPatternEditorCursorLine,
				 TrackerConfig::colorSampleEditorWaveform}));
		if (next==NotationPage && !score)
			score.reset(new PPUIMEDScore(tracker.screen,this,scoreBase,tracker.getPatternEditorControl(),
				{TrackerConfig::colorThemeMain,TrackerConfig::colorPatternEditorNote,
				 TrackerConfig::colorPatternEditorBackground,TrackerConfig::colorPatternEditorCursorLine}));
		if (next==SampleList) {
			if (!library) library.reset(new PPUIMEDLibrary(tracker.screen,this,libraryBase,
				tracker.getPatternEditorControl(),&TrackerConfig::colorThemeMain,state.library));
			if (!library->begin()) deferredNotice="Could not read the MED_paths index.";
		}
	}

	void setTools(bool on)
	{
		tools=on;
		showMEDEditorTools(ui,on);
	}
	void open(Action next,Action command=None)
	{
		// Global shortcuts also reach us while a standard section covers
		// the toolbar. Restore it before moving focus to a page control.
		if (!root->isVisible()) tracker.sectionSwitcher->showUpperSection(nullptr);
		if (!root->isVisible()) return;
		auto *grid=tracker.getPatternEditorControl();
		const auto old=active,oldBody=lower;
		auto *previousPanel=page();
		const bool restore=tools;
		if (tools) setTools(false);
		const bool changed=navigate(next) || restore;
		if (!changed && command==None) return;
		if (!shows(SamplePage)) pcm.leave();
		if (oldBody!=lower) {
			liveSynth.leave();
			prepareBody(lower);
		}
		if (old!=active || welcome) {
			if (previousPanel) previousPanel->container->show(false);
			state.trans.picking=0;
			palette.armed=None;
			if (active==MiscPage) beginPalette();
		}
		if (welcome && !welcomePanel) {
			welcomePanel.reset(new PPUIControlPanel(tracker.screen,this,welcomeBase,&TrackerConfig::colorThemeMain));
			welcomePanel->mount(static_cast<PPContainer *>(ui.find(ToolbarPanel)));
			buildMEDWelcomeLayout(*welcomePanel);
			welcomePanel->setLabel(WelcomeTitle,MILKYTRACKER_VERSION_STRING);
		}
		if (welcomePanel) tracker.screen->getControlByID(welcomeBase+WelcomePanel)->show(welcome);
		ui.find(PlayPanel)->show(shows(PlayPage));
		if (active!=PlayPage) {
			auto &slot=pages[active-PlayPage];
			if (!slot) slot.reset(new Page(tracker.screen,static_cast<PPContainer *>(ui.find(ToolbarPanel)),this,active,
			                              pageBase+stride*(active-PlayPage),&TrackerConfig::colorThemeMain));
			slot->container->show(true);
		}
		if (active==FilePage) {
			browser.command=command==None ? Open : command;
			tracker.sectionSwitcher->hideBottomSection();
		} else if (old==FilePage) browser.show(grid,false);
		showBody(true);
		if (active==FilePage && old!=FilePage) browser.scan();
		tracker.screen->setFocus(active==FilePage ? static_cast<PPControl *>(browser.list) : grid,false);
		update(true);
		if (active==FilePage || old==FilePage || oldBody!=lower) tracker.screen->paint();
	}
	int tracks() const
	{
		const auto *pattern=tracker.moduleEditor->getPatternEditor()->getPattern();
		const int count=tracker.moduleEditor->getNumChannels();
		return pattern ? BlockEditor::trackCount(*pattern,count) : count;
	}
	void scorePrint(const std::string &name,bool approved=false)
	{
		if (!approved && tracker.screen->getModalControl()) return;
		auto result=state.printScore(*tracker.moduleEditor,name,approved);
		if (result.question) {
			pending=ScorePrint;
			pendingDoc=tracker.moduleEditor;
			pendingText=name;
			delete tracker.dialog;
			tracker.dialog=new FileConfirm(tracker.screen,this,result.question,state.score.print.destination(name));
			tracker.dialog->show();
		}
		deferredNotice=result.notice;
		update(true);
	}
	void scoreEvent(Action action,PPControl *control,PPEvent *event)
	{
		if (!shows(NotationPage) || !score) return;
		int value=0;
		if (action==ScorePrint) {
			std::string name;
			if (state.score.print.toFile && browser.list && !browser.name.empty()) {
				auto path=browser.list->getCurrentPathAsString();
				path.append(PPSystemString(browser.name.c_str()));
				std::unique_ptr<char[]> file(path.toASCIIZ());
				name=file.get();
			}
			scorePrint(name);
			return;
		}
		if (action==StaffClick) {
			if (event->getDataSize()!=sizeof(int)) return;
			std::memcpy(&value,event->getDataPtr(),sizeof(value));
		} else if (action>=ScoreTranspose && action<=ScoreEnd) {
			if (event->getID()!=eValueChanged) return;
			const auto text=static_cast<PPListBox *>(control)->getItem(0);
			value=std::atoi(text.getStrBuffer());
		} else if (action>=ScoreValue && action<=ScoreValueLast) value=getKeyModifier()&KeyModifierSHIFT;
		const char *error=state.scoreCommand(*tracker.moduleEditor,action,value,score->bar(),tracks(),
			tracker.playerController->isPlaying(),tracker.recorderLogic->getRecordMode());
		if (error && !tracker.screen->getModalControl()) {
			pending=None;
			delete tracker.dialog;
			tracker.dialog=new PPDialogBase(tracker.screen,this,PP_DEFAULT_ID,error,PPDialogBase::MessageBox_OK);
			tracker.dialog->show();
		}
		update(true);
	}
	explicit MEDPanel(Tracker &t):tracker(t),ui(t.screen,this,base,&TrackerConfig::colorThemeMain),
		state(t.medState()),footer(t.screen,0x90000,&TrackerConfig::colorThemeMain,meters),browser(t.screen,this)
	{
		tracker.editorPreferences(false,advance,options.effects);
		buildMEDEditorLayout(ui,t.screen->getWidth(),MILKYTRACKER_VERSION_STRING);
		root=t.screen->getControlByID(base+EditorPanel);
		root->show(false);
#ifndef SYNTH
		ui.find(LiveSynthPage)->enable(false);
#endif
	}
	void syncGridWidth(int width)
	{
		// The ordinary keyboard navigation and selection code uses this
		// limit. Scopes and playback continue to follow the whole song.
		if (width>0 && tracker.getPatternEditor()->getNumChannels()!=width)
			tracker.getPatternEditorControl()->setNumVisibleChannels(width);
	}
	int headerHeight() const
	{
		return root->isVisible() ? root->getSize().height : int(TrackerPanelState::HeaderHeight);
	}
	void resize(int available)
	{
		auto *grid=tracker.getPatternEditorControl();
		const int h=footer.layout(root->isVisible(),grid->getLocation().y,available);
		grid->setSize(PPSize(tracker.screen->getWidth(),std::max(1,h)));
		if (root->isVisible()) showBody(true);
	}
	void show(bool on)
	{
		auto *grid=tracker.getPatternEditorControl();
		const int before=headerHeight();
		root->show(on);
		const int delta=headerHeight()-before;
		if (delta) {
			// Preserve the bottom edge reserved for tabs and standard sections.
			const int available=grid->getSize().height+footer.height()-delta;
			auto pos=grid->getLocation();
			pos.y+=delta;
			grid->setLocation(pos);
			resize(available);
		}
		if (!on) {
			if (tools) setTools(false);
			pcm.leave();
			meterOwner=nullptr;
			palette.armed=None;
			advance.alpha=false;
			state.afterLast=false;
			if (tracker.moduleEditor) syncGridWidth(tracker.moduleEditor->getNumChannels());
		}
		grid->setNavigation(on ? static_cast<PatternEditorControl::Navigation *>(this) : tracker.editNavigation);
		grid->setPresentation(on ? this : nullptr);
		grid->setGridOptions(tracker.medOptions);
		showBody(on);
		if (on) update(true);
	}
	void update(bool force=false)
	{
		if (!root->isVisible()) return;
		if (deferredNotice && !tracker.screen->getModalControl()) {
			delete tracker.dialog;
			tracker.dialog=new PPDialogBase(tracker.screen,this,PP_DEFAULT_ID,deferredNotice,PPDialogBase::MessageBox_OK);
			deferredNotice=nullptr;
			pending=None;
			tracker.dialog->show();
		}
		auto &doc=*tracker.moduleEditor;
		auto &player=*tracker.playerController;
		const auto &module=*doc.getModule();
		const auto &h=module.header;
		MEDStatusView next={};
		mp_sint32 bpm,ticks;
		next.link=player.linkTempo();
		player.getSpeed(bpm,ticks);
		readMEDTempo(next,module,bpm,ticks,true,player.externalBPM());
		next.orderCount=h.ordnum;
		next.order=doc.getCurrentOrderIndex();
		if (player.isPlaying() || next.order!=next.orderCount-1 || meterOwner!=&doc) state.afterLast=false;
		if (state.afterLast) ++next.order;
		std::memcpy(next.orders,h.ord,next.orderCount);
		next.playing=player.isPlaying();
		const int seconds=next.playing ? int(player.getPlayTime()) : 0;
		next.patternPlay=player.isPlayingPattern();
		next.filter=player.getAmigaFilter();
		next.stSlides=!h.med.slideFirstTick;
		next.decimal=h.med.decimalVolume;
		int instrument=doc.getCurrentInstrumentIndex();
		char text[64];
		if (instrument>=0 && instrument<doc.getNumInstruments())
			doc.getInstrumentName(instrument,next.instrument,ModuleEditor::MAX_INSTEXT);
		const int width=tracks();
		syncGridWidth(width);
		const int bank=doc.getPatternEditor()->getCursor().channel&~15;
		if (bank!=shownBank) force=true;
		shownBank=bank;
		if (active==RangePage) {
			auto &s=doc.getPatternEditor()->getSelection();
			if (selectionStart!=s.start || selectionEnd!=s.end) force=true;
			selectionStart=s.start;
			selectionEnd=s.end;
		}
		unsigned mask=0;
		for (int i=0;i<16;++i)
			if (bank+i>=width || tracker.muteChannels[bank+i]) mask|=1u<<i;
		next.ins=instrument+1;
		next.block=doc.getCurrentPatternIndex();
		next.blockCount=h.patnum;
		next.octave=octave;
		next.entry=tracker.recorderLogic->getRecordMode();
		next.step=tracker.getPatternEditorControl()->getRowInsertAdd();
		next.chord=tracker.mapChord;
		next.songNumber=doc.getMEDCollection().songNumber();
		next.songCount=doc.getMEDCollection().songCount();
		char song[64]={};
		doc.getTitle(song,ModuleEditor::MAX_TITLETEXT);
		// PPListBox sends eValueChanged before it leaves edit mode. Keep
		// the refresh pending until the field accepts the committed value.
		if (refreshFields && (!page() || !page()->editing())) {
			force=true;
			refreshFields=false;
		}
		if (synthOwner!=&doc && shows(LiveSynthPage)) {
			liveSynth.leave();
			live={};
			synthOwner=&doc;
			refreshSynth=true;
		}
		if (shows(SamplePage) && samples && !tracker.screen->getModalControl() &&
		    (force || view.ins!=next.ins || refreshSample)) {
			refreshSample=samples->editing();
			MEDSampleView waveform={};
			pcm.refresh(doc,waveform);
			samples->update(waveform);
		}
		if (shows(LiveSynthPage) && synth && !tracker.screen->getModalControl() &&
		    (force || view.ins!=next.ins || refreshSynth)) {
			liveSynth.refresh(doc,live,true);
			refreshSynth=false;
			synth->update(live);
		}
		if (shows(NotationPage) && score) {
			auto &edit=*doc.getPatternEditor();
			if (state.bindScore(doc)) force=true;
			if (edit.getPattern())
				score->update(state.score,*edit.getPattern(),tracks(),module,
				              instrument+1,edit.getCursor().row,force || view.ins!=next.ins || view.block!=next.block);
		}
		if (next.playing!=view.playing || next.entry!=view.entry || next.block!=view.block)
			tracker.mapEntry.cancel();
		const bool overlayChanged=view.playing!=next.playing || view.soundMode!=next.soundMode;
		if (!force && seconds==elapsed && !(view.link!=next.link) && view.block==next.block && view.ins==next.ins && !std::strcmp(view.instrument,next.instrument) &&
		    view.octave==next.octave && view.chord==next.chord && !std::strcmp(title,song) &&
		    view.entry==next.entry && view.step==next.step && mask==muted && next.order==view.order &&
		    next.blockCount==view.blockCount && next.songNumber==view.songNumber && next.songCount==view.songCount &&
		    next.orderCount==view.orderCount && next.bpm==view.bpm && next.ticks==view.ticks &&
		    next.soundMode==view.soundMode && next.playing==view.playing && next.patternPlay==view.patternPlay &&
		    next.spd==view.spd && next.filter==view.filter && next.splitHQ==view.splitHQ &&
		    next.stSlides==view.stSlides && next.decimal==view.decimal &&
		    !std::memcmp(next.orders,view.orders,sizeof(view.orders))) {
			updateMeters(false);
			return;
		}
		updateMEDPlayLayout(ui,options,next,force ? nullptr : &view);
		updateMEDStatusLayout(ui,next,force ? nullptr : &view);
		view=next;
		updateMeters(force || overlayChanged);
		std::strcpy(title,song);
		const char *notice=shows(SamplePage) && samples ? samples->notice() : nullptr;
		if (active==MiscPage && palette.armed!=None) notice=palette.warning();
		ui.setLabel(SongTitleValue,title);
		elapsed=seconds;
		footer.update(title,notice,view.entry,width);
		if (next.link.enabled) next.link.format(text,sizeof(text));
		else if (footer.height()) std::snprintf(text,sizeof(text),"TIMER  %02d:%02d",seconds/60,seconds%60);
		else std::snprintf(text,sizeof(text),"%.29s",notice ? notice : title);
		ui.setLabel(EditorTempo,text);
		for (int i=PlayPage;i<=RangePage;++i) ui.select(i,shows(Action(i)));
		for (auto key:{SampleList,SamplePage,LiveSynthPage,NotationPage,PatternPage}) ui.select(key,shows(key));
		muted=mask;
		for (int i=0;i<16;++i) {
			auto *key=tracker.screen->getControlByID(base+Mute0+i);
			key->enable(bank+i<width);
			ui.select(Mute0+i,!(muted&(1u<<i)));
		}
		refresh();
		if (!tracker.screen->getModalControl()) tracker.screen->paintControl(root);
	}

	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		// Toolbar buttons keep the keyboard focus in PPUI. Finish the edit
		// before using its path, even if the user did not press Return.
		if (active==FilePage && event->getID()==eCommand) {
			for (auto id:{Directory,AcceptFile})
				static_cast<PPListBox *>(page()->find(id))->commitChanges();
		}
		if (active==FilePage && (browser.isList(sender) || event->getID()==eFileSystemChanged)) {
			if (event->getID()==eFileSystemChanged) browser.scan();
			else if (event->getID()==eSelection || event->getID()==eConfirmed) {
				if (auto *file=browser.selection(sender,event->getID()==eConfirmed)) browser.accept(file);
			} else return 0;
			update(true);
			browser.repaint();
			return 0;
		}
		if (active==FilePage && event->getID()==eConfirmed && sender==page()->find(AcceptFile)) {
			browser.accept();
			return 0;
		}
		if (shows(SampleList) && library &&
		    (event->getID()==eCommand || event->getID()==eSelection)) {
			const int local=static_cast<PPControl *>(sender)->getID()-libraryBase;
			if (local>=SelectName && local<=SavePathsSystem) {
				libraryCommand(library->handle(Action(local)));
				return 0;
			}
		}
		const bool repeat=event->getID()==eCommandRepeat;
		if (!repeat && event->getID()!=eCommand && event->getID()!=eValueChanged) return 0;
		auto *control=static_cast<PPControl *>(sender);
		int id=control->getID();
		if (repeat) {
			const int command=id-pageBase-stride*(active-PlayPage);
			if (active==VolumePage) {
				if (MEDVolumeView::arrow(command)<0) return 0;
			} else if (active==InstrumentPage) {
				if (!MEDInstrumentView::repeats(command)) return 0;
			} else if (active!=TransposePage || (command!=PlayTransposeDown && command!=PlayTransposeUp)) return 0;
		}
		if (id==welcomeBase+PlayPage) {
			open(PlayPage);
			return 0;
		}
		if (welcome && id!=base+About) open(PlayPage);
		if (id>=sampleBase && id<sampleBase+ActionCount) {
			if (!shows(SamplePage) || !samples) return 0;
			const auto a=Action(id-sampleBase);
			if (a==PCMLoad || a==PCMSave) open(FilePage,a==PCMLoad ? LoadSample : SaveSample);
			else {
				int input=0;
				if (a>=PCMLength && a<=PCMPhase) {
					if (event->getID()!=eValueChanged) return 0;
					const char *str=static_cast<PPListBox *>(control)->getItem(0).getStrBuffer();
					refreshSample=true;
					if (!MEDSampleEditor::number(str,input)) return 0;
				}
				sampleCommand(a,input);
			}
			return 0;
		}
		if (id>=synthBase && id<synthBase+ActionCount) {
			if (shows(LiveSynthPage) && synth)
				synthEvent(Action(id-synthBase),control,event);
			return 0;
		}
		if (id>=scoreBase+StaffClick && id<=scoreBase+ScoreLast) {
			scoreEvent(Action(id-scoreBase),control,event);
			return 0;
		}
		int value=0;
		const bool child=id>=pageBase;
		const int local=child ? id-pageBase-stride*(active-PlayPage) : id-base;
		if (local<=None || local>=ActionCount) return 0;
		auto action=Action(local);
		if (!child && action==EditorTools) {
			setTools(!tools);
			tracker.screen->paintControl(root);
			return 0;
		}
		if (!child && tools && action!=PrevBlock && action!=NextBlock)
			setTools(false);
		if (action==SampleFilter && (getKeyModifier()&KeyModifierSHIFT)) action=WriteFilter;
		std::string text;
		if (event->getID()==eValueChanged) {
			if (action==SetBPM || action==SetTicks || action==SetPlayTranspose || action==SampleLevel ||
			    (action>=RedLevel && action<=BlueLevel)) {
				value=static_cast<PPSlider *>(control)->getCurrentValue();
			} else {
				if (!child || !page()) return 0;
				auto *field=static_cast<PPListBox *>(control);
				text=field->getItem(0).getStrBuffer();
				refreshFields=true;
				if (action!=InstrumentName && action!=SetAnnotation && action!=Directory && action!=AcceptFile) {
					// Empty native integer gadgets acknowledge zero. The page
					// command applies the same lower limit for both backends.
					if (text.empty() && (action==SetTrackVolume || action==SetMasterVolume ||
					                     action==EchoDistance || action==EchoMinimum)) text="0";
					char *end=nullptr;
					const long n=std::strtol(text.c_str(),&end,10);
					if (end==text.c_str() || *end || n< -99999999 || n>99999999) return 0;
					value=int(n);
				}
			}
		} else if (action==PitchUp || action==PitchDown)
			value=MEDInstrumentView::pitchStep(getKeyModifier()&KeyModifierSHIFT);
		action=recordingAction(action,getKeyModifier()&KeyModifierSHIFT,value);
		if (!child) action=options.resolve(action,value,view);
		if (child && (action==FileInfo || action==AddPaths || action==RemovePaths || action==NoteB ||
		              action==EightColumns || action==MouseCursor || action==PTKeys)) {
			tracker.medOptions.toggle(action);
			if (action==NoteB) {
				auto *grid=tracker.getPatternEditorControl();
				grid->setGridOptions(tracker.medOptions);
				if (grid->isVisible()) tracker.screen->paintControl(grid);
			}
			update(true);
			return 0;
		}
		if (child && active==FilePage && browser.handle(action,text)) {
			update(true);
			browser.repaint();
			return 0;
		}
		if (child && active==MiscPage && misc(action,value)) {
			update(true);
			return 0;
		}
		if (child && MEDPageState::handles(action)) {
			run(action,value,text.c_str());
			return 0;
		}
		if (action!=None) tracker.medAction(action,value);
		update(true);
		return 0;
	}
	PPUIMEDBrowser *files() { return active==FilePage ? &browser : nullptr; }
	const MEDPlayView &current() const { return view; }
};

Action Tracker::medPad(unsigned raw) const
{
	const auto &keys=medLayout && medPanel ? medPanel->advance : standardKeys;
	if (raw==0x40) return MEDKeys::spaceKey(keys.spaceDelete,playerController->isPlaying(),
	                                      patternEditorControl->getCursorPosInner());
	return MEDKeys::keypad(raw,keys.instrumentPad,keys.map2);
}

void Tracker::resetMEDDocument()
{
	standardKeys.alpha=false;
	mapEntry.cancel();
	if (medCommands) medCommands->resetDocumentState();
	if (medPanel) medPanel->resetDocument();
}
bool Tracker::editingMEDField() const { return medPanel && medPanel->editing(); }
bool Tracker::handleMEDPanelInput(PPEvent *event) { return medPanel && medPanel->handleInput(event); }

void Tracker::setChordMode(bool enabled)
{
	if (mapChord==enabled) return;
	mapEntry.cancel();
	mapChord=enabled;
	auto *panel=static_cast<PPContainer *>(screen->getControlByID(CONTAINER_PATTERN));
	auto *button=static_cast<PPButton *>(panel->getControlByID(BUTTON_PATTERN_CHORD));
	button->setPressed(enabled);
	if (panel->isVisible()) screen->paintControl(button);
}

int Tracker::chordTrack(int source,bool pressed)
{
	if (!mapChord) return -1;
	auto &edit=*moduleEditor->getPatternEditor();
	const int current=edit.getCursor().channel;
	const int tracks=medLayout && medPanel ? medPanel->tracks() : edit.getNumChannels();
	return pressed ? medState().nextChordTrack(mapEntry,source,current,tracks) :
	                 medState().finishChordTrack(mapEntry,source,current,tracks);
}

// The keyboard, PTKEY and BLOCK/RANGE buttons all operate on one
// buffer. Switching layouts does not create or discard a clipboard.
MEDPageState &Tracker::medState()
{
	if (!medCommands) medCommands.reset(new MEDPageState);
	return *medCommands;
}

pp_int32 Tracker::UPPERSECTIONDEFAULTHEIGHTWOINS()
{
	return medPanel ? medPanel->headerHeight() : int(TrackerPanelState::HeaderHeight);
}

void Tracker::resizePatternEditor(int available)
{
	if (medPanel) medPanel->resize(available);
	else getPatternEditorControl()->setSize(PPSize(screen->getWidth(),available));
}

void Tracker::showMEDPanel(bool show)
{
	if (!show) mapEntry.cancel();
	ptKeys.reset();
	if (show && !medPanel) medPanel=new MEDPanel(*this);
	if (medPanel) medPanel->show(show);
}

void Tracker::advanceMEDMeters()
{
	if (medPanel) medPanel->advanceMeters();
}

void Tracker::updateMEDPanel()
{
	if (medPanel) medPanel->tick();
}

void Tracker::disposeMEDPanel()
{
	delete medPanel;
	medPanel=nullptr;
	delete editNavigation;
	editNavigation=nullptr;
}

#ifdef SYNTH
void Tracker::configureSynthBrowser(DialogInstrumentSynth &editor)
{
	if (medLayout && medPanel)
		editor.useFilePage(getPatternEditorControl(),medPanel->files());
}
#endif

class Tracker::RemoveInstrumentDialog final : public PPDialogBase, private DialogResponder
{
	Tracker &tracker;
	ModuleEditor *owner;
	const int count;
public:
	RemoveInstrumentDialog(Tracker &t,const char *question) :
		PPDialogBase(t.screen,this,PP_DEFAULT_ID,question,PPDialogBase::MessageBox_OKCANCEL),
		tracker(t),owner(t.moduleEditor),count(owner->getNumInstruments()) {}

	pp_int32 ActionOkay(PPObject *) override
	{
		if (tracker.moduleEditor==owner && owner->getNumInstruments()==count)
			tracker.changeInstrumentCount(RemoveInstrument,true);
		return 0;
	}
};

void Tracker::changeInstrumentCount(Action action,bool approved)
{
	auto &doc=*moduleEditor;
	const int previous=doc.getCurrentInstrumentIndex();
	const auto reply=MEDPageState::changeInstrumentCount(doc,action,approved);
	if (reply.question) {
		delete dialog;
		dialog=new RemoveInstrumentDialog(*this,reply.question);
		dialog->show();
		return;
	}
	if (reply.notice) {
		showMessageBox(MESSAGEBOX_UNIVERSAL,reply.notice,MessageBox_OK);
		return;
	}
	updateInstrumentsListBox(false);
	if (previous!=doc.getCurrentInstrumentIndex()) {
		listBoxInstruments->setSelectedIndex(doc.getCurrentInstrumentIndex(),false);
		listBoxSamples->setSelectedIndex(0);
		selectInstrument(doc.getCurrentInstrumentIndex()+1);
	} else sectionInstruments->update(false);
	updateWindowTitle();
	screen->update();
}

bool Tracker::medAction(Action action,int value)
{
	auto &doc=*moduleEditor;
	auto &edit=*doc.getPatternEditor();
	auto pos=edit.getCursor();
	auto *grid=getPatternEditorControl();
	const bool stopped=!playerController->isPlaying();
	if (MEDNavigation::instrumentShortcut(action)) {
		if (medLayout && medPanel) return medPanel->instrumentKey(action);
		if (action==FocusLoopStart) return false;
		openInstrumentFields(action);
		return true;
	}
	if (!medLayout && (action==BlockPage || MEDBlockMenu::opensDialog(action))) {
		openBlockMenu(action);
		return true;
	}
	if (medLayout && medPanel && (medPanel->octaveCommand(action) || medPanel->sequenceCommand(action,value))) return true;
	if (medLayout && medPanel && editMode==EditModeOctaMED4 && grid->isVisible() &&
	    (action==FieldLeft || action==FieldRight || action==CursorLeft || action==CursorRight ||
	     action==ScreenLeft || action==ScreenRight)) return medPanel->moveField(action);
	const int bank=pos.channel&~15;
	if (!medLayout) {
		if (action>=EditOctave1 && action<=EditOctave8) {
			setOctave(1+action-EditOctave1);
			return true;
		}
		if (standardKeys.toggle(action)) {
			enableEditNavigation(action!=AuditionRow);
			return true;
		}
		if (action==SpaceDelete) { standardKeys.spaceDelete=!standardKeys.spaceDelete; return true; }
		if (action==FieldDigit0 && pos.inner && !standardKeys.alpha) {
			if (stopped && grid->isVisible() && recorderLogic->getRecordMode() &&
			    MEDPageState::writeStandardField(edit,pos.inner,0)) grid->advanceRow(true);
			return true;
		}
		if (action>=ClearProgram && action<=PickBuffer) return medState().programCommand(edit,action);
		if (action==LevelUp || action==LevelDown) {
			medState().execute(doc,*playerController,action,0,false);
			updateWindowTitle();
			return true;
		}
	}
	const int width=medLayout && medPanel ? medPanel->tracks() : int(doc.getNumChannels());
	if (action==ArmTrack) {
		const int i=bank+value;
		if (i>=0 && i<width) {
			bool armed=playerController->toggleRecordingChannel(i);
			grid->recordChannel(i,armed);
			if (scopesControl) scopesControl->recordChannel(i,armed);
			screen->paintControl(grid);
		}
		return true;
	}
	if (action>=Mute0 && action<=Mute15) {
		const int i=bank+action-Mute0;
		if (i<width) {
			muteChannels[i]=!muteChannels[i];
			playerController->muteChannel(i,muteChannels[i]);
			grid->muteChannel(i,muteChannels[i]);
			if (scopesControl) scopesControl->muteChannel(i,muteChannels[i]);
			screen->paintControl(grid);
		}
		return true;
	}
	if (medPanel && medLayout && action>=PlayPage && action<=RangePage) {
		medPanel->open(action);
		return true;
	}
	if (medPanel && medLayout && MEDFileView::operation(action)) {
		medPanel->open(FilePage,action);
		return true;
	}
	int target;
	if (MEDPageState::instrumentCommand(doc,action,medLayout && medPanel ? &medPanel->advance : &standardKeys,target)) {
		if (target>=0) {
			listBoxInstruments->setSelectedIndex(target,false);
			selectInstrument(target+1);
			if (listBoxInstruments->isVisible()) screen->paintControl(listBoxInstruments);
		}
		if (medLayout && medPanel) medPanel->update(true);
		return true;
	}
	if (action==MarkRow || action==InsertTrack || action==DeleteTrack ||
	    (action>=CutTrack && action<=PasteBlock) || (action>=RangeSlide1 && action<=RangeSlideVolume) ||
	    action==SampleFilter || action==WriteFilter) {
		if (!grid->isVisible() && action!=SampleFilter) return true;
		if (medLayout && medPanel) return medPanel->editKey(action);
		medState().execute(doc,*playerController,action,value,recorderLogic->getRecordMode());
		screen->paintControl(grid);
		updateWindowTitle();
		return true;
	}
	if (!medLayout && (action==HoldNote || action==HoldChord || (action>=PickKey0 && action<=WriteKey9))) {
		auto &state=medState();
		if (!state.programCommand(edit,action) && grid->isVisible() && stopped && recorderLogic->getRecordMode() &&
		    state.writeEntry(doc,action,width,mapEntry)) grid->advanceRow(true);
		return true;
	}
	if (medPanel && medLayout && (action==SpaceDelete || action==LevelDown || action==LevelUp ||
	    (action>=FieldDigit0 && action<=FieldAlt15) ||
	    (action>=ClearProgram && action<=PickBuffer) || (action>=PadInstrument0 && action<=WriteKey9) ||
	    action==HoldNote || action==HoldChord || action==ToggleAdvance || (action>=AuditionRow && action<=AdvanceFieldLeft)))
		return medPanel->editKey(action);
	using CellEdit=MEDPageState::CellEdit;
	const auto result=MEDPageState::editCell(edit,action,width,
		grid->isVisible() && stopped && recorderLogic->getRecordMode());
	if (result!=CellEdit::Unhandled) {
		if (result==CellEdit::Advance) grid->advanceRow(true,false);
		if (result!=CellEdit::Ignored) screen->paintControl(grid);
		return true;
	}
	switch (action) {
	case TracksOn: case TracksOff:
		for (int i=0;i<16 && bank+i<width;++i)
			if (bool(muteChannels[bank+i])!=(action==TracksOff)) medAction(Action(Mute0+i));
		break;
	case SetSpacing:
		if (value>=1 && value<=16) {
			mapSpacing=value;
			if (grid->getRowInsertAdd()) grid->setRowInsertAdd(value);
			updatePatternAddAndOctave();
		}
		break;
	case ClearInstrument: sectionInstruments->handleZapInstrument(); break;
	case LoadInstrument: loadType(FileTypes::FileTypeSongAllInstruments); break;
	case LoadSample: loadType(FileTypes::FileTypeSongAllSamples); break;
	case ResetMidiEffects: medState().execute(doc,*playerController,action,0,false); break;
	case Play: playerLogic->playSong(0,0); break;
	case Stop: eventKeyDownBinding_Stop(); break;
	case RecordSong: case RecordBlock:
		setFollowSong(true);
		if (editMode==EditModeMilkyTracker) screen->setFocus(grid);
		else if (!recorderLogic->getRecordMode()) eventKeyDownBinding_ToggleFT2Edit();
		grid->setChannel(pos.channel,0);
		if (action==RecordSong) playerLogic->playSong(0,0);
		else eventKeyDownBinding_PlayPattern();
		break;
	case CursorLeft: case CursorRight:
		grid->setChannel(pos.channel+(action==CursorLeft ? -1 : 1),0);
		screen->paintControl(grid);
		break;
	case PlayBlock: eventKeyDownBinding_PlayPattern(); break;
	case ContinueSong: playerLogic->playSong(pos.row); break;
	case ContinueBlock: playerLogic->playPosition(); break;
	case ToggleEntry:
		mapEntry.cancel();
		if (editMode==EditModeMilkyTracker) eventKeyDownBinding_Edit();
		else eventKeyDownBinding_ToggleFT2Edit();
		break;
	case CycleOctave: setOctave(edit.getCurrentOctave()>=8 ? 1 : edit.getCurrentOctave()+1); break;
	case ToggleChord: setChordMode(!mapChord); break;
	case AutoSpace:
		if (grid->getRowInsertAdd()) {
			mapSpacing=grid->getRowInsertAdd();
			grid->setRowInsertAdd(0);
		} else grid->setRowInsertAdd(mapSpacing);
		updatePatternAddAndOctave();
		break;
	case Octave12: case Octave23: case Octave34: case Octave45: case Octave56:
		setOctave(2+action-Octave12);
		break;
	case RowStart: case RowQuarter: case RowMiddle: case RowThreeQuarters: case RowLast:
		if (stopped && edit.getNumRows()) grid->setRow(MEDKeys::destination(action,edit.getNumRows()));
		break;
	case FirstOrder: case LastOrder: case PrevOrder: case NextOrder: case SetOrder:
	case Longer: case Shorter: case SeqOrder: case CloneOrder: case IncRepeat: case DecRepeat:
	case InsertOrder: case InsertAdvance: case DuplicateOrder: case DeleteOrder: case IncBlock: case DecBlock: {
		using Result=MEDPageState::SequenceResult;
		const auto length=doc.getNumOrders();
		const auto change=medState().sequenceCommand(doc,*playerController,action,value,false);
		if (change==Result::Repeat) updateSongRepeat();
		if (length!=doc.getNumOrders()) {
			updateSongRepeat(false);
			updateSongLength(change==Result::Length);
			sectionHDRecorder->adjustOrders();
		}
		// Only follow the order when selecting or editing it. Changing
		// length or repeat alone keeps a separately opened pattern.
		if (change==Result::Moved || change==Result::Edited)
			setOrderListIndex(doc.getCurrentOrderIndex());
		break;
	}
	case AddInstrument: case RemoveInstrument: changeInstrumentCount(action); break;
	case ToggleInstrument: enableInstrument(!grid->isInstrumentEnabled()); break;
	case ToggleRotation:
		edit.rotation.toggle(doc.getCurrentInstrumentIndex()+1);
		updateRoundRobin();
		screen->update();
		break;
	case MoreChannels: case FewerChannels:
		setModuleNumChannels(channelCount(doc.getNumChannels(),action,TrackerConfig::numPlayerChannels));
		break;
	case NextOctave: case PrevOctave:
		edit.setCurrentOctave(1+adjustOctave(edit.getCurrentOctave()-1,action));
		updatePatternAddAndOctave();
		break;
	case MoreStep: case LessStep:
		grid->setRowInsertAdd(adjustStep(grid->getRowInsertAdd(),action));
		updatePatternAddAndOctave();
		break;
	case PrevBlock: eventKeyDownBinding_PreviousPattern(); break;
	case MoreRows: case FewerRows: case Expand: case Shrink:
		if (MEDPageState::resizePattern(edit,action)) updatePatternLength();
		break;
	case NextBlock:
		if (!medLayout || doc.getCurrentPatternIndex()+1<doc.getModule()->header.patnum)
			eventKeyDownBinding_NextPattern();
		break;
	case ToggleTempoMode: case SetBPM: case SetTicks: case Slower: case Faster: case FewerTicks: case MoreTicks:
	case Channels4: case Channels5: case Channels6: case Channels7: case Channels8:
	case SplitHQ: case Hex: case Decimal: case ToggleSTSlides:
		if (medLayout && medPanel) applyMEDPlayAction(doc,playerController,medPanel->current(),action,value,true);
		else applyMEDPlayAction(doc,playerController,MEDPlayView{},action,value,false);
		updateSpeed();
		break;
	case SamplePage:
		if (!medLayout || !medPanel || (getKeyModifier()&KeyModifierSHIFT)) {
			if (medLayout && medPanel) medPanel->open(PatternPage);
			eventKeyDownBinding_InvokeSectionSamples();
			break;
		}
		// Fall through to the shared lower page selector.
	case SampleList: case NotationPage: case PatternPage:
		if (medPanel && medLayout) medPanel->open(action);
		else eventKeyDownBinding_InvokeMainScreen();
		break;
	case Open: eventKeyDownBinding_Open(); break;
	case Save: eventKeyDownBinding_Save(); break;
	case Instruments: eventKeyDownBinding_InvokeSectionInstruments(); break;
	case Samples: eventKeyDownBinding_InvokeSectionSamples(); break;
#ifdef SYNTH
	case LiveSynthPage:
		if (medPanel && medLayout && !(getKeyModifier()&KeyModifierSHIFT)) {
			medPanel->open(action);
			break;
		}
		action=SynthEditor;
		// Fall through to the combined editor on Shift-SYNTH.
	case SynthEditor: case MEDSynth: case MEDHybrid: case MessageEditor:
		if (screen->getModalControl()) return false;
		delete dialog;
		dialog=new DialogInstrumentSynth(screen,nullptr,doc,*playerMaster,action);
		configureSynthBrowser(*static_cast<DialogInstrumentSynth *>(dialog));
		dialog->show();
		break;
#endif
	case EditorHelp: eventKeyDownBinding_InvokeHelp(); break;
	case MidiSettings: showMidiPage(false); break;
	case InstrumentMidi: showMidiPage(true); break;
	case Settings: eventKeyDownBinding_InvokeSectionSettings(); break;
	case Quick: eventKeyDownBinding_InvokeSectionQuickOptions(); break;
	case Advanced:
		eventKeyDownBinding_InvokeSectionAdvancedEdit(); break;
	case Transpose: eventKeyDownBinding_InvokeSectionTranspose(); break;
	case SaveClassicPrefs: editorPreferences(true,standardKeys); break;
	case Quit: handleQuit(); break;
	case ClearAllConfirmed: case ClearSequence: {
		ensureSongStopped(true,false);
		Zapper zap(*this);
		if (action==ClearAllConfirmed) zap.zapAll();
		else zap.zapSong();
		screen->paint();
		break;
	}
	case Optimize: eventKeyDownBinding_InvokeSectionOptimize(); break;
	case About:
		if (medPanel && medLayout) medPanel->open(About);
		else eventKeyDownBinding_InvokeSectionAbout();
		break;
	default: return false;
	}
	return true;
}

void Tracker::refreshMEDEdit(TrackerActions::Action action)
{
	using namespace TrackerActions;
	if (action==InstrumentName || action==ClearInstrumentName) updateInstrumentsListBox(false);
	if (action>=AppendBlock && action<=JoinBlock) {
		const int target=moduleEditor->getCurrentPatternIndex();
		updateOrderlist(false);
		moduleEditor->setCurrentPatternIndex(target);
	}
	if (action>=Width4 && action<=Width16) setNumChannels(moduleEditor->getNumChannels(),false);
	updatePattern(false);
	updateWindowTitle();
}

// Standard layout uses the same index and operations as the classic lower panel.
class Tracker::LibraryDialog final : public PPDialogBase, private TrackerUI,
                                     private PPUILibrary, private DialogResponder
{
	Tracker &tracker;
	PPStaticText *status,*notice;
	PPButton *modes[3];
	std::unique_ptr<FileConfirm> confirm;
	Action pending=None;
	std::string target;
	ModuleEditor *owner=nullptr;
	int instrument=-1;

	void create(const Item &item) override
	{
		auto *box=getMessageBoxContainer();
		auto moved=item;
		moved.x+=box->getLocation().x;
		moved.y+=box->getLocation().y;
		const PPPoint p(moved.x,moved.y);
		const int id=MESSAGEBOX_CONTROL_USER1+item.id;
		if (item.kind==List) box->addControl(makeList(parentScreen,this,MESSAGEBOX_CONTROL_USER1,moved));
		else if (item.kind==Label) {
			status=new PPStaticText(id,parentScreen,this,p,"",true);
			status->setFont(PPFont::getFont(PPFont::FONT_TINY));
			box->addControl(status);
		} else if (item.kind==Button) {
			auto *button=new PPButton(id,parentScreen,this,p,PPSize(item.width,item.height));
			button->setFont(PPFont::getFont(PPFont::FONT_TINY));
			button->setText(item.text);
			if (item.id>=ForgetName && item.id<=ArmDelete) modes[item.id-ForgetName]=button;
			box->addControl(button);
		}
	}
	void endPanel() override {}
	void showStatus() override
	{
		char line[100];
		model.summary(line,48);
		status->setText(line);
		for (int i=0;i<3;++i) modes[i]->setPressed(model.armedAction()==ForgetName+i);
	}
	void command(Action action,bool approved=false)
	{
		auto *browser=action==ListAddDir ? tracker.sectionDiskMenu->getListBoxFiles() : nullptr;
		auto reply=LibraryCommand::run(tracker,*this,action,browser,target,approved);
		if (reply.question) {
			pending=action;
			owner=tracker.moduleEditor;
			instrument=owner->getCurrentInstrumentIndex();
			show(false);
			confirm.reset(new FileConfirm(parentScreen,this,reply.question,target));
			confirm->show();
			return;
		}
		notice->setText(reply.notice ? reply.notice : action==LoadInstrument || action==LoadSample ?
		                "Loaded into the current instrument." : "Add dir uses the current Disk Op. directory.");
		parentScreen->paintControl(getMessageBoxContainer());
	}
	pp_int32 resume(bool approved)
	{
		confirm->show(false);
		show();
		if (approved && tracker.moduleEditor==owner && owner->getCurrentInstrumentIndex()==instrument)
			command(pending,true);
		pending=None;
		return 1;
	}
	pp_int32 ActionOkay(PPObject *) override { return resume(true); }
	pp_int32 ActionCancel(PPObject *) override { return resume(false); }
	pp_int32 ActionNo(PPObject *) override { return resume(false); }
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		if (event->getID()==eCommand || event->getID()==eSelection) {
			const int key=static_cast<PPControl *>(sender)->getID()-MESSAGEBOX_CONTROL_USER1;
			if (key>=SelectName && key<=SavePathsSystem) {
				command(handle(Action(key)));
				return 0;
			}
		}
		if (event->getID()==eKeyDown) {
			const auto key=*static_cast<const pp_uint16 *>(event->getDataPtr());
			if (key==VK_ESCAPE) show(false);
			else if (tracker.editMode!=EditModeOctaMED4 || getKeyModifier()!=KeyModifierALT ||
			         !scroll(parentScreen,medRawKey(key,0))) return PPDialogBase::handleEvent(sender,event);
			event->cancel();
			return 0;
		}
		return PPDialogBase::handleEvent(sender,event);
	}
public:
	explicit LibraryDialog(Tracker &t):PPUILibrary(t.medState().library),tracker(t)
	{
		initDialog(t.screen,nullptr,MESSAGEBOX_MEDLIBRARY,"SLIST",MEDLibraryDialog::Width,
		           MEDLibraryDialog::Height,19,"Close");
#ifdef AMIGA_ARCH
		MEDLibraryDialog::build(*this,true);
#else
		MEDLibraryDialog::build(*this,false);
#endif
		auto *box=getMessageBoxContainer();
		const auto p=box->getLocation();
		notice=new PPStaticText(0,parentScreen,this,PPPoint(p.x+8,p.y+166),"",true);
		notice->setFont(PPFont::getFont(PPFont::FONT_TINY));
		box->addControl(notice);
		notice->setText(begin() ? "Add dir uses the current Disk Op. directory." : "Could not read MED_paths.");
	}
};

void Tracker::openSampleList()
{
	if (screen->getModalControl()) return;
	delete dialog;
	dialog=new LibraryDialog(*this);
	dialog->show();
}
