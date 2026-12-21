// Keep tracker state on the application thread. MUI owns no pattern or sample pointers.
#include "MUIInterface.h"
#include "Tracker.h"
#include "TrackerConfig.h"
#include "ModuleEditor.h"
#include "PlayerController.h"
#include "PlayerLogic.h"
#include "PatternTools.h"
#include "ListBox.h"
#include "SectionSamples.h"
#include "SampleEditorControl.h"
#include <cstdio>
#include <cstring>


namespace {
void cell(char *out, const mp_ubyte *slot, unsigned effects, bool med, bool decimal)
{
	char note[4]="---";
	if (slot[0] && slot[0]<=120)
		PatternTools::getNoteName(note,med && slot[0]>24 ? slot[0]-24 : slot[0]);
	else if (slot[0]) strcpy(note,"OFF");
	int command=0, param=0;
	for (unsigned j=0; j<effects; ++j) {
		int e=slot[2+j*2], v=slot[3+j*2];
		if (!e && !v) continue;
		if (e==XModule::MEDSynthJump) { command=14; param=v; }
		else if (e==0x1c) { command=9; param=v; }
		else if (e==0x0c) { command=12; param=(v*64+127)/255; }
		else {
			PatternTools::convertEffectsToFT2(e,v);
			command=e;
			param=v;
		}
	}
	if (decimal && command==12) param=(param/10)*16+param%10;
	const int number=slot[1];
	const char instrument=number<10 ? '0'+number : number<36 ? 'A'+number-10 : '?';
	snprintf(out,10,"%.3s %c%02X%02X",note,instrument,command&255,param&255);
}
}

void Tracker::processMUI()
{
	using namespace MUIInterface;
	static int firstTrack=0;
	static pp_uint32 start=0, elapsed=0;
	static bool wasPlaying=false, decimal=false;
	const Action action=poll();
	mp_sint32 bpm, ticks;
	switch (action) {
	case Open: loadType(FileTypes::FileTypeSongAllModules); return;
	case Save: saveAs(); return;
	case Play: elapsed=0; wasPlaying=false; playerLogic->playSong(); break;
	case Instruments: eventKeyDownBinding_InvokeSectionInstruments(); return;
	case Settings: eventKeyDownBinding_InvokeSectionSettings(); return;
	case Samples: eventKeyDownBinding_InvokeSectionSamples(); return;
	case Hex: decimal=false; break;
	case Decimal: decimal=true; break;
	case SynthEditor: case SampleFilter: case Volume: {
		eventKeyDownBinding_InvokeSectionSamples();
		SampleEditorControl *control=sectionSamples->getSampleEditorControl();
		if (action==SynthEditor) control->invokeSynth();
		if (action==SampleFilter) control->invokeFilter();
		if (action==Volume) control->invokeSetSampleVolume();
		return;
	}
	case Quick: eventKeyDownBinding_InvokeSectionQuickOptions(); return;
	case Transpose: eventKeyDownBinding_InvokeSectionTranspose(); return;
	case Advanced: eventKeyDownBinding_InvokeSectionAdvancedEdit(); return;
	case Disk: eventKeyDownBinding_InvokeSectionDiskMenu(); return;
	case IncBlock: eventKeyDownBinding_IncCurOrderPattern(); break;
	case DecBlock: eventKeyDownBinding_DecCurOrderPattern(); break;
	case DeleteOrder: eventKeyDownBinding_DelCurOrderPosition(); break;
	case InsertOrder: eventKeyDownBinding_InsNewOrderPosition(); break;
	case Channels4: case Channels5: case Channels6: case Channels7: case Channels8: {
		const int count=4+action-Channels4;
		if (count<=TrackerConfig::numPlayerChannels) setModuleNumChannels(count);
		break;
	}
	case Mute0: case Mute1: case Mute2: case Mute3: {
		int c=firstTrack+action-Mute0;
		if (c<int(moduleEditor->getNumChannels()))
			playerController->muteChannel(c,!playerController->isChannelMuted(c));
		break;
	}
	case Stop: playerLogic->stopSong(); break;
	case PlayBlock: playerLogic->playPattern(); break;
	case ContinueSong: playerLogic->continuePlayingSong(); break;
	case ContinueBlock: playerLogic->continuePlayingPattern(); break;
	case PrevOrder: selectPreviousOrder(); break;
	case NextOrder: selectNextOrder(); break;
	case PrevInstrument: selectPreviousInstrument(); break;
	case NextInstrument: selectNextInstrument(); break;
	case Slower: case Faster: case FewerTicks: case MoreTicks:
		playerController->getSpeed(bpm,ticks);
		playerController->setSpeed(bpm+(action==Faster)-(action==Slower),
		                           ticks+(action==MoreTicks)-(action==FewerTicks));
		setChanged();
		updateSpeed();
		break;
	case PrevTracks: if (firstTrack>=4) firstTrack-=4; break;
	case NextTracks: if (firstTrack+4<int(moduleEditor->getNumChannels())) firstTrack+=4; break;
	default: break;
	}

	if (!needsUpdate()) return;
	const XModule &m=*moduleEditor->getModule();
	View view={};
	const bool playing=playerController->isPlaying();
	mp_sint32 order=getOrderListBoxIndex(), row=moduleEditor->getPatternEditor()->getCursor().row;
	if (playing) playerController->getPosition(order,row);
	if (order<0 || order>=m.header.ordnum) order=0;
	view.block=playing && !playerController->isPlayingPattern() && m.header.ordnum
	          ? m.header.ord[order] : moduleEditor->getCurrentPatternIndex();
	view.tracks=m.header.channum;
	if (firstTrack>=view.tracks) firstTrack=0;
	view.firstTrack=firstTrack;
	playerController->getSpeed(bpm,ticks);
	const pp_uint32 now=PPGetTickCount();
	if (playing && !wasPlaying) start=now-elapsed;
	if (playing) elapsed=now-start;
	wasPlaying=playing;
	view.seconds=elapsed/1000;
	view.order=order;
	view.orderCount=m.header.ordnum;
	view.blockCount=view.block+1;
	for (int i=0; i<view.orderCount; ++i)
		if (m.header.ord[i]>=view.blockCount) view.blockCount=m.header.ord[i]+1;
	view.row=row;
	view.bpm=bpm;
	view.ticks=ticks;
	view.playing=playing;
	for (int i=0; i<5; ++i) {
		const int index=order+i-2;
		view.orders[i]=index>=0 && index<view.orderCount ? m.header.ord[index] : -1;
	}
#ifdef MILKY_MUI_OCTAMED
	for (int c=0; c<4 && firstTrack+c<view.tracks; ++c) {
		view.muted[c]=playerController->isChannelMuted(firstTrack+c);
		if (playing) view.levels[c]=playerController->getChannelLevel(firstTrack+c);
	}
#endif
	moduleEditor->getTitle(view.title,20);
	view.ins=listBoxInstruments->getSelectedIndex()+1;
	if (view.ins>0 && view.ins<=m.header.insnum)
		moduleEditor->getInstrumentName(view.ins-1,view.instrument,20);
	if (view.block>=0 && view.block<m.header.patnum) {
		const TXMPattern &p=m.phead[view.block];
		for (int i=0; i<12; ++i) {
			int r=row+i-4;
			if (r<0 || r>=p.rows || !p.patternData) continue;
			for (int c=0; c<4 && firstTrack+c<view.tracks && firstTrack+c<p.channum; ++c) {
				const mp_ubyte *slot=p.patternData+(r*p.channum+firstTrack+c)*(2+p.effnum*2);
				cell(view.rows[i][c],slot,p.effnum,(m.header.flags & XModule::MODULE_MEDTIMING)!=0,decimal);
			}
		}
	}
	draw(view);
}
