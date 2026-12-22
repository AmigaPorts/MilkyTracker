#include "Tracker.h"
#include "MEDPlayCommands.h"
#include "MEDShortcuts.h"
#include "MEDMappedCell.h"
#include "PPUIControlPanel.h"
#include "Screen.h"
#include "Container.h"
#include "Slider.h"
#include "ListBox.h"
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

class Tracker::MEDPanel : public EventListenerInterface
{
	// Conventional tracker IDs and action IDs occupy separate ranges.
	static constexpr int base=0x10000;
	Tracker &tracker;
	PPUIControlPanel ui;
	PPControl *root;
	MEDPlayOptions options={};
	MEDPlayView view={};
	int block=-1,ins=-1;
	char name[32]={};
	bool entry=false,spacing=false,chord=false;
	int octave=0;
	char title[64]={};
	unsigned muted=0;
public:
	explicit MEDPanel(Tracker &t):tracker(t),ui(t.screen,this,base,&TrackerConfig::colorThemeMain)
	{
		buildMEDEditorLayout(ui,t.screen->getWidth(),MILKYTRACKER_VERSION_STRING);
		root=t.screen->getControlByID(base+EditorPanel);
		// Classic history, meters and trace use the native MUI visualizer.
		// Keep these indicators disabled until PPUI has equivalent views.
		for (int id=History;id<=Trace;++id)
			t.screen->getControlByID(base+id)->enable(false);
	}
	void show(bool on)
	{
		root->show(on);
		if (on) update(true);
	}
	void update(bool force=false)
	{
		if (!root->isVisible()) return;
		auto &doc=*tracker.moduleEditor;
		auto &player=*tracker.playerController;
		const auto &module=*doc.getModule();
		const auto &h=module.header;
		MEDPlayView next={};
		mp_sint32 bpm,ticks;
		next.link=player.linkTempo();
		player.getSpeed(bpm,ticks);
		readMEDTempo(next,module,bpm,ticks,true,player.externalBPM());
		next.order=tracker.getOrderListBoxIndex();
		next.orderCount=h.ordnum;
		std::memcpy(next.orders,h.ord,next.orderCount);
		next.playing=player.isPlaying();
		next.patternPlay=player.isPlayingPattern();
		next.filter=player.getAmigaFilter();
		next.stSlides=!h.med.slideFirstTick;
		next.decimal=h.med.decimalVolume;
		int instrument=doc.getCurrentInstrumentIndex();
		char text[64],instrumentName[32]={};
		if (instrument>=0 && instrument<doc.getNumInstruments())
			doc.getInstrumentName(instrument,instrumentName,22);
		bool recording=tracker.recorderLogic->getRecordMode();
		bool advance=tracker.getPatternEditorControl()->getRowInsertAdd()!=0;
		unsigned mask=0;
		for (int i=0;i<16;++i)
			if (i>=h.channum || tracker.muteChannels[i]) mask|=1u<<i;
		const int pattern=doc.getCurrentPatternIndex();
		const int currentOctave=doc.getPatternEditor()->getCurrentOctave();
		char song[64]={};
		doc.getTitle(song,ModuleEditor::MAX_TITLETEXT);
		if (!force && !(view.link!=next.link) && block==pattern && ins==instrument && !std::strcmp(name,instrumentName) &&
		    octave==currentOctave && chord==tracker.mapChord && !std::strcmp(title,song) &&
		    recording==entry && advance==spacing && mask==muted && next.order==view.order &&
		    next.orderCount==view.orderCount && next.bpm==view.bpm && next.ticks==view.ticks &&
		    next.soundMode==view.soundMode && next.playing==view.playing && next.patternPlay==view.patternPlay &&
		    next.spd==view.spd && next.filter==view.filter && next.splitHQ==view.splitHQ &&
		    next.stSlides==view.stSlides && next.decimal==view.decimal &&
		    !std::memcmp(next.orders,view.orders,sizeof(view.orders))) return;
		updateMEDPlayLayout(ui,options,next,force ? nullptr : &view);
		if (force || view.link!=next.link) {
			next.link.format(text,sizeof(text));
			ui.setLabel(EditorTempo,text);
		}
		view=next;
		entry=recording;
		spacing=advance;
		block=pattern;
		ins=instrument;
		std::strcpy(name,instrumentName);
		std::snprintf(text,sizeof(text),"%04d/%04d",view.order,view.orderCount);
		ui.setLabel(OrderValue,text);
		std::snprintf(text,sizeof(text),"%03d/%03d",block,h.patnum);
		ui.setLabel(BlockValue,text);
		std::snprintf(text,sizeof(text),"%02X %.22s",ins+1,name);
		ui.setLabel(InstrumentValue,text);
		std::strcpy(title,song);
		ui.setLabel(SongTitleValue,title);
		chord=tracker.mapChord;
		octave=currentOctave;
		std::snprintf(text,sizeof(text),"%d%d",octave-1,octave);
		ui.setButtonText(CycleOctave,text);
		ui.select(ToggleChord,chord);
		ui.select(PlayPage,true);
		ui.select(ToggleEntry,entry);
		ui.select(AutoSpace,spacing);
		muted=mask;
		for (int i=0;i<16;++i) {
			auto *key=tracker.screen->getControlByID(base+Mute0+i);
			key->enable(i<h.channum);
			ui.select(Mute0+i,!(muted&(1u<<i)));
		}
		if (!tracker.screen->getModalControl()) tracker.screen->paintControl(root);
	}

	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		if (event->getID()!=eCommand && event->getID()!=eValueChanged) return 0;
		auto *control=static_cast<PPControl *>(sender);
		int value=event->getID()==eValueChanged ? static_cast<PPSlider *>(control)->getCurrentValue() : 0;
		auto action=options.resolve(Action(control->getID()-base),value,view);
		if (action!=None) tracker.medAction(action,value);
		update(true);
		return 0;
	}
	const MEDPlayView &current() const { return view; }
};

void Tracker::showMEDPanel(bool show)
{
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
	int order=getOrderListBoxIndex();
	if (action>=Mute0 && action<=Mute15) {
		const int i=action-Mute0;
		if (i<int(doc.getNumChannels())) {
			muteChannels[i]=!muteChannels[i];
			playerController->muteChannel(i,muteChannels[i]);
			grid->muteChannel(i,muteChannels[i]);
			if (scopesControl) scopesControl->muteChannel(i,muteChannels[i]);
			screen->paintControl(grid);
		}
		return true;
	}
	switch (action) {
	case Play: playerLogic->playSong(0,0); break;
	case Stop: eventKeyDownBinding_Stop(); break;
	case PlayBlock: eventKeyDownBinding_PlayPattern(); break;
	case ContinueSong: playerLogic->playSong(pos.row); break;
	case ContinueBlock: playerLogic->playPosition(); break;
	case ToggleEntry:
		if (editMode==EditModeMilkyTracker) eventKeyDownBinding_Edit();
		else eventKeyDownBinding_ToggleFT2Edit();
		break;
	case CycleOctave: setOctave(edit.getCurrentOctave()>=8 ? 1 : edit.getCurrentOctave()+1); break;
	case ToggleChord: mapChord=!mapChord; break;
	case AutoSpace:
		if (grid->getRowInsertAdd()) {
			mapSpacing=grid->getRowInsertAdd();
			grid->setRowInsertAdd(0);
		} else grid->setRowInsertAdd(mapSpacing);
		updatePatternAddAndOctave();
		break;
	case Octave12: case Octave23: case Octave34: case Octave45: case Octave56:
		setOctave(2+action-Octave12+((medLayout && (doc.getModule()->header.flags&XModule::MODULE_MEDTIMING)) ? 2:0));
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
	case NextBlock: eventKeyDownBinding_NextPattern(); break;
	case PrevInstrument: selectPreviousInstrument(); break;
	case NextInstrument: selectNextInstrument(); break;
	case ToggleTempoMode: case SetBPM: case SetTicks: case Slower: case Faster: case FewerTicks: case MoreTicks:
	case Channels4: case Channels5: case Channels6: case Channels7: case Channels8:
	case SplitHQ: case Hex: case Decimal: case ToggleSTSlides: case SampleFilter:
		if (!medPanel) return false;
		applyMEDPlayAction(doc,playerController,medPanel->current(),action,value,true);
		updateSpeed();
		break;
	case PlayPage: case PatternPage: eventKeyDownBinding_InvokeMainScreen(); break;
	case FilePage: eventKeyDownBinding_InvokeSectionDiskMenu(); break;
	case Open: eventKeyDownBinding_Open(); break;
	case Save: eventKeyDownBinding_Save(); break;
	case InstrumentPage: case Instruments: eventKeyDownBinding_InvokeSectionInstruments(); break;
	case SampleList: case Samples: eventKeyDownBinding_InvokeSectionSamples(); break;
	case LiveSynthPage:
		eventKeyDownBinding_InvokeSectionSamples();
		sectionSamples->getSampleEditorControl()->invokeSynth();
		break;
	case EditorHelp: eventKeyDownBinding_InvokeHelp(); break;
	case MidiSettings: showMidiPage(false); break;
	case InstrumentMidi: showMidiPage(true); break;
	case Settings: eventKeyDownBinding_InvokeSectionSettings(); break;
	case Quick: case MiscPage: eventKeyDownBinding_InvokeSectionQuickOptions(); break;
	case BlockPage: case EditPage: case RangePage: case Advanced:
		eventKeyDownBinding_InvokeSectionAdvancedEdit(); break;
	case Volume: case VolumePage: eventKeyDownBinding_InvokePatternToolVolumeScalePattern(); break;
	case Transpose: case TransposePage: eventKeyDownBinding_InvokeSectionTranspose(); break;
	case Optimize: eventKeyDownBinding_InvokeSectionOptimize(); break;
	case About: eventKeyDownBinding_InvokeSectionAbout(); break;
	default: return false;
	}
	return true;
}
