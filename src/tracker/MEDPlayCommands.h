#ifndef TRACKER_MED_PLAY_COMMANDS_H
#define TRACKER_MED_PLAY_COMMANDS_H

#include "MEDPlayLayout.h"
#include "ModuleEditor.h"
#include "PlayerController.h"

// The two sliders represent different units in SPD, MED BPM and XM songs.
inline void readMEDTempo(MEDPlayView &view,const XModule &m,int bpm,int ticks,bool classic,unsigned externalBPM)
{
	view.bpm=bpm;
	view.ticks=ticks;
	view.soundMode=m.header.med.channels ? m.header.med.channels : m.header.channum<4 ? 4 : m.header.channum;
	view.splitHQ=m.header.med.highQuality;
	// Incoming pulses already define the tick rate. MED speed codes and
	// rows-per-beat conversions only apply to the song's internal clock.
	view.spd=!externalBPM && m.header.medSPD();
	if (externalBPM) {
		view.bpm=externalBPM;
		return;
	}
	if (classic && view.spd) {
		view.bpm=m.header.med.rawSpeed;
		if (!view.bpm || m.header.medTempo(view.bpm)!=unsigned(bpm)) view.bpm=m.header.medSpeedFor(bpm);
	} else if (classic && m.header.medRowsPerBeat) {
		view.ticks=m.header.medRowsPerBeat;
		view.bpm=m.header.medTempo(m.header.medBPM)==unsigned(bpm) ? m.header.medBPM : (bpm*4+view.ticks/2)/view.ticks;
	}
}

// False indicates a tempo which cannot be represented in SPD mode.
inline bool applyMEDPlayAction(ModuleEditor &doc,PlayerController *player,const MEDPlayView &view,
                               TrackerActions::Action action,int input,bool classic)
{
	using namespace TrackerActions;
	mp_sint32 bpm,ticks;
	// Never write a displayed clock rate back into the song's speed code.
	if (player->externalBPM()) {
		switch (action) {
		case ToggleTempoMode: case SetBPM: case Faster: case Slower: return true;
		case SetTicks: case FewerTicks: case MoreTicks:
			player->getSpeed(bpm,ticks);
			player->setSpeed(bpm,action==SetTicks ? input : ticks+(action==MoreTicks)-(action==FewerTicks));
			doc.setChanged();
			return true;
		default: break;
		}
	}
	switch (action) {
		case ToggleTempoMode: {
			auto &h=doc.getModule()->header;
			if (view.bpm<1 || view.bpm>240) {
				return false;
			}
			unsigned beat=h.medSPD() ? (h.med.savedBeat ? h.med.savedBeat : 8) : 0;
			h.setMEDTempo(view.bpm,beat);
			player->setSpeed(h.speed,h.tempo);
			doc.setChanged();
			return true;
		}
		case SetBPM: case SetTicks: case Slower: case Faster: case FewerTicks: case MoreTicks:
			player->getSpeed(bpm,ticks);
			if (classic && doc.getModule()->header.medSPD()) {
				auto &h=doc.getModule()->header;
				int rate=action==SetBPM ? input : view.bpm+(action==Faster)-(action==Slower);
				int length=action==SetTicks ? input : ticks+(action==MoreTicks)-(action==FewerTicks);
				if (rate<1 || rate>240 || length<1 || length>32) return true;
				h.setMEDTempo(rate,0);
				player->setSpeed(h.speed,length);
				doc.setChanged();
				return true;
			}
			if (classic && doc.getModule()->header.medRowsPerBeat) {
				auto &h=doc.getModule()->header;
				int rate=action==SetBPM ? input : view.bpm+(action==Faster)-(action==Slower);
				int beat=action==SetTicks ? input : h.medRowsPerBeat+(action==MoreTicks)-(action==FewerTicks);
				if (rate<1 || beat<1 || beat>32 || (rate*beat+2)/4>XModule::MED_MAX_BPM) return true;
				h.setMEDTempo(rate,beat);
				player->setSpeed(h.speed,ticks);
				doc.setChanged();
				return true;
			}
			player->setSpeed(action==SetBPM ? input : bpm+(action==Faster)-(action==Slower),
			                 action==SetTicks ? input : ticks+(action==MoreTicks)-(action==FewerTicks));
			doc.setChanged();
			return true;
		case Channels4: case Channels5: case Channels6: case Channels7: case Channels8:
		case SplitHQ: {
			if (player->isPlaying()) return true;
			auto &h=doc.getModule()->header;
			if (action==SplitHQ) h.med.highQuality=!h.med.highQuality;
			else {
				unsigned mode=4+action-Channels4;
				if (h.med.spd && h.med.rawSpeed) {
					h.med.channels=mode;
					player->setSpeed(h.medTempo(h.med.rawSpeed),h.tempo);
				} else if (!h.medRowsPerBeat && mode>4 && h.med.channels<=4) {
					h.med.beforeSplit=h.speed;
					if (!h.med.rawSpeed) {
						unsigned best=1;
						for (unsigned s=2;s<=10;++s)
							if (abs(int(MEDSettings::bpm(s))-h.speed)<abs(int(MEDSettings::bpm(best))-h.speed)) best=s;
						h.med.rawSpeed=best;
					}
					player->setSpeed(MEDSettings::bpm(h.med.rawSpeed),h.tempo);
				} else if (!h.medRowsPerBeat && mode==4 && h.med.channels>4 && h.med.beforeSplit)
					player->setSpeed(h.med.beforeSplit,h.tempo);
				h.med.channels=mode;
			}
			doc.setChanged();
			return true;
		}
		case Hex: case Decimal: {
			auto &med=doc.getModule()->header.med;
			if (med.decimalVolume!=(action==Decimal)) {
				med.decimalVolume=action==Decimal;
				doc.setChanged();
			}
			return true;
		}
		case ToggleSTSlides: {
			auto &med=doc.getModule()->header.med;
			med.slideFirstTick=!med.slideFirstTick;
			doc.setChanged();
			return true;
		}
		default: return true;
	}
}

// Standard editors use MED units in this dialog only. Their main toolbar
// continues to show the replayer tempo and ticks per row.
class MEDPlayEditor {
	ModuleEditor &doc;
	PlayerController &player;
	MEDPlayView view={};
	bool external=false;

	// Commands may change the document even when the displayed rate stays
	// constant. During playback only the clock and transport need polling.
	bool refresh(TrackerUIUpdates &ui,bool force,bool invalid)
	{
		mp_sint32 bpm,ticks;
		player.getSpeed(bpm,ticks);
		const unsigned clock=player.externalBPM();
		const auto &module=*doc.getModule();
		const int oldRate=view.bpm,oldLength=view.ticks;
		const bool playing=player.isPlaying(),pattern=player.isPlayingPattern(),filter=player.getAmigaFilter();
		readMEDTempo(view,module,bpm,ticks,true,clock);
		if (!force && view.bpm==oldRate && view.ticks==oldLength && external==(clock!=0) &&
		    view.playing==playing && view.patternPlay==pattern && view.filter==filter) return false;
		external=clock!=0;
		view.playing=playing;
		view.patternPlay=pattern;
		view.filter=filter;
		view.stSlides=!module.header.med.slideFirstTick;
		view.decimal=module.header.med.decimalVolume;
		MEDPlayDialog::update(ui,view,module.header.medRowsPerBeat!=0,external,invalid);
		return true;
	}
public:
	MEDPlayEditor(ModuleEditor &module,PlayerController &controller):doc(module),player(controller) {}
	bool update(TrackerUIUpdates &ui) { return refresh(ui,false,false); }
	TrackerActions::Action handle(TrackerUIUpdates &ui,TrackerActions::Action key,int value,bool shift)
	{
		const auto action=MEDPlayDialog::command(key,shift);
		if (action!=TrackerActions::None) return action;
		const bool valid=applyMEDPlayAction(doc,&player,view,key,value,true);
		refresh(ui,true,!valid);
		return TrackerActions::None;
	}
};

#endif
