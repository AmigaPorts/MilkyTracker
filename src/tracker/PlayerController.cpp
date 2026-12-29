/*
 *  tracker/PlayerController.cpp
 *
 *  Copyright 2009 Peter Barth
 *
 *  This file is part of Milkytracker.
 *
 *  Milkytracker is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  Milkytracker is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with Milkytracker.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

/*
 *  PlayerController.cpp
 *  MilkyTracker
 *
 *  Created by Peter Barth on Tue Mar 15 2005.
 *
 */

#include "PlayerController.h"
#include "MidiStream.h"
#include "NoteEvents.h"
#ifdef MILKY_LINK
#include "TrackerLink.h"
#endif
#include "PlayerMaster.h"
#ifdef MILKY_CAMD
#include "amiga/AmigaMIDI.h"
#elif defined(MILKY_DESKTOP_MIDI)
#include "DesktopMIDI.h"
#endif
#include "MilkyPlay.h"
#include "ResamplerMacros.h"
#include "PPSystem.h"
#include "PlayerCriticalSection.h"
#include "ModuleEditor.h"

class PlayerStatusTracker : public PlayerSTD::StatusEventListener
{
#ifdef MILKY_LINK
	SongGrid::Position nextLoop;
	std::atomic<unsigned> loopPending{0};
#endif
public:
#ifdef MILKY_LINK
	bool queueLoop(const SongGrid::Position &loop)
	{
		if (loopPending.load(std::memory_order_acquire)) return false;
		nextLoop=loop;
		loopPending.store(1,std::memory_order_release);
		return true;
	}
	void clearLoop() { loopPending.store(0); }
#endif
	PlayerStatusTracker(PlayerController& playerController) :
		playerController(playerController)
	{
		clearUpdateCommandBuff();
	}

#ifdef MILKY_CAMD
	AuditionChannels::MidiKeys midiKeys;
#endif
	pp_uint32 auditionGeneration=0;
	// Called with the player stopped or locked. Never replay a queued
	// audition or apply an old key release across a transport restart.
	void resetAudition()
	{
		++auditionGeneration;
#ifdef MILKY_CAMD
		midiKeys.clear();
#endif
		for (mp_sint32 i=rbReadIndex;i<rbWriteIndex;i++) {
			auto &command=updateCommandBuff[i & (UPDATEBUFFSIZE-1)];
			if (command.code==UpdateCommandCodeNote)
				command.code=UpdateCommandCodeInvalid;
		}
	}

	// this is being called from the player callback in a serialized fashion
	virtual void playerTickStarted(PlayerSTD& player, XModule& module)
	{
#ifdef MILKY_LINK
		if (loopPending.load(std::memory_order_acquire)) {
			player.setRowLoop(nextLoop.order,nextLoop.row,nextLoop.length);
			loopPending.store(0,std::memory_order_release);
		}
#endif
		while (rbReadIndex < rbWriteIndex)
		{
			mp_sint32 idx = rbReadIndex & (UPDATEBUFFSIZE-1);

			// handle notes that are played from external source
			// i.e. keyboard playback
			switch (updateCommandBuff[idx].code)
			{
				case UpdateCommandCodeMainVolume:
					player.setSongMainVolume((mp_ubyte)module.header.mainvol);
					break;

				case UpdateCommandCodeTrackVolume:
					player.resetTrackVolume(updateCommandBuff[idx].data[0]);
					break;

				case UpdateCommandCodeNote:
				{
					UpdateCommandNote* command = reinterpret_cast<UpdateCommandNote*>(&updateCommandBuff[idx]);
					mp_sint32 note = command->note;
					if (note)
					{
						player.playNote(command->channel, note,
										command->ins,
										command->volume);
						command->note = 0;
					}
					break;
				}

				case UpdateCommandCodeSample:
				{
					UpdateCommandSample* command = reinterpret_cast<UpdateCommandSample*>(&updateCommandBuff[idx]);
					const TXMSample* smp = command->smp;
					if (smp)
					{
						playSampleInternal(player, command->channel, smp, command->currentSamplePlayNote,
										   command->rangeStart, command->rangeEnd, command->paulaPeriod);
						command->smp = NULL;
					}

					break;
				}

			}
			rbReadIndex++;
		}
	}

	virtual void patternEndReached(PlayerSTD& player, XModule& module, mp_sint32& newOrderIndex)
	{
		handleQueuedPositions(player, newOrderIndex);
	}

	void queueVolumeUpdate(mp_sint32 channel)
	{
		// Read the current document on the player thread, like a restart.
		// No mixer suspension or stale volume value across a song change.
		UpdateCommand& command = updateCommandBuff[rbWriteIndex & (UPDATEBUFFSIZE-1)];
		command.data[0] = channel;
		command.code = channel < 0 ? UpdateCommandCodeMainVolume : UpdateCommandCodeTrackVolume;
		rbWriteIndex++;
	}

	void playNote(mp_ubyte chn, mp_sint32 note, mp_sint32 ins, mp_sint32 vol/* = -1*/)
	{
		// fill ring buffer with note entries
		// the callback will query these notes and play them
		mp_sint32 idx = rbWriteIndex & (UPDATEBUFFSIZE-1);
		UpdateCommandNote* command = reinterpret_cast<UpdateCommandNote*>(&updateCommandBuff[idx]);
		command->channel = chn;
		command->ins = ins;
		command->volume = vol;
		command->note = note;
		// code needs to be filled in last
		command->code = UpdateCommandCodeNote;
		rbWriteIndex++;
	}

	void playSample(mp_ubyte chn, const TXMSample& smp, mp_sint32 currentSamplePlayNote, mp_sint32 rangeStart, mp_sint32 rangeEnd, mp_uint32 paulaPeriod)
	{
		// fill ring buffer with sample playback entries
		mp_sint32 idx = rbWriteIndex & (UPDATEBUFFSIZE-1);
		UpdateCommandSample* command = reinterpret_cast<UpdateCommandSample*>(&updateCommandBuff[idx]);
		command->channel = chn;
		command->currentSamplePlayNote = currentSamplePlayNote;
		command->paulaPeriod = paulaPeriod;
		command->rangeStart = rangeStart;
		command->rangeEnd = rangeEnd;
		command->smp = &smp;
		command->code = UpdateCommandCodeSample;
		rbWriteIndex++;
	}

private:
	PlayerController& playerController;

	void handleQueuedPositions(PlayerSTD& player, mp_sint32& poscnt)
	{
		// there is a queued position
		if (playerController.nextOrderIndexToPlay != -1)
		{
			// the new order the queued one
			poscnt = playerController.nextOrderIndexToPlay;
			// the queued one becomes invalid
			playerController.nextOrderIndexToPlay = -1;
			// we're no longer in pattern play mode...
			playerController.patternPlay = false;
			// ... that's why we're going to set the pattern index to -1
			playerController.patternIndex = -1;
			player.setPatternToPlay(-1);
		}
		// there is a queued pattern
		else if (playerController.nextPatternIndexToPlay != -1)
		{
			// the new pattern index
			player.setPatternToPlay(playerController.nextPatternIndexToPlay);
			// we're no in pattern play mode
			playerController.patternPlay = true;
			// that's our new pattern
			playerController.patternIndex = playerController.nextPatternIndexToPlay;
			// the queued one becomes invalid
			playerController.nextPatternIndexToPlay = -1;
		}
	}

	void playSampleInternal(PlayerSTD& player, mp_ubyte chn, const TXMSample* smp, mp_sint32 currentSamplePlayNote,
							mp_sint32 rangeStart, mp_sint32 rangeEnd, mp_uint32 paulaPeriod)
	{
		// A period audition uses the same fixed-point PAL clock as MED
		// playback, independently of the song mode and sample tuning.
		if (paulaPeriod)
			player.setPALPeriod(chn, paulaPeriod << 10);
		else {
			const pp_int32 period = player.getlogperiod(currentSamplePlayNote+1, smp->relnote, smp->finetune) << 8;
			player.setFreq(chn, player.getlogfreq(period), period);
		}
		player.setVol(chn, (smp->vol*512)/255);
		player.setPan(chn, 128);

		player.chninfo[chn].flags |= 0x100; // CHANNEL_FLAGS_UPDATE_IGNORE

		pp_int32 flags = (smp->type >> 2) & 4;

		if (rangeStart == -1 && rangeEnd == -1)
		{
			flags |= smp->type & 3;

			if (flags & 3)
				player.playSample(chn, smp->handle(), smp->samplen, 0, 0, false, smp->loopstart, smp->loopstart+smp->looplen, flags);
			else
				player.playSample(chn, smp->handle(), smp->samplen, 0, 0, false, 0, smp->samplen, flags);
		}
		else
		{
			if (rangeStart == -1 || rangeEnd == -1)
				return;

			if (rangeEnd > (signed)smp->samplen)
				rangeEnd = smp->samplen;

			player.playSample(chn, smp->handle(), smp->samplen, rangeStart, 0, false, 0, rangeEnd, flags);
		}
	}

	void clearUpdateCommandBuff()
	{
		memset(updateCommandBuff, 0, sizeof(updateCommandBuff));
		rbReadIndex = rbWriteIndex = 0;
	}

	enum
	{
		// must be 2^n
		UPDATEBUFFSIZE = 128
	};

	enum UpdateCommandCodes
	{
		UpdateCommandCodeInvalid = 0,
		UpdateCommandCodeNote,
		UpdateCommandCodeSample,
		UpdateCommandCodeMainVolume,
		UpdateCommandCodeTrackVolume,
	};

	struct UpdateCommand
	{
		mp_ubyte code;
		mp_uint32 data[8];
		void* pdata[8];
	};

	struct UpdateCommandNote
	{
		mp_ubyte code;
		mp_sint32 note;
		mp_sint32 channel;
		mp_sint32 ins;
		mp_sint32 volume;
		mp_uint32 data[4];
		void* pdata[8];
	};

	struct UpdateCommandSample
	{
		mp_ubyte code;
		mp_uint32 currentSamplePlayNote;
		mp_uint32 rangeStart;
		mp_uint32 rangeEnd;
		mp_sint32 channel;
		mp_uint32 paulaPeriod;
		mp_uint32 data[3];
		const TXMSample* smp;
		void* pdata[7];
	};

	UpdateCommand updateCommandBuff[UPDATEBUFFSIZE];

	mp_sint32 rbReadIndex;
	mp_sint32 rbWriteIndex;
};

void PlayerController::assureNotSuspended()
{
	if (mixer->isDevicePaused(player))
	{
		mixer->resumeDevice(player);
		if (suspended)
			suspended = false;
	}
}

void PlayerController::reset()
{
	if (!player)
		return;

	playerStatusTracker->resetAudition();
	// reset internal player variables (effect memory) and looping information
#ifdef MILKY_LINK
	playerStatusTracker->clearLoop();
	linkPreroll=false;
	linkStarted=false;
#endif
	player->BPMCounter = 0;
	player->reset();
	// reset mixer channels (stop playing channels)
	player->resetChannelsFull();
}

bool PlayerController::detachDevice()
{
	if (!mixer->isDeviceRemoved(player))
	{
		return mixer->removeDevice(player);
	}
	return false;
}

PlayerController::PlayerController(MasterMixer* mixer, bool fakeScopes) :
	mixer(mixer),
	player(NULL),
	module(NULL),
	criticalSection(NULL),
	playerStatusTracker(new PlayerStatusTracker(*this)),
	patternPlay(false), playRowOnly(false),
	patternIndex(-1),
	nextOrderIndexToPlay(-1),
	nextPatternIndexToPlay(-1),
	lastPosition(-1), lastRow(-1),
	suspended(false),
	firstRecordChannelCall(true),
	numPlayerChannels(TrackerConfig::numPlayerChannels),
	numVirtualChannels(TrackerConfig::numVirtualChannels),
	totalPlayerChannels(numPlayerChannels + numVirtualChannels + 2),
	useVirtualChannels(TrackerConfig::useVirtualChannels),
	multiChannelKeyJazz(true),
	multiChannelRecord(true),
	mixerDataCacheSize(fakeScopes ? 0 : 512*2),
	mixerDataCache(fakeScopes ? NULL : new mp_sint32[mixerDataCacheSize])
{
	criticalSection = new PlayerCriticalSection(*this);

	player = new PlayerSTD(mixer->getSampleRate(), playerStatusTracker);
#ifdef MILKY_CAMD
	midi=AmigaMIDI::createStream();
#elif defined(MILKY_DESKTOP_MIDI)
	midi=DesktopMIDI::createStream();
#endif
#if defined(MILKY_LINK) && !defined(AMIGA_ARCH)
	// Install the stream before the device can start mixing.
	if (!midi) midi=new MidiStream(false,false,0);
	midi->useLinkQueue(TrackerLink::audioTime);
#endif
	player->setMidiStream(midi);
#ifdef MILKY_LINK
	if (TrackerLink::enabled() && !(midi && midi->clockIn)) followLink(true);
#endif
	player->setPlayMode(PlayerBase::PlayMode_FastTracker2);
	player->resetMainVolumeOnStartPlay(false);
	player->setBufferSize(mixer->getBufferSize());

	currentPlayingChannel = useVirtualChannels ? numPlayerChannels : 0;

	pp_uint32 i;

	for (i = 0; i < sizeof(muteChannels) / sizeof(bool); i++)
		muteChannels[i] = false;

	for (i = 0; i < sizeof(recordChannels) / sizeof(bool); i++)
		recordChannels[i] = false;

	for (i = 0; i < sizeof(panning) / sizeof(mp_ubyte); i++)
	{
		switch (i & 3)
		{
			case 0:
				panning[i] = 0;
				break;
			case 1:
				panning[i] = 255;
				break;
			case 2:
				panning[i] = 255;
				break;
			case 3:
				panning[i] = 0;
				break;
		}
	}
}

PlayerController::~PlayerController()
{
#ifdef MILKY_LINK
	TrackerLink::detach(*this);
#endif
	delete[] mixerDataCache;

	if (player)
	{
		detachDevice();
		delete player;
	}

#ifdef MILKY_CAMD
	AmigaMIDI::closeStream(midi);
#else
#ifdef MILKY_DESKTOP_MIDI
	DesktopMIDI::detach(*this);
#endif
	delete midi;
#endif
	delete displayNotes;
	delete playerStatusTracker;

	delete criticalSection;
}

void PlayerController::attachModuleEditor(ModuleEditor* moduleEditor)
{
	if (this->moduleEditor!=moduleEditor) clearSongPosition();
	this->moduleEditor = moduleEditor;
	this->module = moduleEditor->getModule();

	if (!player)
		return;

	if (!mixer->isDeviceRemoved(player))
		mixer->removeDevice(player);

	ASSERT(sizeof(muteChannels)/sizeof(bool) >= (unsigned)totalPlayerChannels);

	playerStatusTracker->resetAudition();
	player->startPlaying(module, true, 0, 0, totalPlayerChannels, panning, true);

	// restore muting
	for (mp_sint32 i = 0; i < numPlayerChannels; i++)
		player->muteChannel(i, muteChannels[i]);

	mixer->addDevice(player);
}

void PlayerController::playSongFromUI(mp_sint32 order,mp_sint32 row,bool *muted)
{
	playSong(order,row,muted);
#ifdef MILKY_LINK
	if (isPlaying()) TrackerLink::sendTransport(*this,true);
#endif
}

void PlayerController::playPatternFromUI(mp_sint32 pattern,mp_sint32 order,mp_sint32 row,bool *muted)
{
	playPattern(pattern,order,row,muted);
#ifdef MILKY_LINK
	if (isPlaying()) TrackerLink::sendTransport(*this,true);
#endif
}

void PlayerController::stopFromUI()
{
	stopInternal(true,TransportSource::UI);
}

// A local selection follows the existing transport. It is not a new
// Play button press and must not schedule another Link start.
void PlayerController::followOrder(bool *muted,bool followSong,bool liveSwitch)
{
	if (!moduleEditor) return;
	const auto order=moduleEditor->getCurrentOrderIndex();
	const auto pattern=moduleEditor->getCurrentPatternIndex();
	if (liveSwitch) {
		if (isPlayingPattern()) setNextPatternToPlay(pattern);
		else setNextOrderToPlay(order);
	} else if (isPlaying() && !isPlayingRowOnly()) {
		if (isPlayingPattern()) playPattern(pattern,order,-1,muted);
		else if (followSong) playSong(order,0,muted);
	}
}

void PlayerController::playSong(mp_sint32 startIndex, mp_sint32 rowPosition, bool* muteChannels, const SongGrid::Position &loop)
{
	playSongAt(startIndex,rowPosition,muteChannels,loop,-1);
}

void PlayerController::playSongAt(mp_sint32 startIndex,mp_sint32 rowPosition,bool *muteChannels,
                                  const SongGrid::Position &loop,int midiQuarter)
{
	if (!player)
		return;

	if (!module)
		return;

	if (!module->isModuleLoaded())
		return;

	assureNotSuspended();

	if (!suspended)
		criticalSection->enter(false);

	readjustSpeed();

	reset();

	player->setPatternToPlay(-1);
	setNextOrderToPlay(-1);
	setNextPatternToPlay(-1);

	// muting has been reset, restore it
	for (mp_sint32 i = 0; i < numPlayerChannels; i++)
	{
		player->muteChannel(i, muteChannels[i]);
		this->muteChannels[i] = muteChannels[i];
	}
	player->restart(startIndex, rowPosition, false, panning);
	if (loop.length) player->setRowLoop(loop.order,loop.row,loop.length);
	player->setIdle(false);
	midiResumeTick=midiResumeOffset=0;
	if (midi) {
		const unsigned offset=midiQuarter>0 ? player->seekMidiRow(0,midiQuarter) : 0;
		midi->start(midiQuarter>=0 || startIndex || rowPosition,offset);
	}
	//resetPlayTimeCounter();

	patternPlay = false;
	playRowOnly = false;
	patternIndex = 0;

	criticalSection->leave(false);
}

void PlayerController::playPattern(mp_sint32 index, mp_sint32 songPosition, mp_sint32 rowPosition, bool* muteChannels, bool playRowOnly/* = false*/)
{
	if (!player)
		return;

	if (!module)
		return;

	if (!module->isModuleLoaded())
		return;

	assureNotSuspended();

	if (!suspended)
		criticalSection->enter(false);

	readjustSpeed();

	reset();

	setCurrentPatternIndex(index);
	setNextOrderToPlay(-1);
	setNextPatternToPlay(-1);

	// muting has been reset, restore it
	for (mp_sint32 i = 0; i < numPlayerChannels; i++)
	{
		player->muteChannel(i, muteChannels[i]);
		this->muteChannels[i] = muteChannels[i];
	}

	if (rowPosition == -1)
	{
		rowPosition = player->getRow();
		if (rowPosition >= module->phead[index].rows)
			rowPosition = 0;
	}

	player->restart(songPosition, rowPosition, false, panning, playRowOnly);
	midiResumeTick=midiResumeOffset=0;
	if (midi && !playRowOnly) midi->start(rowPosition!=0);
	player->setIdle(false);
	//resetPlayTimeCounter();

	patternPlay = true;
	this->playRowOnly = playRowOnly;
	patternIndex = index;

	criticalSection->leave(false);
}

void PlayerController::setCurrentPatternIndex(mp_sint32 index)
{
	if (player)
		player->setPatternToPlay(index);
}

void PlayerController::stop(bool bResetMainVolume/* = true*/)
{
	stopInternal(bResetMainVolume,TransportSource::Internal);
}

void PlayerController::stopInternal(bool bResetMainVolume,TransportSource source)
{
	const bool external=source==TransportSource::MIDI;
	if (!player)
		return;

	if (!module)
		return;

#ifdef MILKY_LINK
	const bool localStop=source==TransportSource::UI && midi && midi->linkIn && isPlaying() && !playRowOnly;
	const unsigned finalClocks=localStop ? TrackerLink::sendTransport(*this,false) : 0;
	linkPreroll=false;
#endif
	if (!suspended)
		criticalSection->enter(false);

#ifdef MILKY_LINK
	if (localStop) midi->finishLinkClock(finalClocks);
#endif
	// A repeated MIDI Stop still silences previews, but must keep the
	// previous position until Start, a seek or a new song supersedes it.
	if (!external) midiResumeTick=midiResumeOffset=0;
	if (external && midi && isPlaying() && !playRowOnly) {
		midiResumeOffset=player->finishMidiClock();
		midiResumeTick=player->ticker;
	}
	if (isPlaying() && !playRowOnly)
	{
		// MIDI Stop needs the next tick to render. The display snapshot
		// can still refer to the first packet of an earlier audio buffer.
		lastPosition = external ? player->poscnt : player->getOrder();
		lastRow = external ? player->rowcnt : player->getRow();
		wasPlayingPattern = isPlayingPattern();
	}
	else if (!external)
	{
		lastPosition = -1;
		lastRow = -1;
		wasPlayingPattern = false;
	}

	patternPlay = false;
	playRowOnly = false;

	readjustSpeed();

	player->setIdle(true);
	reset();
	player->restart(0, 0, true, panning);

	// muting has been reset, restore it
	for (mp_sint32 i = 0; i < numPlayerChannels; i++)
	{
		player->muteChannel(i, muteChannels[i]);
		this->muteChannels[i] = muteChannels[i];
	}

	// reset internal variables
	if (bResetMainVolume)
		resetMainVolume();

	setNextOrderToPlay(-1);
	setNextPatternToPlay(-1);

	criticalSection->leave(false);
}

unsigned PlayerController::songPeriod(int rows)
{
	mp_sint32 bpm,ticks;
	getSpeed(bpm,ticks);
	if (!module) return 0;
	if (!bpm || !ticks) { bpm=module->header.speed; ticks=module->header.tempo; }
	if (rows<0) rows=midi ? midi->rowsPerBeat.load() : 0;
	return module->header.syncPeriod(bpm,ticks,rows,player && player->isPlaying() ? player->syncCycles() : 0);
}

bool PlayerController::linkActive() const
{
	return midi && midi->linkIn;
}

unsigned PlayerController::linkPeriod() const
{
#ifdef MILKY_LINK
	if (linkActive()) return TrackerLink::period();
#endif
	return 0;
}

TempoReadout PlayerController::linkTempo()
{
	if (!linkActive()) return {};
	return {songPeriod(),linkPeriod(),true};
}

unsigned PlayerController::externalBPM() const
{
#ifdef MILKY_LINK
	if (linkActive() && TrackerLink::mode()==TrackerLink::Mode::In) return TrackerLink::playbackBPM();
#endif
	return midi && midi->clockIn ? midi->inputBPM(PPGetTickCount()) : 0;
}

bool PlayerController::followsExternalClock() const
{
	return midi && midi->external();
}

void PlayerController::clearSongPosition()
{
	midiPosition=-1;
	midiResumeTick=midiResumeOffset=0;
	lastPosition=lastRow=-1;
	wasPlayingPattern=false;
}

void PlayerController::stopExternalSong()
{
	stopInternal(true,TransportSource::MIDI);
}

void PlayerController::continueExternalSong()
{
	if (midiPosition<0) {
		if (!isPlaying()) continuePlaying(true,TransportSource::MIDI);
		return;
	}
	// MIDI SPP units are six clocks, four units per quarter note.
	const unsigned position=midiPosition;
	midiPosition=-1;
	if (!module || !midi) return;
	const unsigned rows=midi->rowsPerBeat.load();
	SongGrid grid={rows ? rows : module->header.syncRows(),24};
	SongGrid::Position point;
	unsigned quarter;
	if (grid.locateMidi(*module,position,point,quarter))
		playSongAt(point.order,point.row,muteChannels,{},quarter);
	else stop();
}

#ifdef MILKY_LINK
bool PlayerController::linkRegion(const LinkLaunch &launch,unsigned rows,unsigned resolution) const
{
	if (!module) return false;
	SongGrid grid={rows ? rows : module->header.syncRows(),resolution};
	SongGrid::Position loop;
	return grid.locate(*module,launch.firstBeat,launch.loopBeats,1,loop);
}

void PlayerController::updateArrangement(const LiveArrangement &range,unsigned resolution)
{
	if (!module || !midi) return;
	const unsigned rows=midi->rowsPerBeat.load();
	SongGrid grid={rows ? rows : module->header.syncRows(),resolution};
	const unsigned scale=grid.rows*resolution;
	if (range==live && (!range.connected || scale==liveScale)) return;
	SongGrid::Position loop,point;
	const bool valid=!range.connected ||
		(grid.locate(*module,range.start,0,960,point) &&
		 (!range.length || grid.locate(*module,range.first,range.length,960,loop)));
	// A moved start marker affects the next start. A moved brace
	// changes only the wrap point, without suspending the audio driver.
	if (linkStarted && (linkPreroll || isPlaying()) &&
	    (live.connected!=range.connected || live.length!=range.length ||
	     live.first!=range.first || liveScale!=scale) &&
	    !playerStatusTracker->queueLoop(loop)) return;
	live=range;
	liveScale=scale;
	invalidLiveRange=!valid;
}

void PlayerController::startLinkSong(unsigned resolution)
{
	if (!module || !midi) return;
	const unsigned rows=midi->rowsPerBeat.load();
	SongGrid grid={rows ? rows : module->header.syncRows(),resolution};
	SongGrid::Position point,loop;
	if (live.connected) {
		invalidLiveRange=!grid.locate(*module,live.start,0,960,point) ||
			(live.length && !grid.locate(*module,live.first,live.length,960,loop));
		if (invalidLiveRange) return;
	} else {
		if (!grid.locate(*module,linkLaunch.firstBeat,linkLaunch.loopBeats,1,loop)) return;
		point=loop;
	}
	playSong(point.order,point.row,muteChannels,loop);
	linkStarted=isPlaying();
}

void PlayerController::followLink(bool enable)
{
	if (!enable) {
		live={};
		invalidLiveRange=false;
	}
	if (!midi && enable) {
		midi=new MidiStream(false,false,0);
		player->setMidiStream(midi);
	}
	if (midi) midi->linkIn=enable;
}
#endif

void PlayerController::continuePlaying()
{
	continuePlaying(true);
}

void PlayerController::continuePlaying(bool assureNotSuspended,TransportSource source)
{
	const bool external=source==TransportSource::MIDI;
	if (lastPosition == -1 || lastRow == -1)
		return;

	if (!player)
		return;

	if (!module)
		return;

	if (!module->isModuleLoaded())
		return;

	if (assureNotSuspended)
		this->assureNotSuspended();

	if (!suspended)
		criticalSection->enter(false);

	readjustSpeed();

	if (wasPlayingPattern)
		player->setPatternToPlay(patternIndex);
	else
		player->setPatternToPlay(-1);

	for (mp_sint32 i = 0; i < numPlayerChannels; i++)
		player->muteChannel(i, muteChannels[i]);

	playerStatusTracker->resetAudition();
	player->restart(lastPosition, lastRow, false, panning);
	player->setIdle(false);
	if (external && midiResumeTick) player->seekMidiRow(midiResumeTick);
	if (midi) midi->start(true,external ? midiResumeOffset : 0);

	patternPlay = wasPlayingPattern;
	playRowOnly = false;

	criticalSection->leave(false);
}

void PlayerController::restartPlaying()
{
	if (!player)
		return;

	if (!module)
		return;

	if (!module->isModuleLoaded())
		return;

	clearSongPosition();
	lastPosition = lastRow = 0;
}

bool PlayerController::isPlaying() const
{
#ifdef MILKY_LINK
	if (linkPreroll) return false;
#endif
	if (!player)
		return false;

	if (!module)
		return false;

	return player->isPlaying() && (!player->isIdle()) && !player->hasSongHalted();
}

bool PlayerController::isPlayingRowOnly() const
{
	if (!player)
		return false;

	if (!module)
		return false;

	return playRowOnly;
}

bool PlayerController::isActive() const
{
	if (!player)
		return false;

	if (!module)
		return false;

	return player->isPlaying() && (!player->isIdle());
}

bool PlayerController::isPlayingPattern(mp_sint32 index) const
{
	if (!player)
		return false;

	if (index < 0)
		return false;

	if (player->getPatternToPlay() < 0)
		return false;

	return isPlayingPattern() && (player->getPatternToPlay() == index);
}

void PlayerController::setNextOrderToPlay(mp_sint32 orderIndex)
{
	nextOrderIndexToPlay = orderIndex;
	if (orderIndex != -1)
		nextPatternIndexToPlay = -1;
}

mp_sint32 PlayerController::getNextOrderToPlay() const
{
	return nextOrderIndexToPlay;
}

void PlayerController::setNextPatternToPlay(mp_sint32 patternIndex)
{
	nextPatternIndexToPlay = patternIndex;
	if (patternIndex != -1)
		nextOrderIndexToPlay = -1;
}

mp_sint32 PlayerController::getNextPatternToPlay() const
{
	return nextPatternIndexToPlay;
}

void PlayerController::pause()
{
	if (player)
		player->pausePlaying();
}

void PlayerController::unpause()
{
	if (player)
		player->resumePlaying();
}

bool PlayerController::isPaused() const
{
	if (player)
		return player->isPaused();

	return false;
}

bool PlayerController::getAmigaFilter() const
{
	return player ? player->amigaFilter : module && module->header.med.filterOn;
}

void PlayerController::setAmigaFilter(bool enabled)
{
	if (module) module->header.med.filterOn=enabled;
	if (player) player->amigaFilter=enabled;
}

void PlayerController::getSpeed(mp_sint32& BPM, mp_sint32& speed)
{
	if (player && player->isPlaying())
	{
		BPM = player->getTempo();
		speed = player->getSpeed();
	}
	else if (module)
	{
		BPM = module->header.speed;
		speed = module->header.tempo;
	}
	else
	{
		BPM = 125;
		speed = 6;
	}
}

static bool usesMEDTiming(const XModule *module)
{
	return module && ((module->header.flags & XModule::MODULE_MEDTIMING) ||
	                   module->header.medSPD() || module->header.medRowsPerBeat);
}

void PlayerController::setSpeed(mp_sint32 BPM, mp_sint32 speed, bool adjustModuleHeader/* = true*/)
{
	if (!player)
		return;

	// MED beat lengths can put the effective tempo outside FT2's range.
	// Keep it intact when selecting a tab or readjusting playback speed.
	const bool med = usesMEDTiming(module);
	const int minBPM = med ? 1 : 32;
	const int maxBPM = med ? XModule::MED_MAX_BPM : 255;
	const int maxSpeed = med ? 32 : 31;
	if (BPM < minBPM) BPM = minBPM;
	if (BPM > maxBPM) BPM = maxBPM;
	if (speed < 1) speed = 1;
	if (speed > maxSpeed) speed = maxSpeed;

	if (player->isPlaying())
	{
		player->setTempo(BPM);
		player->setSpeed(speed);
		// this is a MUST!!!
		pp_uint32 bpmRate = player->getbpmrate(BPM);
		player->adder = bpmRate;
	}

	if (module && adjustModuleHeader)
	{
		module->header.speed = BPM;
		module->header.tempo = speed;
	}
}

void PlayerController::readjustSpeed(bool adjustModuleHeader/* = true*/)
{
	mp_sint32 speed, bpm;
	getSpeed(bpm, speed);
	// A MED effect can change the live tick rate independently of the
	// initial speed word and beat grouping. Transport resets must keep
	// those in sync. Explicit editor changes call setSpeed directly.
	setSpeed(bpm, speed, adjustModuleHeader && !usesMEDTiming(module));
}

void PlayerController::playSample(const TXMSample& smp, mp_sint32 currentSamplePlayNote, mp_sint32 rangeStart/* = -1*/, mp_sint32 rangeEnd/* = -1*/, mp_uint32 paulaPeriod)
{
	if (!player)
		return;

	assureNotSuspended();

	if (player->isPlaying())
	{
		pp_int32 i = numPlayerChannels + numVirtualChannels + 1;

		playerStatusTracker->playSample(i, smp, currentSamplePlayNote, rangeStart, rangeEnd, paulaPeriod);
	}

}

void PlayerController::stopSample()
{
	if (!player)
		return;

	if (player->isPlaying())
	{
		// doesn't seem to be a critical race condition
		pp_int32 i = numPlayerChannels + numVirtualChannels + 1;

		player->stopSample(i);

		player->chninfo[i].flags &= ~0x100; // CHANNEL_FLAGS_UPDATE_IGNORE
	}

}

void PlayerController::stopInstrument(mp_sint32 insIndex)
{
	if (!player)
		return;

	if (player->isPlaying())
	{
		// doesn't seem to be a critical race condition
		for (pp_int32 i = 0; i < numPlayerChannels + numVirtualChannels; i++)
		{
			if (player->chninfo[i].ins == insIndex)
			{
				player->stopSample(i);
				player->chninfo[i].flags &= ~0x100; // CHANNEL_FLAGS_UPDATE_IGNORE
			}
		}
	}
}

void PlayerController::playNote(mp_ubyte chn, mp_sint32 note, mp_sint32 i, mp_sint32 vol/* = -1*/)
{
	if (!player)
		return;

	assureNotSuspended();

#ifdef MILKY_CAMD
	playerStatusTracker->midiKeys.displace(chn);
#endif
	// note playing goes synchronized in the playback callback
	playerStatusTracker->playNote(chn, note, i, vol);
}

void PlayerController::suspendPlayer(bool bResetMainVolume/* = true*/, bool stopPlaying/* = true*/)
{
	if (!player || suspended || mixer->isDeviceRemoved(player))
		return;

	mixer->pauseDevice(player);
	suspended = true;

	if (stopPlaying)
	{
		stopSample();
		stop(bResetMainVolume);
	}
}

void PlayerController::resumePlayer(bool continuePlaying)
{
	if (!player)
		return;

	if (continuePlaying)
		this->continuePlaying(!suspended);

	if (suspended)
	{
		mixer->resumeDevice(player);
		suspended = false;
	}
}

void PlayerController::setNoteEvents(NoteEvents *events)
{
	if (player) player->setNoteEvents(events);
}

// A desktop player may outlive its editor tab or change layouts during
// playback. Install one queue on first use and keep it until audio stops.
NoteEvents &PlayerController::displayNoteEvents()
{
	if (!displayNotes) {
		displayNotes=new NoteEvents;
		criticalSection->enter(false);
		setNoteEvents(displayNotes);
		criticalSection->leave(false);
	}
	return *displayNotes;
}

void PlayerController::muteChannel(mp_sint32 c, bool m)
{
	muteChannels[c] = m;
	if (midi && m) midi->release(c,true);

	if (player)
		player->muteChannel(c, m);
}

mp_sint32 PlayerController::getChannelLevel(mp_sint32 c, signed char *trace, int *pan) const
{
	if (!player || c<0 || c>=player->initialNumChannels) return 0;
	const ChannelMixer::TMixerChannel &ch=player->channel[c];
	if (pan) *pan=ch.pan;
	if (!(ch.flags & ChannelMixer::MP_SAMPLE_PLAY) || (ch.flags & ChannelMixer::MP_SAMPLE_MUTE))
		return 0;
	// Estimate the peak at the current source position. Reading a short
	// interval also works with direct DMA, which has no software mix buffer.
	const mp_sbyte *pcm=SamplePool::pcm(ch.sample);
	if (!pcm || ch.smppos<0 || ch.smplen<=0) return 0;
	mp_sint32 pos=ch.smppos;
	if (pos>=ch.loopend && (ch.flags&3) && ch.loopend>ch.loopstart)
		pos=ch.loopstart+(pos-ch.loopstart)%(ch.loopend-ch.loopstart);
	mp_sint32 peak=0;
	for (int i=0; i<48 && pos<ch.smplen && pos<ch.loopend; ++i,++pos) {
		mp_sint32 v=(ch.flags&4) ? reinterpret_cast<const mp_sword *>(pcm)[pos] : pcm[pos]*256;
		if (trace) trace[i]=v>>10;
		if (v<0) v=-v;
		if (v>peak) peak=v;
	}
	return (peak*ch.vol)>>15;
}

bool PlayerController::isChannelMuted(mp_sint32 c)
{
	return muteChannels[c];
	// do not poll the state from the player it will be resetted when the
	// player stops playing of a song
	/*if (player)
	{
		if (!player->getPlayerInstance())
			return false;

		return static_cast<PlayerSTD*>(player->getPlayerInstance())->isChannelMuted(c);
	}

	return false;*/
}

void PlayerController::recordChannel(mp_sint32 c, bool m)
{
	recordChannels[c] = m;
}

bool PlayerController::isChannelRecording(mp_sint32 c)
{
	return recordChannels[c];
}

void PlayerController::reallocateChannels(mp_sint32 moduleChannels/* = 32*/, mp_sint32 virtualChannels/* = 0*/)
{

    // channels might be changed, we need to make sure playing is stopped firstly
    bool paused = false;
    if (player && module) {
        paused = player->isPaused();
        stop(false);
    }

	numPlayerChannels = moduleChannels;
	numVirtualChannels = virtualChannels;
    totalPlayerChannels = numPlayerChannels + (numVirtualChannels >= 0 ? numVirtualChannels : 0) + 2;

    if (player && module) {
        // reattaching will cause the desired channels to be allocated
        attachModuleEditor(moduleEditor);
        if (paused)
            player->pausePlaying();
        continuePlaying();
    }
}

void PlayerController::setUseVirtualChannels(bool bUseVirtualChannels)
{
	useVirtualChannels = bUseVirtualChannels;

	currentPlayingChannel = useVirtualChannels ? numPlayerChannels : 0;
}

void PlayerController::resetFirstPlayingChannel()
{
	for (pp_int32 i = 0; i < module->header.channum; i++)
	{
		if (recordChannels[i])
		{
			currentPlayingChannel = i;
			break;
		}
	}
}

#ifdef MILKY_CAMD
int PlayerController::auditionMidi(unsigned key,int track,int note,int instrument,int volume,int recordRow,int recordOrder)
{
	auto &keys=playerStatusTracker->midiKeys;
	const auto old=keys.release(key);
	// Recording uses the actual pattern track. A preview never changes
	// which cell is written, even when CHRD advances the edit cursor.
	const int channel=recordRow>=0 ? track : getNextPlayingChannel(track,keys.occupied());
	if (old.instrument && old.channel!=channel)
		playNote(old.channel,XModule::NOTE_OFF,old.instrument);
	if (channel>=0) {
		playNote(channel,note,instrument,volume);
		keys.assign(key,channel,instrument,recordRow,recordOrder);
	}
	return channel;
}

AuditionChannels::MidiKeys::Voice PlayerController::releaseMidi(unsigned key)
{
	const auto voice=playerStatusTracker->midiKeys.release(key);
	if (voice.instrument) playNote(voice.channel,XModule::NOTE_OFF,voice.instrument);
	return voice;
}
#endif

mp_sint32 PlayerController::getNextPlayingChannel(mp_sint32 currentChannel,const AuditionChannels::Held &held)
{
	if (useVirtualChannels && numVirtualChannels>0)
	{
		const auto *driver=mixer->getAudioDriver();
		const int limit=driver && module ? driver->auditionChannelLimit(module->header) : 0;
		return AuditionChannels::next(numPlayerChannels,numVirtualChannels,limit,
		                              currentChannel,currentPlayingChannel,held);
	}
	// if we're not using virtual channels for instrument playback
	// just use the module channels and cut notes which are playing
	else if (multiChannelKeyJazz)
	{
		mp_sint32 res = currentPlayingChannel/*++*/;
		//if (currentPlayingChannel >= module->header.channum)
		//	currentPlayingChannel = 0;

		bool found = false;
		for (pp_int32 i = currentPlayingChannel+1; i < currentPlayingChannel + 1 + module->header.channum; i++)
		{
			pp_int32 c = i % module->header.channum;
			if (recordChannels[c])
			{
				currentPlayingChannel = c;
				found = true;
				break;
			}
		}

		return found ? res : currentChannel;
	}

	return currentChannel;
}

pp_uint32 PlayerController::auditionGeneration() const
{
	return playerStatusTracker->auditionGeneration;
}

void PlayerController::initRecording()
{
	firstRecordChannelCall = true;
}

bool PlayerController::toggleRecordingChannel(int track)
{
	if (!module || track<0 || track>=module->header.channum) return false;
	recordChannel(track,!recordChannels[track]);
	resetFirstPlayingChannel();
	return recordChannels[track];
}

mp_sint32 PlayerController::getNextRecordingChannel(mp_sint32 currentChannel,int tracks,
                                                    const AuditionChannels::Held &held)
{
	if (!module || tracks>module->header.channum) return -1;
	if (!multiChannelRecord) return currentChannel>=0 && currentChannel<tracks ? currentChannel : -1;
#ifdef MILKY_CAMD
	const auto occupied=held | playerStatusTracker->midiKeys.occupied();
#else
	const auto &occupied=held;
#endif
	return AuditionChannels::nextRecording(currentChannel,tracks,recordChannels,
	                                       firstRecordChannelCall,occupied);
}

mp_sint32 PlayerController::getSongMainVolume()
{
	if (!player || !module)
		return 255;

	return player->getSongMainVolume();
}

void PlayerController::queueVolumeUpdate(mp_sint32 channel)
{
	if (player && module && channel >= -1 && channel < module->header.channum)
		playerStatusTracker->queueVolumeUpdate(channel);
}

void PlayerController::resetMainVolume()
{
	if (!player || !module)
		return;

	player->setSongMainVolume((mp_ubyte)module->header.mainvol);
}

mp_int64 PlayerController::getPlayTime()
{
	if (!player)
		return 0;

	float freq = (float)player->getMixFrequency();

	return (mp_int64)(player->getSampleCounter()/freq);
}

void PlayerController::resetPlayTimeCounter()
{
	if (!player)
		return;

	player->resetSampleCounter();
}

void PlayerController::setPanning(mp_ubyte chn, mp_ubyte pan)
{
	if (!player)
		return;

	panning[chn] = pan;

	if (player && player->isPlaying())
	{
		for (mp_sint32 i = 0; i < TrackerConfig::numPlayerChannels; i++)
			player->setPanning((mp_ubyte)i, panning[i]);
	}
}

void PlayerController::getPosition(mp_sint32& pos, mp_sint32& row)
{
	mp_uint32 index = player->getBeatIndexFromSamplePos(getCurrentSamplePosition());
	player->getPosition(pos, row, index);
}

void PlayerController::getPosition(mp_sint32& order, mp_sint32& row, mp_sint32& ticker)
{
	mp_uint32 index = player->getBeatIndexFromSamplePos(getCurrentSamplePosition());
	player->getPosition(order, row, ticker, index);
}

void PlayerController::setPatternPos(mp_sint32 pos, mp_sint32 row)
{
	player->setPatternPos(pos, row, false, false);
}

void PlayerController::switchPlayMode(PlayModes playMode, bool exactSwitch/* = true*/)
{
	if (!player)
		return;

	switch (playMode)
	{
		case PlayMode_ProTracker2:
			if (exactSwitch)
			{
				player->enable(PlayerSTD::PlayModeOptionPanningE8x, false);
				player->enable(PlayerSTD::PlayModeOptionPanning8xx, false);
				player->enable(PlayerSTD::PlayModeOptionForcePTPitchLimit, true);
			}
			player->setPlayMode(PlayerBase::PlayMode_ProTracker2);
			break;
		case PlayMode_ProTracker3:
			if (exactSwitch)
			{
				player->enable(PlayerSTD::PlayModeOptionPanningE8x, false);
				player->enable(PlayerSTD::PlayModeOptionPanning8xx, false);
				player->enable(PlayerSTD::PlayModeOptionForcePTPitchLimit, true);
			}
			player->setPlayMode(PlayerBase::PlayMode_ProTracker3);
			break;
		case PlayMode_OctaMED4:
			if (exactSwitch)
			{
				player->enable(PlayerSTD::PlayModeOptionPanningE8x, false);
				player->enable(PlayerSTD::PlayModeOptionPanning8xx, false);
				player->enable(PlayerSTD::PlayModeOptionForcePTPitchLimit, false);
			}
			player->setPlayMode(PlayerBase::PlayMode_OctaMED4);
			break;
		case PlayMode_FastTracker2:
			if (exactSwitch)
			{
				player->enable(PlayerSTD::PlayModeOptionPanningE8x, false);
				player->enable(PlayerSTD::PlayModeOptionPanning8xx, true);
				player->enable(PlayerSTD::PlayModeOptionForcePTPitchLimit, false);
			}
			player->setPlayMode(PlayerBase::PlayMode_FastTracker2);
			break;

		default:
			ASSERT(false);
	}

	//stop();
	//continuePlaying();
}

PlayerController::PlayModes PlayerController::getPlayMode()
{
	if (!player)
		return PlayMode_Auto;

	switch (player->getPlayMode())
	{
		case PlayerBase::PlayMode_ProTracker2:
			return PlayMode_ProTracker2;
		case PlayerBase::PlayMode_ProTracker3:
			return PlayMode_ProTracker3;
		case PlayerBase::PlayMode_OctaMED4:
			return PlayMode_OctaMED4;
		case PlayerBase::PlayMode_FastTracker2:
			return PlayMode_FastTracker2;
		default:
			ASSERT(false);
	}

	return PlayMode_Auto;
}

void PlayerController::enablePlayModeOption(PlayModeOptions option, bool b)
{
	switch (option)
	{
		case PlayModeOptionPanning8xx:
			player->enable(PlayerSTD::PlayModeOptionPanning8xx, b);
			break;
		case PlayModeOptionPanningE8x:
			player->enable(PlayerSTD::PlayModeOptionPanningE8x, b);
			break;
		case PlayModeOptionForcePTPitchLimit:
			player->enable(PlayerSTD::PlayModeOptionForcePTPitchLimit, b);
			break;
		default:
			ASSERT(false);
	}
}

bool PlayerController::isPlayModeOptionEnabled(PlayModeOptions option)
{
	if (!player)
		return false;

	switch (option)
	{
		case PlayModeOptionPanning8xx:
			return player->isEnabled(PlayerSTD::PlayModeOptionPanning8xx);
		case PlayModeOptionPanningE8x:
			return player->isEnabled(PlayerSTD::PlayModeOptionPanningE8x);
		case PlayModeOptionForcePTPitchLimit:
			return player->isEnabled(PlayerSTD::PlayModeOptionForcePTPitchLimit);
		default:
			ASSERT(false);
			return false;
	}
}

mp_sint32 PlayerController::getAllNumPlayingChannels()
{
	if (!player)
		return 0;

	return player->mixerNumAllocatedChannels;
}

mp_sint32 PlayerController::getPlayerNumPlayingChannels()
{
	if (!player)
		return 0;

	return player->initialNumChannels;
}

mp_sint32 PlayerController::getCurrentSamplePosition()
{
	if (mixer && mixer->getAudioDriver())
		return mixer->getAudioDriver()->getBufferPos();

	return 0;
}

mp_sint32 PlayerController::getCurrentBeatIndex()
{
	if (player)
		return player->getBeatIndexFromSamplePos(getCurrentSamplePosition());

	return 0;
}

bool PlayerController::isSamplePlaying(const TXMSample& smp, mp_sint32 channel, mp_sint32& pos, mp_sint32& vol, mp_sint32& pan)
{
	if (!player)
		return false;

	ChannelMixer* mixer = player;

	// this rather critical
	// maybe someday this entire decision should go into the
	// player or mixer class itself, so I don't need to access it here
	pp_int32 j = getCurrentBeatIndex();
	pos = mixer->channel[channel].timeRecord[j].smppos;

	// compare sample from sample editor against sample from current mixer channel
	if (pos >= 0 &&
		mixer->channel[channel].timeRecord[j].sample == smp.handle())
	{
		vol = (mixer->channel[channel].timeRecord[j].volPan & 0xFFFF) >> 1;
		pan = (mixer->channel[channel].timeRecord[j].volPan) >> 16;
		return true;
	}

	return false;
}

bool PlayerController::isEnvelopePlaying(const TEnvelope& envelope, mp_sint32 envelopeType, mp_sint32 channel, mp_sint32& pos)
{
	if (!player)
		return false;

	ChannelMixer* mixer = player;

	const PlayerSTD::TPrEnv* env = NULL;

	switch (envelopeType)
	{
		case 0:
			env = &player->chninfo[channel].venv;
			break;
		case 1:
			env = &player->chninfo[channel].penv;
			break;
	}

	pp_int32 j = getCurrentBeatIndex();
	pos = env->timeRecord[j].pos;

	if (env && env->timeRecord[j].envstruc && env->timeRecord[j].envstruc == &envelope)
	{

		if ((env->timeRecord[j].envstruc->num &&
			 !(env->timeRecord[j].envstruc->type & 4) &&
			 pos >= env->timeRecord[j].envstruc->env[env->timeRecord[j].envstruc->num-1][0]) ||
			!(mixer->channel[channel].timeRecord[j].volPan & 0xFFFF))
		{
			pos = -1;
		}

		return true;
	}

	return false;
}

bool PlayerController::isNotePlaying(mp_sint32 ins, mp_sint32 channel, mp_sint32& note, bool& muted)
{
	if (!player)
		return false;

	const PlayerSTD::TModuleChannel* chnInf = &player->chninfo[channel];

	if (player->channel[channel].flags&ChannelMixer::MP_SAMPLE_PLAY)
	{
		if (chnInf->ins == ins && chnInf->keyon && chnInf->note)
		{
			muted = (player->channel[channel].flags & ChannelMixer::MP_SAMPLE_MUTE) != 0;
			note = chnInf->note;
			return true;
		}
	}

	return false;
}

#define FULLMIXER_8BIT_NORMAL_TEMP \
	if (sample) { \
		sd1 = ((mp_sbyte)sample[smppos])<<8; \
		sd2 = ((mp_sbyte)sample[smppos+1])<<8; \
		sd1 =((sd1<<12)+(smpposfrac>>4)*(sd2-sd1))>>12; \
		y = (sd1*vol)>>9; \
	} \
	else { \
		y = 0; \
 	} \
	fetcher.fetchSampleData(y);

#define FULLMIXER_16BIT_NORMAL_TEMP \
	if (sample) { \
		sd1 = ((mp_sword*)(sample))[smppos]; \
		sd2 = ((mp_sword*)(sample))[smppos+1]; \
		sd1 =((sd1<<12)+(smpposfrac>>4)*(sd2-sd1))>>12; \
		y = (sd1*vol)>>9; \
	} \
	else { \
		y = 0; \
 	} \
	fetcher.fetchSampleData(y);

void PlayerController::grabSampleData(mp_uint32 chnIndex, mp_sint32 count, mp_sint32 fMul, SampleDataFetcher& fetcher)
{
	if (!player)
		return;

	if (mixerDataCache && (count * 2 > mixerDataCacheSize))
	{
		delete[] mixerDataCache;
		mixerDataCacheSize = count * 2 * 2;
		mixerDataCache = new mp_sint32[mixerDataCacheSize];
	}

	ChannelMixer* mixer = player;

	ChannelMixer::TMixerChannel* chn = &mixer->channel[chnIndex];

	pp_int32 j = getCurrentBeatIndex();

	if (chn->flags & ChannelMixer::MP_SAMPLE_PLAY)
	{
		// this is critical
		// it might be that the audio thread modifies the data as we are
		// accessing it... So in the worst case we're getting a sample
		// but the channel state data does belong to another sample already
		// in that case we're displaying garbage...
		// BUT it's important that we only access sample data
		// within the range of the current sample we have
		ChannelMixer::TMixerChannel channel;
		channel.sample = chn->timeRecord[j].sample;

		if (channel.sample == NULL)
			goto resort;

		channel.smplen = TXMSample::getSampleSizeInSamples((mp_ubyte*)SamplePool::pcm(channel.sample));
		channel.flags = chn->timeRecord[j].flags;
		channel.smppos = chn->timeRecord[j].smppos % channel.smplen;
		channel.smpposfrac = chn->timeRecord[j].smpposfrac;
		channel.smpadd = chn->timeRecord[j].smpadd;
		channel.loopend = channel.loopendcopy = chn->timeRecord[j].loopend % (channel.smplen+1);
		channel.loopstart = chn->timeRecord[j].loopstart % (channel.smplen+1);
		if (channel.loopstart >= channel.loopend)
			channel.flags &= ~3;
		channel.vol = chn->timeRecord[j].volPan & 0xFFFF;
		channel.pan = chn->timeRecord[j].volPan >> 16;
		channel.fixedtimefrac = chn->timeRecord[j].fixedtimefrac;
		channel.cutoff = ChannelMixer::MP_INVALID_VALUE;
		channel.resonance = ChannelMixer::MP_INVALID_VALUE;
//		channel.index = chnIndex; Uncomment this if you like crackly audio
		// The scopes (which I assume is what this function is for) are currently
		// using channel 33, to avoid interfering with playback

		channel.smpadd = (channel.smpadd*fMul) / (!count ? 1 : count);
		chn = &channel;

		if (mixerDataCache && channel.smpadd <= 65536)
		{
			memset(mixerDataCache, 0, count*2*sizeof(mp_sint32));

			channel.rsmpadd = (mp_sint32)((1.0 / channel.smpadd) * 65536.0);

			// we only need the left channel as no panning is involved
			channel.finalvoll = (channel.vol*128*256)<<6;
			channel.finalvolr = 0;
			channel.rampFromVolStepL = channel.rampFromVolStepR = 0;

			player->getCurrentResampler()->addChannel(chn, mixerDataCache, count, count);

			for (mp_sint32 i = 0; i < count; i++)
				fetcher.fetchSampleData(mixerDataCache[i*2]);
		}
		else
		{
			pp_int32 vol = chn->vol;
			mp_sint32 y;
			FULLMIXER_TEMPLATE(FULLMIXER_8BIT_NORMAL_TEMP, FULLMIXER_16BIT_NORMAL_TEMP, 16, 0);
		}
	}
	else
	{
resort:
		for (mp_sint32 i = 0; i < count; i++)
			fetcher.fetchSampleData(0);
	}
}

bool PlayerController::hasSampleData(mp_uint32 chnIndex)
{
	if (!player)
		return false;

	ChannelMixer* mixer = player;

	ChannelMixer::TMixerChannel* chn = &mixer->channel[chnIndex];

	pp_int32 j = getCurrentBeatIndex();

	return ((chn->timeRecord[j].flags & ChannelMixer::MP_SAMPLE_PLAY) && (chn->timeRecord[j].volPan & 0xFFFF));
}
