#include "Tracker.h"
#include "MEDPageState.h"
#include "MEDPalette.h"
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
#include "MEDMappedCell.h"
#include "PPUIMEDPage.h"
#include "PPUIMEDScore.h"
#include "PPUIMEDSynth.h"
#include "PPUIMEDGrid.h"
#include "PPUIMEDLibrary.h"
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
#include "version.h"
#include <cstdio>
#include <cstring>

using namespace TrackerActions;

class Tracker::MEDPanel : public EventListenerInterface, private DialogResponder, private PatternEditorControl::Navigation, private PatternEditorControl::Presentation
{
	// Conventional tracker IDs and action IDs occupy separate ranges.
	static constexpr int base=0x10000;
	Tracker &tracker;
	PPUIControlPanel ui;
	PPControl *root;
	static constexpr int welcomeBase=0x60000;
	std::unique_ptr<PPUIControlPanel> welcomePanel;
	bool welcome=false;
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
	Action active=PlayPage,lower=PatternPage;
	static constexpr int scoreBase=0x30000,libraryBase=0x40000;
	std::unique_ptr<PPUIMEDLibrary> library;
	std::unique_ptr<PPUIMEDScore> score;
	ModuleEditor *scoreOwner=nullptr;
	static constexpr int synthBase=0x50000;
	std::unique_ptr<PPUIMEDSynth> synth;
	LiveSynthController liveSynth;
	SynthView live={};
	ModuleEditor *synthOwner=nullptr;
	bool refreshSynth=false;
	MEDPageState state;
	PPUIProTrackerKeys pt;
	ClassicMeters meters;
	unsigned lastDecay=0,lastPaint=0;
	bool metersChanged=false;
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
		ClassicGrid grid(count,tracker.medOptions.eightColumns);
		const int first=pos.channel<count ? grid.bank(pos.channel) : 0;
		const int visible=std::min(grid.columns,count-first);
		const bool med=h.flags&XModule::MODULE_MEDTIMING;
		PPUIMEDGrid display(graphics,origin,size);
		if (welcome) {
			display.welcome();
			display.history(meters);
			return;
		}
		auto &range=edit.getSelection();
		for (int i=0;i<ClassicGrid::Rows;++i) {
			const int row=pos.row+i-ClassicGrid::Center;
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
				const bool volume=pos.row==row && channel==pos.channel && (pos.inner==3 || pos.inner==4);
				MEDPageState::cell(data,slot,volume && pattern->effnum ? 1 : pattern->effnum,true,med,h.med.decimalVolume);
				if (!tracker.medOptions.noteB && data[0]=='B') data[0]='H';
				const bool inside=selected && channel>=std::min(range.start.channel,range.end.channel) &&
				                  channel<=std::max(range.start.channel,range.end.channel);
				display.cell(grid,i,c,inside,marked,data,volume);
			}
		}
		static const int fields[]={0,3,4,7,8,6,7,8};
		display.overlay(grid,count,first,visible,tracker.muteChannels,pos.channel,fields[pos.inner&7]);
		const bool trace=options.effects[Trace-History] && tracker.playerController->isPlaying() && view.soundMode<=4;
		for (int c=0;c<std::min<int>(visible,ClassicMeters::Channels);++c) {
			signed char samples[ClassicTrace::Samples]={};
			if (trace) tracker.playerController->getChannelLevel(first+c,samples);
			display.signal(grid,c,options.effects[Meters-History] ? meters.channels[c] : 0,trace?samples:nullptr);
		}
		display.history(meters);
	}
	void pointPattern(PPPoint pos,PPSize size,bool extend) override
	{
		if (welcome) { open(PlayPage); return; }
		auto &edit=*tracker.moduleEditor->getPatternEditor();
		auto *control=tracker.getPatternEditorControl();
		const auto cursor=edit.getCursor();
		const int count=tracks();
		ClassicGrid grid(count,tracker.medOptions.eightColumns);
		const int first=cursor.channel<count ? grid.bank(cursor.channel) : 0;
		const auto p=PPUIMEDGrid::local(pos,size);
		int input=0;
		auto action=grid.click(p.x,p.y,count-first,extend,tracker.medOptions.mouseCursor,input);
		if (action==None) return;
		const int channel=first+input%grid.columns;
		if (action==MuteVisible) {
			tracker.medAction(Action(Mute0+(channel&15)));
		} else {
			const int row=cursor.row+input/grid.columns-ClassicGrid::Center;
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
	void updateMeters(bool force)
	{
		auto *control=tracker.getPatternEditorControl();
		auto &doc=*tracker.moduleEditor;
		auto &player=*tracker.playerController;
		const unsigned now=PPGetTickCount();
		auto &notes=player.displayNoteEvents();
		if (meterOwner!=&doc) {
			meterOwner=&doc;
			meters={};
			lastDecay=now;
			notes.discard();
		}
		const auto &h=doc.getModule()->header;
		const int first=ClassicGrid(tracks(),tracker.medOptions.eightColumns).bank(doc.getPatternEditor()->getCursor().channel);
		const int offset=(h.flags&XModule::MODULE_MEDTIMING)?h.med.noteOffset:36;
		metersChanged|=meters.advance(notes,now,lastDecay,offset+h.med.playTranspose,first,meterBank!=first,
		                            options.effects[0],options.effects[Meters-History]);
		meterBank=first;
		// A row advance may already have painted this timer tick.
		const bool trace=options.effects[Trace-History] && player.isPlaying() && view.soundMode<=4;
		if (control->isVisible() && !tracker.screen->getModalControl() &&
		    (force || (now-lastPaint>=16 && (metersChanged || trace))))
			tracker.screen->paintControl(control);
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
	void afterEntry() override
	{
		auto &edit=*tracker.moduleEditor->getPatternEditor();
		auto &pos=edit.getCursor();
		auto *grid=tracker.getPatternEditorControl();
		// The PPUI grid exposes both volume digits alongside the effect.
		advance.step(pos,pos.inner,8,tracks(),edit.getNumRows(),grid->getRowInsertAdd(),grid->getWrapAround());
	}
	Action pending=None;
	ModuleEditor *pendingDoc=nullptr;
	int pendingBlock=0,pendingValue=0;
	std::string pendingText;
	bool refreshFields=false;
	Page *page() const { return pages[active-PlayPage].get(); }

	struct Browser : TrackerUI {
		PPScreen *screen;
		MEDPanel *target;
		PPListBoxFileBrowser *list=nullptr;
		Action command=Open,format=FormatMED,sample=SampleWAV,previous=PlayPage;
		std::string name;
		Browser(PPScreen *s,MEDPanel *owner):screen(s),target(owner) {}
		void create(const Item &item) override
		{
			const PPPoint pos(item.x,item.y);
			const PPSize size(item.width,item.height);
			if (!list) {
				list=new PPListBoxFileBrowser(base+item.id,screen,target,pos,size);
				screen->addControl(list);
			} else {
				list->setLocation(pos);
				list->setSize(size);
			}
		}
		void endPanel() override {}
		void show(PPControl *grid,bool on)
		{
			if (on) {
				const auto pos=grid->getLocation();
				const auto size=grid->getSize();
				buildMEDBrowserLayout(*this,pos.x,pos.y,size.width,size.height,false);
			}
			if (list) list->show(on);
			grid->show(!on);
		}
		void refresh(Page &p)
		{
			const auto path=list->getCurrentPathAsASCIIString();
			p.put(Directory,path);
			p.put(AcceptFile,name.c_str());
			for (int i=FormatMED;i<=FormatMOD;++i) p.select(i,format==i);
			p.select(SampleWAV,sample==SampleWAV);
			p.select(SampleIFF,sample==SampleIFF);
			for (auto a:{Open,LoadInstrument,LoadSample,Save,SaveInstrument,SaveSample}) p.select(a,command==a);
		}
		void scan()
		{
			name.clear();
			list->refreshFiles();
		}
		void select(bool confirm)
		{
			const auto *entry=list->getCurrentSelectedPathEntry();
			if (!entry) return;
			if (entry->isFile()) {
				std::unique_ptr<char[]> ascii(entry->getName().toASCIIZ());
				name=ascii.get();
				if (confirm) accept(&entry->getName());
			} else if (confirm && list->stepIntoCurrentSelection()>0) scan();
		}
		void accept(const PPSystemString *selected=nullptr)
		{
			auto &t=target->tracker;
			if (command==Save || command==SaveInstrument || command==SaveSample) {
				// Keep tracker overwrite checks and linked MED collection choices.
				static const FileTypes::Types types[]={FileTypes::FileTypeSongMED,FileTypes::FileTypeSongXM,
				                                      FileTypes::FileTypeSongTMM,FileTypes::FileTypeSongMOD};
				const auto type=command==SaveInstrument ? FileTypes::FileTypeInstrumentXI : command==SaveSample ?
					(sample==SampleIFF ? FileTypes::FileTypeSampleIFF : FileTypes::FileTypeSampleWAV) : types[format-FormatMED];
				t.saveTypeWithDialog(type,target);
				return;
			}
			if (!selected && name.empty()) return;
			auto full=list->getCurrentPathAsString();
			full.append(selected ? *selected : PPSystemString(name.c_str()));
			t.loadTypeFromFile(command==LoadSample ? FileTypes::FileTypeSongAllSamples :
			                   command==LoadInstrument ? FileTypes::FileTypeSongAllInstruments :
			                   FileTypes::FileTypeSongAllModules,full);
		}
		bool handle(Action action,const std::string &text)
		{
			switch (action) {
			case Open: case LoadInstrument: case LoadSample:
			case Save: case SaveInstrument: case SaveSample:
				command=action;
				accept();
				break;
			case Directory:
				if (list->gotoPath(PPSystemString(text.c_str()),false)) {
					// The POSIX browser changes the working directory. Rebase
					// relative input before enumerating files inside it.
					list->gotoPath(list->getCurrentPathAsString());
					name.clear();
				}
				break;
			case Parent: list->gotoParent(); name.clear(); break;
			case Rescan: scan(); break;
			case AcceptFile: name=text; accept(); break;
			case FormatMED: case FormatXM: case FormatTMM: case FormatMOD: format=action; break;
			case SampleWAV: case SampleIFF: sample=action; break;
			default: return false;
			}
			return true;
		}
	} browser;

	ModuleEditor *paletteOwner=nullptr;
	unsigned short original[8]={};
	PPColor swatches[8];
	bool embedded=false;
	int color=0;
	Action armed=None;

	void beginPalette()
	{
		armed=None;
		paletteOwner=tracker.moduleEditor;
		const auto &med=paletteOwner->getModule()->header.med;
		embedded=med.hasPalette;
		if (embedded) std::memcpy(original,med.colors,sizeof(original));
		else GlobalColorConfig::getInstance()->getMEDColors(original);
	}
	void preferences(bool save)
	{
		auto &db=*tracker.settingsDatabase;
		const char *key="MEDPANEL1";
		unsigned char data[1+MEDPreferences::EditorSize];
		if (!save) {
			auto *item=db.restore(key);
			if (!item) return;
			const auto &encoded=item->getStringValue();
			if (encoded.length()==8+2*sizeof(data) && PPTools::decodeByteArray(data,sizeof(data),encoded))
				MEDPreferences::decode(data[0],data+1,tracker.medOptions,advance,tracker.mapSpacing,options.effects);
			return;
		}
		int step=tracker.getPatternEditorControl()->getRowInsertAdd();
		int spacing=step>=1 && step<=16 ? step : tracker.mapSpacing;
		MEDPreferences::encode(data[0],data+1,tracker.medOptions,advance,spacing,options.effects);
		db.store(key,PPTools::encodeByteArray(data,sizeof(data)));
		db.store("ROWINSERTADD",step);
		if (!db.save(System::getConfigFileName()))
			tracker.showMessageBox(MESSAGEBOX_UNIVERSAL,"Could not save settings",Tracker::MessageBox_OK);
	}
	bool misc(Action action,int value)
	{
		if (paletteOwner!=tracker.moduleEditor) beginPalette();
		if (action==SaveClassicPrefs) preferences(true);
		else if (action>=Color0 && action<=Color7) color=action-Color0;
		else if (action>=RedLevel && action<=UndoColors) {
			auto &med=paletteOwner->getModule()->header.med;
			if (action==UndoColors || action==ResetColors)
				std::memcpy(med.colors,action==UndoColors ? original : MEDPalette::defaults,sizeof(original));
			else {
				if (!med.hasPalette) GlobalColorConfig::getInstance()->getMEDColors(med.colors);
				MEDPalette::setComponent(med.colors[color],action-RedLevel,value);
			}
			med.hasPalette=action!=UndoColors || embedded;
			paletteOwner->setChanged();
			tracker.updateSongPalette();
			tracker.updateWindowTitle();
			tracker.screen->paint();
		} else if (action>=ArmAll && action<=ConfirmMisc) {
			const auto command=miscCommand(armed,action);
			if (command==Quit) tracker.handleQuit();
			if (tracker.playerController->isPlaying()) return true;
			if (command==ClearAllConfirmed || command==ClearSequence) {
				Zapper zap(tracker);
				if (command==ClearAllConfirmed) zap.zapAll();
				else zap.zapSong();
				beginPalette();
				tracker.screen->paint();
			}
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
		char buf[48];
		switch (active) {
		case FilePage:
			browser.refresh(p);
			p.select(FileInfo,tracker.medOptions.includeInfo);
			break;
		case MiscPage: {
			p.select(AddPaths,tracker.medOptions.addPaths);
			p.select(RemovePaths,tracker.medOptions.removePaths);
			p.select(NoteB,tracker.medOptions.noteB);
			p.select(PTKeys,tracker.medOptions.ptKeys);
			p.select(EightColumns,tracker.medOptions.eightColumns);
			p.select(MouseCursor,tracker.medOptions.mouseCursor);
			if (paletteOwner!=&doc) beginPalette();
			unsigned short colors[8];
			GlobalColorConfig::getInstance()->getMEDColors(colors);
			for (int i=0;i<8;++i) {
				const auto c=colors[i];
				swatches[i]=PPColor(17*(c>>8),17*((c>>4)&15),17*(c&15));
				auto *button=static_cast<PPButton *>(p.find(Color0+i));
				button->setColor(swatches[i]);
				static const PPColor black(0,0,0),white(255,255,255);
				button->setTextColor(swatches[i].g>=136 ? black : white);
				p.select(Color0+i,color==i);
			}
			for (int i=0;i<3;++i) {
				const int level=(colors[color]>>(8-4*i))&15;
				p.setValue(RedLevel+i,level,15);
				std::snprintf(buf,sizeof(buf),"%X",level);
				p.setLabel(Component0+i,buf);
			}
			for (int i=ArmAll;i<=ArmQuit;++i) p.select(i,armed==i);
			p.find(ConfirmMisc)->enable(armed!=None && (armed==ArmQuit || !view.playing));
			break;
		}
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
		case TransposePage: {
			const auto &t=state.trans;
			for (int i=0;i<5;++i) p.select(AffectSong+i,t.scope==i);
			for (int i=0;i<2;++i) {
				p.select(AffectAll+i,t.current==i);
				p.select(i?TargetNote:SourceNote,t.picking==i+1);
				int n=t.note[i];
				if (n>24 && (h.flags&XModule::MODULE_MEDTIMING)) n-=24;
				if (n) PatternTools::getNoteName(buf,n);
				else std::strcpy(buf,"---");
				p.setButtonText(i?TargetNote:SourceNote,buf);
				std::snprintf(buf,sizeof(buf),"%02d",t.instrument[i]);
				p.setButtonText(i?TargetInstrument:SourceInstrument,buf);
			}
			std::snprintf(buf,sizeof(buf),"%+d",int(h.med.playTranspose));
			p.setLabel(TransposeValue,buf);
			p.setValue(SetPlayTranspose,h.med.playTranspose,12);
			char message[71];
			std::snprintf(message,sizeof(message),"%.70s",m.message ? m.message : "");
			p.put(SetAnnotation,message);
			break;
		}
		case InstrumentPage: {
			auto v=state.instrumentDetails(&doc);
			buf[0]=instrumentDigit(view.ins>>5);
			buf[1]=instrumentDigit(view.ins);
			buf[2]=0;
			p.setLabel(InstrumentNumber,buf);
			p.put(InstrumentName,view.instrument);
			std::snprintf(buf,sizeof(buf),"%u",v.length);
			p.setLabel(InstrumentLength,buf);
			p.number(SamplePitch,v.pitch);
			p.number(SampleFine,v.fine);
			p.number(SampleHold,v.hold);
			p.number(SampleDecay,v.decay);
			p.number(LoopStart,v.start);
			p.number(LoopLength,v.repeat);
			p.setValue(SampleLevel,v.level,64);
			std::snprintf(buf,sizeof(buf),"%d",v.level);
			p.setLabel(LevelValue,buf);
			p.select(Samples,v.kind==InstrumentView::Sample);
			p.select(MEDSynth,v.kind==InstrumentView::Synth);
			p.select(MEDHybrid,v.kind==InstrumentView::Hybrid);
			break;
		}
		case EditPage: {
			const auto &program=state.program;
			const int key=program.current();
			char id[]={key<10 ? char('0'+key) : key==10 ? 'L' : 'R',0};
			p.setButtonText(NumberProgram,id);
			p.select(LeftProgram,key==10);
			p.select(RightProgram,key==11);
			unsigned effects;
			if (auto *slot=program.key().singleCell(effects)) {
				MEDPageState::cell(buf,slot,effects,true,(h.flags&XModule::MODULE_MEDTIMING)!=0,view.decimal);
				if (key>=10) std::memset(buf,'-',5);
			} else std::strcpy(buf,program.key().empty() ? "--- 00000" : "  Range  ");
			p.setLabel(ProgramContents,buf);
			p.select(PadTracks,!advance.instrumentPad);
			p.select(PadInstrument,advance.instrumentPad);
			p.select(PadMap2,advance.map2);
			p.select(SpaceDelete,advance.spaceDelete);
			for (int i=0;i<7;++i) p.select(AuditionRow+i,advance.selected(i));
			for (int i=0;i<16;++i) {
				p.find(Mute0+i)->enable(bank+i<width);
				p.select(Mute0+i,!(muted&(1u<<i)));
			}
			for (int i=0;i<9;++i) p.select(EditOctave1+i,view.octave==i+1);
			p.select(ToggleEntry,view.entry);
			p.select(AutoSpace,view.step!=0);
			p.number(SetSpacing,view.step ? view.step : tracker.mapSpacing);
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
		if (tracker.mapChord!=state.chord) tracker.mapEntry.cancel();
		tracker.mapChord=state.chord;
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
		if (action==InstrumentName) tracker.updateInstrumentsListBox(false);
		if (action>=AppendBlock && action<=JoinBlock) {
			const int target=doc.getCurrentPatternIndex();
			tracker.updateOrderlist(false);
			doc.setCurrentPatternIndex(target);
		}
		if (action>=Width4 && action<=Width16) tracker.setNumChannels(doc.getNumChannels(),false);
		tracker.updatePattern(false);
		tracker.updateWindowTitle();
		update(true);
		tracker.screen->update();
	}
	struct LibraryConfirm : PPDialogBase {
		LibraryConfirm(PPScreen *screen,DialogResponder *owner,const char *question,const std::string &path)
		{
			const int lines=(path.size()+63)/64;
			initDialog(screen,owner,PP_DEFAULT_ID,question,552,54+lines*10,26,"Yes","No");
			const auto origin=messageBoxContainerGeneric->getLocation();
			for (int i=0;i<lines;++i) {
				const auto text=path.substr(i*64,64);
				messageBoxContainerGeneric->addControl(new PPStaticText(MESSAGEBOX_STATICTEXT_USER1+i,screen,this,
					PPPoint(origin.x+20,origin.y+26+i*10),text.c_str()));
			}
		}
	};
	const char *libraryNotice=nullptr;
	void libraryCommand(Action action,bool approved=false)
	{
		auto &doc=*tracker.moduleEditor;
		MEDPageState::Result result={};
		std::string target;
		switch (action) {
		case None: break;
		case LoadInstrument: case LoadSample:
			tracker.playerController->suspendPlayer();
			result.notice=state.libraryLoad(doc,action,library->path(),library->entry(),tracker.medOptions.addPaths);
			tracker.playerController->resumePlayer(true);
			if (!result.notice) {
				tracker.updateInstrumentsListBox(false);
				tracker.updateSamplesListBox(false);
				tracker.updateSampleEditorAndInstrumentSection(false);
				tracker.updateWindowTitle();
			}
			break;
		case ListAddDir:
			if (!browser.list) {
				browser.show(tracker.getPatternEditorControl(),true);
				browser.list->show(false);
			}
			if (!library->index(*browser.list)) result.notice="Choose a directory in FILES first.";
			break;
		case ListDeleteFile:
			target=library->path();
			if (!library->isFile()) result.notice="Select an existing file.";
			else if (!approved) result.question="Delete this file from disk?";
			else if (!library->deleteSelected(pendingText)) result.notice="Could not delete the file.";
			break;
		case SavePathsHere: case SavePathsSystem:
			target=library->destination(action);
			if (!approved && XMFile::exists(PPSystemString(target.c_str()))) result.question="Replace the existing MED_paths list?";
			else if (!library->writeIndex(target.c_str())) result.notice="Could not save MED_paths. Check permissions and MED_paths.new.";
			break;
		case ListAddName: case ListSaveInstrument: case ListSaveAll:
			result=state.librarySave(doc,library->current(),action,approved);
			library->refresh();
			break;
		default: return;
		}
		if (result.question) {
			pending=action;
			pendingDoc=&doc;
			pendingValue=doc.getCurrentInstrumentIndex();
			pendingText=target;
			delete tracker.dialog;
			tracker.dialog=new LibraryConfirm(tracker.screen,this,result.question,target);
			tracker.dialog->show();
		}
		libraryNotice=result.notice;
		update(true);
		library->repaint();
	}
	void synthCommand(Action a,int input=0,bool approved=false)
	{
		auto &doc=*tracker.moduleEditor;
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
			if (pending==WaveReset) {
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
		auto result=state.sequenceCommand(doc,action,value,tracker.playerController->isPlaying());
		if (result==Result::Unhandled) return false;
		if (result==Result::Ignored) return true;
		// Sync the regular order list without selecting the referenced block.
		if (result==Result::Edited) {
			tracker.updateSongLength(false);
			tracker.updateWindowTitle();
		}
		tracker.listBoxOrderList->setSelectedIndex(doc.getCurrentOrderIndex());
		update();
		return true;
	}
	bool editKey(Action action)
	{
		auto &edit=*tracker.moduleEditor->getPatternEditor();
		if (advance.toggle(action)) { update(true); return true; }
		if (action==PadTracks || action==PadInstrument) advance.instrumentPad=action==PadInstrument;
		else if (action==PadMap2) advance.map2=!advance.map2;
		else if (action==SpaceDelete) advance.spaceDelete=!advance.spaceDelete;
		else if (action==PadBank || (action>=PadInstrument0 && action<=PadInstrument15)) {
			const int current=tracker.moduleEditor->getCurrentInstrumentIndex();
			int index=action-PadInstrument0;
			if (action==PadBank) index=current^32;
			else if (advance.map2) {
				if (!index) return true;
				index=(current&32)+index-1;
			}
			if (index>=0 && index<int(tracker.moduleEditor->getNumInstruments())) {
				tracker.listBoxInstruments->setSelectedIndex(index);
				tracker.selectInstrument(index+1);
			}
		} else if (action>=WriteKey0 && action<=WriteKey9) {
			if (!tracker.recorderLogic->getRecordMode() || tracker.playerController->isPlaying()) return true;
			const auto pos=edit.getCursor();
			if (edit.editPattern([&](TXMPattern &p) {
				return state.program.apply(p,action-WriteKey0,pos.channel,pos.row,p.channum);
			})) tracker.getPatternEditorControl()->advanceRow(true);
		} else if (!state.programCommand(edit,action)) return false;
		update(true);
		return true;
	}
	void resetDocument()
	{
		dismissWelcome();
		state.afterLast=false;
		tracker.mapEntry.cancel();
		state.selectedTracks.set();
		state.volumeTrack=0;
		meterOwner=nullptr;
		scoreOwner=nullptr;
		synthOwner=nullptr;
		paletteOwner=nullptr;
		pending=None;
		armed=None;
		refreshFields=true;
	}
	bool editing() const
	{
		if (!root->isVisible()) return false;
		if (active!=FilePage && lower==NotationPage && score && score->editing()) return true;
		if (active!=FilePage && lower==LiveSynthPage && synth && synth->editing()) return true;
		if (!page()) return false;
		if (active==FilePage && browser.list->gotFocus()) return true;
		return page()->editing();
	}
	bool handleInput(PPEvent *event)
	{
		if (event->getID()==eLMouseDown) { pt.reset(); return false; }
		bool release=event->getID()==eKeyUp;
		if (!root->isVisible() || (!release && event->getID()!=eKeyDown) || event->getDataSize()<4) return false;
		const auto *keys=static_cast<const pp_uint16 *>(event->getDataPtr());
		if (tracker.medOptions.ptKeys && !tracker.forwardingMidi && !tracker.isActiveEditing() &&
		    active!=FilePage && lower==PatternPage && !welcome) {
			Action action=None;
			if (pt.handle(keys[0],keys[1],getKeyModifier(),release,tracker.playerController->isPlaying(),action)) {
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
		if (welcome) {
			open(PlayPage);
			if (keys[0]==VK_RETURN || keys[0]==VK_ESCAPE) return true;
		}
		if (active!=FilePage && lower==LiveSynthPage && synth && live.count && !tracker.forwardingMidi && !getKeyModifier()) {
			const int key=keys[0];
			int raw=-1,digit=-1;
			switch (key) {
			case VK_UP: raw=0x4c; break;
			case VK_DOWN: raw=0x4d; break;
			case VK_LEFT: raw=0x4f; break;
			case VK_RIGHT: raw=0x4e; break;
			case VK_RETURN: raw=0x44; break;
			case VK_DELETE: raw=0x46; break;
			default:
				if (key>='0' && key<='9') digit=key-'0';
				if (key>='A' && key<='F') digit=10+key-'A';
			}
			auto a=SynthView::shortcut(raw,digit,tracker.recorderLogic->getRecordMode());
			if (a!=None) {
				synthCommand(a);
				return true;
			}
		}
		if (active!=TransposePage || !state.trans.picking) return false;
		int pitch=tracker.getPatternEditorControl()->ScanCodeToNote(keys[1]);
		if (keys[0]!=VK_ESCAPE) {
			if (pitch<1 || pitch>120) return false;
			state.trans.note[state.trans.picking-1]=pitch;
		}
		state.trans.picking=0;
		update(true);
		return true;
	}
	void showBody(bool on)
	{
		auto *grid=tracker.getPatternEditorControl();
		if (synth) synth->show(grid,on && active!=FilePage && lower==LiveSynthPage);
		if (score) score->show(grid,on && active!=FilePage && lower==NotationPage);
		if (library) library->show(grid,on && active!=FilePage && lower==SampleList);
		if (active==FilePage) browser.show(grid,on);
		else if (lower!=PatternPage) grid->show(!on);
		else if (on) grid->show(true);
	}
	void dismissWelcome()
	{
		if (!welcome) return;
		welcome=false;
		tracker.screen->getControlByID(welcomeBase+WelcomePanel)->show(false);
		ui.find(PlayPanel)->show(true);
	}
	void showWelcome()
	{
		if (!welcomePanel) {
			welcomePanel.reset(new PPUIControlPanel(tracker.screen,this,welcomeBase,&TrackerConfig::colorThemeMain));
			welcomePanel->mount(static_cast<PPContainer *>(ui.find(ToolbarPanel)));
			buildMEDWelcomeLayout(*welcomePanel);
			welcomePanel->setLabel(WelcomeTitle,MILKYTRACKER_VERSION_STRING);
		}
		if (lower!=PatternPage) switchBody(PatternPage);
		if (active!=PlayPage) open(PlayPage);
		welcome=true;
		ui.find(PlayPanel)->show(false);
		tracker.screen->getControlByID(welcomeBase+WelcomePanel)->show(true);
		update(true);
	}
	void open(Action next,Action command=Open)
	{
		dismissWelcome();
		auto *grid=tracker.getPatternEditorControl();
		const bool files=active==FilePage || next==FilePage;
		if (next==FilePage) {
			if (active!=FilePage) browser.previous=active;
			browser.command=command;
		} else if (active==FilePage) browser.show(grid,false);
		if (page()) page()->container->show(false);
		state.trans.picking=0;
		if (next==MiscPage && active!=next) beginPalette();
		armed=None;
		active=next;
		showBody(true);
		if (next==FilePage) browser.scan();
		tracker.screen->setFocus(next==FilePage ? static_cast<PPControl *>(browser.list) : grid,false);
		ui.find(PlayPanel)->show(active==PlayPage);
		if (active!=PlayPage) {
			auto &slot=pages[active-PlayPage];
			if (!slot) slot.reset(new Page(tracker.screen,static_cast<PPContainer *>(ui.find(ToolbarPanel)),this,active,
			                              pageBase+stride*(active-PlayPage),&TrackerConfig::colorThemeMain));
			slot->container->show(true);
		}
		update(true);
		if (files) tracker.screen->paint();
	}
	void switchBody(Action next)
	{
		dismissWelcome();
		if (next!=lower) liveSynth.leave();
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
				tracker.getPatternEditorControl(),&TrackerConfig::colorThemeMain));
			if (!library->begin()) libraryNotice="Could not read the MED_paths index.";
		}
		lower=next;
		if (active==FilePage) open(browser.previous);
		else {
			showBody(true);
			update(true);
			tracker.screen->paint();
		}
	}
	int chordTrack(int source,int current,bool pressed) const
	{
		return pressed ? state.nextChordTrack(tracker.mapEntry,source,current,tracks()) :
		                 state.finishChordTrack(tracker.mapEntry,source,current,tracks());
	}
	int tracks() const
	{
		const auto *pattern=tracker.moduleEditor->getPatternEditor()->getPattern();
		const int count=tracker.moduleEditor->getNumChannels();
		return pattern ? BlockEditor::trackCount(*pattern,count) : count;
	}
	void scoreEvent(Action action,PPControl *control,PPEvent *event)
	{
		if (lower!=NotationPage || active==FilePage || !score) return;
		int value=0;
		if (action==StaffClick) {
			if (event->getDataSize()!=sizeof(int)) return;
			std::memcpy(&value,event->getDataPtr(),sizeof(value));
		} else if (action==ScoreTranspose) {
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
	explicit MEDPanel(Tracker &t):tracker(t),ui(t.screen,this,base,&TrackerConfig::colorThemeMain),browser(t.screen,this)
	{
		preferences(false);
		buildMEDEditorLayout(ui,t.screen->getWidth(),MILKYTRACKER_VERSION_STRING);
		root=t.screen->getControlByID(base+EditorPanel);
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
	void show(bool on)
	{
		if (!on) {
			armed=None;
			pt.reset();
			state.afterLast=false;
			if (tracker.moduleEditor) syncGridWidth(tracker.moduleEditor->getNumChannels());
		}
		tracker.getPatternEditorControl()->setNavigation(on ? this : nullptr);
		tracker.getPatternEditorControl()->setPresentation(on ? this : nullptr);
		tracker.getPatternEditorControl()->setNoteB(!on || tracker.medOptions.noteB);
		showBody(on);
		root->show(on);
		if (on) update(true);
	}
	void update(bool force=false)
	{
		if (!root->isVisible()) return;
		if (libraryNotice && !tracker.screen->getModalControl()) {
			delete tracker.dialog;
			tracker.dialog=new PPDialogBase(tracker.screen,this,PP_DEFAULT_ID,libraryNotice,PPDialogBase::MessageBox_OK);
			libraryNotice=nullptr;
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
		next.patternPlay=player.isPlayingPattern();
		next.filter=player.getAmigaFilter();
		next.stSlides=!h.med.slideFirstTick;
		next.decimal=h.med.decimalVolume;
		int instrument=doc.getCurrentInstrumentIndex();
		char text[64];
		if (instrument>=0 && instrument<doc.getNumInstruments())
			doc.getInstrumentName(instrument,next.instrument,22);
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
		if (active!=FilePage && lower==LiveSynthPage && synth && !tracker.screen->getModalControl() &&
		    (force || view.ins!=next.ins || synthOwner!=&doc || refreshSynth)) {
			if (synthOwner!=&doc) {
				liveSynth.leave();
				live={};
				live.waves[1].size=128;
				synthOwner=&doc;
			}
			liveSynth.refresh(doc,live,true);
			refreshSynth=false;
			synth->update(live);
		}
		if (active!=FilePage && lower==NotationPage && score) {
			auto &edit=*doc.getPatternEditor();
			if (scoreOwner!=&doc) {
				state.resetScore(h.med.notation);
				scoreOwner=&doc;
				force=true;
			}
			if (edit.getPattern())
				score->update(state.score,*edit.getPattern(),tracks(),MEDScore::base(h),
				              instrument+1,edit.getCursor().row,force || view.ins!=next.ins || view.block!=next.block);
		}
		if (next.playing!=view.playing || next.entry!=view.entry || next.block!=view.block)
			tracker.mapEntry.cancel();
		const bool overlayChanged=view.playing!=next.playing || view.soundMode!=next.soundMode;
		if (!force && !(view.link!=next.link) && view.block==next.block && view.ins==next.ins && !std::strcmp(view.instrument,next.instrument) &&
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
		if (force || view.link!=next.link) {
			next.link.format(text,sizeof(text));
			ui.setLabel(EditorTempo,text);
		}
		updateMEDStatusLayout(ui,next,force ? nullptr : &view);
		view=next;
		updateMeters(force || overlayChanged);
		std::strcpy(title,song);
		ui.setLabel(SongTitleValue,title);
		for (int i=PlayPage;i<=RangePage;++i) ui.select(i,!welcome && active==i);
		ui.select(SampleList,active!=FilePage && lower==SampleList);
		ui.select(LiveSynthPage,active!=FilePage && lower==LiveSynthPage);
		ui.select(NotationPage,active!=FilePage && lower==NotationPage);
		ui.select(PatternPage,!welcome && active!=FilePage && lower==PatternPage);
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
		if (active==FilePage && (sender==static_cast<PPControl *>(browser.list) || event->getID()==eFileSystemChanged)) {
			if (event->getID()==eFileSystemChanged) browser.scan();
			else if (event->getID()==eSelection || event->getID()==eConfirmed)
				browser.select(event->getID()==eConfirmed);
			else return 0;
			update(true);
			tracker.screen->paintControl(browser.list);
			return 0;
		}
		if (active!=FilePage && lower==SampleList && library &&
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
		if (repeat && (active!=VolumePage || MEDVolumeView::arrow(id-pageBase-stride*(VolumePage-PlayPage))<0))
			return 0;
		if (id==welcomeBase+PlayPage) {
			open(PlayPage);
			return 0;
		}
		if (welcome && id!=base+About) dismissWelcome();
		if (id>=synthBase && id<synthBase+ActionCount) {
			if (active!=FilePage && lower==LiveSynthPage && synth)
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
		} else if (action==PitchUp || action==PitchDown) value=1;
		if (!child) action=options.resolve(action,value,view);
		if (child && (action==FileInfo || action==AddPaths || action==RemovePaths || action==NoteB ||
		              action==EightColumns || action==MouseCursor || action==PTKeys)) {
			tracker.medOptions.toggle(action);
			if (action==NoteB) {
				auto *grid=tracker.getPatternEditorControl();
				grid->setNoteB(tracker.medOptions.noteB);
				if (grid->isVisible()) tracker.screen->paintControl(grid);
			}
			update(true);
			return 0;
		}
		if (child && active==FilePage && browser.handle(action,text)) {
			update(true);
			tracker.screen->paintControl(browser.list);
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
	const MEDPlayView &current() const { return view; }
};

Action Tracker::medPad(unsigned raw) const
{
	if (!medPanel || !medLayout) return MEDKeys::keypad(raw,false,true);
	if (raw==0x40) return medPanel->advance.spaceDelete && !playerController->isPlaying() ? EraseNote : None;
	return MEDKeys::keypad(raw,medPanel->advance.instrumentPad,medPanel->advance.map2);
}

void Tracker::resetMEDDocument() { if (medPanel) medPanel->resetDocument(); }
bool Tracker::editingMEDField() const { return medPanel && medPanel->editing(); }
bool Tracker::handleMEDPanelInput(PPEvent *event) { return medPanel && medPanel->handleInput(event); }

int Tracker::chordTrack(int source,bool pressed)
{
	auto &edit=*moduleEditor->getPatternEditor();
	const int current=edit.getCursor().channel;
	if (medLayout && medPanel) return medPanel->chordTrack(source,current,pressed);
	if (!pressed) return mapEntry.release(source);
	mapEntry.press(source,current);
	return (current+1)%edit.getNumChannels();
}

void Tracker::showMEDPanel(bool show)
{
	if (!show) mapEntry.cancel();
	if (show && !medPanel) medPanel=new MEDPanel(*this);
	if (medPanel) medPanel->show(show);
}

void Tracker::updateMEDPanel()
{
	if (medPanel) medPanel->update();
}

void Tracker::disposeMEDPanel()
{
	delete medPanel;
	medPanel=nullptr;
}

bool Tracker::medAction(Action action,int value)
{
	auto &doc=*moduleEditor;
	auto &edit=*doc.getPatternEditor();
	auto pos=edit.getCursor();
	auto *grid=getPatternEditorControl();
	const bool stopped=!playerController->isPlaying();
	if (medLayout && medPanel && (medPanel->octaveCommand(action) || medPanel->sequenceCommand(action,value))) return true;
	int order=getOrderListBoxIndex();
	const int bank=medLayout ? pos.channel&~15 : 0;
	const int width=medLayout && medPanel ? medPanel->tracks() : int(doc.getNumChannels());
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
	if (medPanel && medLayout && (action==LoadInstrument || action==Open || action==Save)) {
		medPanel->open(FilePage,action);
		return true;
	}
	if (medPanel && medLayout && ((action>=PadTracks && action<=SpaceDelete) ||
	    (action>=ClearProgram && action<=PickBuffer) || (action>=PadInstrument0 && action<=WriteKey9) ||
	    action==PadBank || action==ToggleAdvance || (action>=AuditionRow && action<=AdvanceFieldLeft)))
		return medPanel->editKey(action);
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
	case FirstInstrument: case LastInstrument: case LastUsedInstrument: {
		int i=action==FirstInstrument ? 0 : doc.getNumInstruments()-1;
		if (action==LastUsedInstrument) {
			for (;i>0;--i) {
				int j=0;
				while (j<doc.getNumSamples(i) && !doc.getSampleInfo(i,j)->samplen) ++j;
				if (j<doc.getNumSamples(i)) break;
			}
		}
		if (i>=0 && i<doc.getNumInstruments()) {
			listBoxInstruments->setSelectedIndex(i);
			selectInstrument(i+1);
		}
		break;
	}
	case ClearInstrument: sectionInstruments->handleZapInstrument(); break;
	case LoadInstrument: loadType(FileTypes::FileTypeSongAllInstruments); break;
	case LoadSample: loadType(FileTypes::FileTypeSongAllSamples); break;
	case Play: playerLogic->playSong(0,0); break;
	case Stop: eventKeyDownBinding_Stop(); break;
	case RecordBlock:
		if (editMode==EditModeMilkyTracker) screen->setFocus(grid);
		else if (!recorderLogic->getRecordMode()) eventKeyDownBinding_ToggleFT2Edit();
		grid->setChannel(pos.channel,0);
		eventKeyDownBinding_PlayPattern();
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
	case ToggleChord: mapEntry.cancel(); mapChord=!mapChord; break;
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
	case EraseCell: case EraseNote: case InsertCell: case DeleteCell:
		if (grid->isVisible() && stopped && recorderLogic->getRecordMode() && edit.getNumRows()) {
			if (action==DeleteCell) edit.deleteNote(pos.channel,pos.row);
			else if (action==InsertCell) edit.insertNote(pos.channel,pos.row);
			else {
				if (action==EraseCell) edit.deleteCursorSlotDataEntire();
				else edit.editPattern([&](TXMPattern &p) { return MEDMappedCell::clearNote(p,pos.channel,pos.row,0); });
				grid->advanceRow(true,false);
			}
			screen->paintControl(grid);
		}
		break;
	case FirstOrder: case LastOrder: case PrevOrder: case NextOrder: case SetOrder:
		if (action==FirstOrder) value=0;
		if (action==LastOrder) value=doc.getNumOrders()-1;
		if (action==PrevOrder) value=order-1;
		if (action==NextOrder) value=order+1;
		if (value>=0 && value<doc.getNumOrders()) setOrderListIndex(value);
		break;
	case InsertOrder: case InsertAdvance: case DeleteOrder: case IncBlock: case DecBlock:
		if (!stopped || order<0 || order>=doc.getNumOrders()) break;
		if (action==DeleteOrder) eventKeyDownBinding_DelCurOrderPosition();
		else if (action==IncBlock) eventKeyDownBinding_IncCurOrderPattern();
		else if (action==DecBlock) eventKeyDownBinding_DecCurOrderPattern();
		else if (doc.insertNewOrderPosition(order)) {
			if (action==InsertOrder) doc.getModule()->header.ord[order]=0;
			updateOrderlist();
			setOrderListIndex(order+(action==InsertAdvance));
		}
		break;
	case PrevBlock: eventKeyDownBinding_PreviousPattern(); break;
	case NextBlock:
		if (!medLayout || doc.getCurrentPatternIndex()+1<doc.getModule()->header.patnum)
			eventKeyDownBinding_NextPattern();
		break;
	case PrevInstrument: selectPreviousInstrument(); break;
	case NextInstrument: selectNextInstrument(); break;
	case ToggleTempoMode: case SetBPM: case SetTicks: case Slower: case Faster: case FewerTicks: case MoreTicks:
	case Channels4: case Channels5: case Channels6: case Channels7: case Channels8:
	case SplitHQ: case Hex: case Decimal: case ToggleSTSlides: case SampleFilter:
		if (!medPanel) return false;
		applyMEDPlayAction(doc,playerController,medPanel->current(),action,value,true);
		updateSpeed();
		break;
	case SampleList: case NotationPage: case PatternPage:
		if (medPanel && medLayout) medPanel->switchBody(action);
		else eventKeyDownBinding_InvokeMainScreen();
		break;
	case Open: eventKeyDownBinding_Open(); break;
	case Save: eventKeyDownBinding_Save(); break;
	case Instruments: eventKeyDownBinding_InvokeSectionInstruments(); break;
	case Samples: eventKeyDownBinding_InvokeSectionSamples(); break;
#ifdef SYNTH
	case LiveSynthPage:
		if (medPanel && medLayout && !(getKeyModifier()&KeyModifierSHIFT)) {
			medPanel->switchBody(action);
			break;
		}
		action=SynthEditor;
		// Fall through to the combined editor on Shift-SYNTH.
	case SynthEditor: case MEDSynth: case MEDHybrid: case MessageEditor:
		if (screen->getModalControl()) return false;
		delete dialog;
		dialog=new DialogInstrumentSynth(screen,nullptr,doc,*playerMaster,action);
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
	case Volume: eventKeyDownBinding_InvokePatternToolVolumeScalePattern(); break;
	case Transpose: eventKeyDownBinding_InvokeSectionTranspose(); break;
	case Optimize: eventKeyDownBinding_InvokeSectionOptimize(); break;
	case About:
		if (medPanel && medLayout) medPanel->showWelcome();
		else eventKeyDownBinding_InvokeSectionAbout();
		break;
	default: return false;
	}
	return true;
}
