/*
 *  tracker/PlayerLogic.cpp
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
 *  RecorderLogic.cpp
 *  MilkyTracker
 *
 *  Created by Peter Barth on 09.04.08.
 *
 */

#include "RecorderLogic.h"
#include "Tracker.h"
#include "TrackerConfig.h"
#include "PlayerController.h"
#include "PlayerLogic.h"
#include "PatternEditorControl.h"
#include "RecPosProvider.h"
#include "MEDPageState.h"
#include "ModuleEditor.h"

#include "Screen.h"

void RecorderLogic::reset()
{
	memset(keys, 0, sizeof(TKeyInfo) * TrackerConfig::MAXNOTES);

	for (pp_int32 i = 0; i < TrackerConfig::MAXNOTES; i++)
		keys[i].channel = -1;
}

RecorderLogic::RecorderLogic(Tracker& tracker) :
	tracker(tracker),
	recordMode(false), recordKeyOff(true), recordNoteDelay(false), roundToClosestRow(false)
{
	keys = new TKeyInfo[TrackerConfig::MAXNOTES];
	
	reset();
	
	keyVolume = -1;
}

RecorderLogic::~RecorderLogic()
{
	delete[] keys;
}

void RecorderLogic::sendNoteDownToPatternEditor(PPEvent* event, pp_int32 note, PatternEditorControl* patternEditorControl,
                                               const MEDInputMap::Entry *binding,int source,int alt)
{
	PlayerController* playerController = tracker.playerController;
	PatternEditor* patternEditor = patternEditorControl->getPatternEditor();

	pp_int32 i;
		
	patternEditorControl->roundRobin();
	
	if (note >= 1 && note != PatternTools::getNoteOffNote() /* Key Off */)
	{
		
		// get current channel from pattern editor (= channel to play)
		pp_int32 chn = patternEditorControl->getCurrentChannel();	
		
		// if this is a valid note
		pp_int32 ins = tracker.getInstrumentToPlay(note, playerController);
		
		if (ins < 0)
		{
			if (event)
				event->cancel();
			return;
		}

		bool record = (tracker.editMode == EditModeMilkyTracker ? tracker.screen->hasFocus(patternEditorControl) : recordMode);
		bool releasePlay = false;
		bool isLiveRecording = playerController->isPlaying() && 
							!playerController->isPlayingRowOnly() &&
							record && 
							tracker.shouldFollowSong();
		// separated out releaseplay filtering from the currently in use isLiveRecording to break as few things as possible while filtering note key repeats from the OS
		// 
		// Key repeat suppression is enabled when we are looking at a note column (wider suppression than previously done with isLiveRecording)
		releasePlay = patternEditorControl->getCursorPosInner() == 0;

		const auto generation=playerController->auditionGeneration();
		AuditionChannels::Held held;
		if (releasePlay)
		{
			// Somewhere editing of text in an edit field takes place,
			// in that case we don't want to be playing anything
			if (tracker.isActiveEditing())
				return;
			
			// take a look if this key is already pressed
			bool isPressed = false;
			for (i = 0; i < TrackerConfig::MAXNOTES; i++)
			{
				// A transport restart has already silenced the old notes. Keep
				// other tabs' held voices intact when reusing this player.
				if (keys[i].playerController==playerController && keys[i].generation!=generation) {
					keys[i].note=0;
					keys[i].channel=-1;
				}
				if (keys[i].note && keys[i].playerController==playerController &&
					unsigned(keys[i].channel)<held.size())
					held[keys[i].channel]=true;
				if (keys[i].note == note && keys[i].source == source)
				{
					isPressed = true;
					break;
				}
			}
			// this key is already pressed, we won't play that note again
			if (isPressed)
			{
				// If we're recording, this event should not be routed anywhere else
				// it terminates HERE! (event shall not be routed to the pattern editor)
				if (!playerController->isPlayingRowOnly() && record && event)
					event->cancel();
				return;
			}
			
			// if we're not recording, cycle through the channels
			// use jam-channels for playing if requested, 
			// use jam channels when recording/demoing notes under playback when not following song. 
			if (!(playerController->isPlaying() && record) || !tracker.shouldFollowSong())
			{
				chn = playerController->getNextPlayingChannel(chn,held);
			}
		}
		else
		{
			// The cursor in the pattern editor must be located in the note column, 
			// if not abort
			if (patternEditorControl->getCursorPosInner() != 0)
			{
				//event->cancel();
				return;
			}
			else
			{
				pp_int32 newIns = patternEditor->getCurrentActiveInstrument();
				if (newIns >= 0)
					ins = newIns;
			}
		}

		RecPosProvider recPosProvider(*playerController, roundToClosestRow && !recordNoteDelay);
		RecPosProvider::Position cursor={-1,-1,0,false};
		if (isLiveRecording)
		{
			cursor=recPosProvider.position();
			chn=playerController->getNextRecordingChannel(chn,recPosProvider.tracks(cursor.order),held);
		}
		const auto pos=cursor.order,row=cursor.row;

		if (chn != -1)
		{

			// apply roundrobin if any
			PatternEditorControl::RoundRobin *rr = patternEditorControl->getRoundRobin();
			int currentIns = ins;
			ins = rr->ins_size > 0 ? (rr->ins_start + rr->ins_index) : ins;

			if (binding && binding->keep[1]!=63) {
				ins=binding->merge(1,ins)&63;
				if (!ins || ins>tracker.getModuleEditor()->getNumInstruments()) return;
			}
			// Different input keys may map to the same pitch. Replace the
			// owner of this voice before considering a free slot, otherwise
			// a delayed release can stop a newer note on the same channel.
			TKeyInfo *voice = nullptr;
			for (i = 0; i < TrackerConfig::MAXNOTES; i++)
			{
				if (keys[i].channel == chn && keys[i].playerController == playerController)
				{
					voice = &keys[i];
					break;
				}
				if (!voice && !keys[i].note) voice = &keys[i];
			}
			if (!voice) return;
			*voice = {note, ins, source, chn, pos, row, playerController, generation};

			// play it
			tracker.playerLogic->playNote(*playerController, (mp_ubyte)chn, note, 
										  ins, keyVolume);

			
			// if we're recording send the note to the pattern editor
			if (isLiveRecording)
			{
				tracker.setChanged();
				// update cursor to song position in case we're blocking refresh timer
				tracker.updateSongPosition(pos, row, true);
				pp_int32 posInner = patternEditorControl->getCursorPosInner();
				patternEditorControl->setChannel(chn, posInner);
				patternEditorControl->setRow(row);
				if (recPosProvider.writeNote(cursor,chn,note,ins,keyVolume,binding,recordNoteDelay) && alt>=0)
					tracker.medState().program.apply(*recPosProvider.patternAt(pos),alt,chn,row,recPosProvider.tracks(pos));
				tracker.screen->paintControl(patternEditorControl);
				
				// update cursor to song position in case we're blocking refresh timer
				//updateSongPosition(-1, -1, true);
				
				if (event)
					event->cancel();
			}
			else if (record && alt>=0 && !playerController->isPlaying() &&
			         tracker.medState().writeModifiedNote(*patternEditor,patternEditor->getNumChannels(),note,ins,alt))
				patternEditorControl->advanceRow(true);
			patternEditor->setCurrentInstrument(currentIns); // undo rr if any
		}
		else if (event)
		{
			event->cancel();
		}
		
	}
}

void RecorderLogic::sendNoteUpToPatternEditor(PPEvent* event, pp_int32 note, PatternEditorControl* patternEditorControl,
                                             int source)
{
	// if this is a valid note look if we're playing something and release note by sending key-off
	if (note >= 1 && note < PatternTools::getNoteOffNote())
	{	
		bool record = (tracker.editMode == EditModeMilkyTracker ? tracker.screen->hasFocus(patternEditorControl) : recordMode);	

		for (mp_sint32 i = 0; i < TrackerConfig::MAXNOTES; i++)
		{
			// found a playing channel
			if (keys[i].note == note && keys[i].source == source)
			{
				PlayerController* playerController = tracker.playerController;
				if (keys[i].playerController)
					playerController = keys[i].playerController;
				// Releasing a key held across a restart must neither silence the
				// new take nor replace its first row with a key-off.
				if (keys[i].generation!=playerController->auditionGeneration()) {
					keys[i].note=0;
					keys[i].channel=-1;
					continue;
				}
			
				bool isLiveRecording = playerController->isPlaying() && 
									   !playerController->isPlayingRowOnly() &&
									   record && 
									   tracker.shouldFollowSong();
							   				
				tracker.playerLogic->playNote(*playerController, (mp_ubyte)keys[i].channel,
				                              PatternTools::getNoteOffNote(), keys[i].ins);

				// Previews held across the start of recording have no recorded row.
				if (isLiveRecording && recordKeyOff && keys[i].row>=0 &&
				    playerController==tracker.playerController)
				{
					RecPosProvider take(*playerController,roundToClosestRow && !recordNoteDelay);
					const auto release=take.position();
					if (take.writeRelease(release,keys[i].channel,keys[i].pos,keys[i].row,recordNoteDelay)) {
						tracker.setChanged();
						tracker.updateSongPosition(release.order,release.row,true);
						patternEditorControl->setRow(release.row);
						tracker.screen->paintControl(patternEditorControl);
					}
				}

				keys[i].note = 0;
				keys[i].channel = -1;
			}
		}
		
	}
}

void RecorderLogic::init()
{
	tracker.playerController->initRecording();
}

void RecorderLogic::initToggleEdit()
{
	if (recordMode && (tracker.playerController->isPlaying()))
		tracker.playerController->initRecording();							
}
