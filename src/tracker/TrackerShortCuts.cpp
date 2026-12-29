/*
 *  tracker/TrackerShortCuts.cpp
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
 *  TrackerShortCuts.cpp
 *  MilkyTracker
 *
 *  Created by Peter Barth on Thu May 19 2005.
 *
 */

#include "Tracker.h"
#include "ControlIDs.h"
#include "Screen.h"
#include "Event.h"
#include "PlayerController.h"
#include "PlayerLogic.h"
#include "RecorderLogic.h"

#include "Container.h"
#include "ListBox.h"
#include "PatternEditorControl.h"

#include "ModuleEditor.h"
#include "MEDMappedCell.h"
#include "MEDShortcuts.h"
#include "PPUIMEDKeys.h"
#include "MEDNavigation.h"
#include "PatternTools.h"
#include "TrackerConfig.h"

#include "InputControlListener.h"
#include "SectionInstruments.h"
#include "SectionTranspose.h"
#include "SectionDiskMenu.h"
#include "ScopesControl.h"
#include "TrackerSettingsDatabase.h"

void Tracker::sendNoteDown(mp_sint32 note, pp_int32 volume/* = -1*/)
{
	if (volume != -1 && volume > 255)
		volume = 255;

	// Volume here is between 0 to 255, but don't forget to make the volume FT2 compatible (0..64)
	inputControlListener->sendNote(note | InputControlListener::KEY_PRESS,
								   volume == -1 ? -1 : (signed)PatternTools::normalizeVol(volume));
}

void Tracker::sendNoteUp(mp_sint32 note)
{
	// bit 16 indicates key release
	inputControlListener->sendNote(note | InputControlListener::KEY_RELEASE);
}

void Tracker::sendMidiKey(int key,int volume)
{
	if (!moduleEditor || key<0 || key>=MEDInputMap::Keys) return;
	int pitch=key-11;
	const int source=MEDChordEntry::MidiBase+key;
	if (volume ? pressMappedKey(source,key,pitch,volume) : releaseMappedKey(source)) return;
	if (pitch<1 || pitch>ModuleEditor::MAX_NOTE) return;
	// The ordinary PPUI note path generates a keyboard event. It has already
	// passed through the map using its original MIDI key number.
	forwardingMidi=true;
	if (volume) sendNoteDown(pitch-1,volume);
	else sendNoteUp(pitch-1);
	forwardingMidi=false;
}

bool Tracker::releaseMappedKey(int source)
{
	auto &held=mapHeld[source];
	if (!held) return false;
	auto *control=getPatternEditorControl();
	if (held!=255) recorderLogic->sendNoteUpToPatternEditor(nullptr,held,control,source);
	held=0;
	const int next=chordTrack(source,false);
	if (next>=0 && mapChord && control && control->isVisible() &&
	    !screen->getModalControl() && !editingMEDField() && !playerController->isPlaying() &&
	    (editMode==EditModeMilkyTracker ? screen->hasFocus(control) : recorderLogic->getRecordMode())) {
		control->setChannel(next,0);
		control->advanceRow(true,false);
		screen->paintControl(control);
	}
	return true;
}

bool Tracker::pressMappedKey(int source,int key,int pitch,int volume)
{
	using Map=MEDInputMap;
	auto *control=getPatternEditorControl();
	auto &held=mapHeld[source];
	if (held) return true;
	const auto &map=moduleEditor->inputMap;
	if (!control || screen->getModalControl() || isActiveEditing()) return false;
	auto *binding=map.lookup(key);
	const bool recording=editMode==EditModeMilkyTracker ? screen->hasFocus(control) : recorderLogic->getRecordMode();
	const bool write=recording && !playerController->isPlaying();
	// CHORD is an entry mode. Unmapped notes use ordinary pitch and undo,
	// leaving playback, effect columns and other editors to their own handlers.
	if (!binding && !(mapChord && write && control->isVisible() &&
	                  control->getCursorPosInner()==0 && pitch>0 && pitch<=ModuleEditor::MAX_NOTE)) return false;
	// Transport keys remain available in the sample and instrument editors.
	// Keep pattern edits local to the visible grid.
	if (!control->isVisible() && binding && (binding->function==Map::Note || binding->function>Map::Stop)) return false;
	auto &edit=*moduleEditor->getPatternEditor();
	auto pos=edit.getCursor();
	const int tracks=edit.getNumChannels(),rows=edit.getNumRows();
	if (!tracks || !rows) return false;
	const auto &h=moduleEditor->getModule()->header;
	held=255;
	const auto function=binding ? binding->function : Map::Note;
	if (function!=Map::Note) mapEntry.cancel();
	switch (function) {
	case Map::PlaySong: playerLogic->playSong(0,0); break;
	case Map::PlayBlock: eventKeyDownBinding_PlayPattern(); break;
	case Map::ContinueSong: playerLogic->playSong(pos.row); break;
	case Map::ContinueBlock: playerLogic->playPosition(); break;
	case Map::Stop: eventKeyDownBinding_Stop(); break;
	case Map::Up: control->setRow(pos.row-1); break;
	case Map::Down: control->setRow(pos.row+1); break;
	case Map::Left: case Map::Right: {
		if (medLayout && editMode==EditModeOctaMED4 &&
		    medAction(function==Map::Left ? TrackerActions::FieldLeft : TrackerActions::FieldRight)) break;
		int i=pos.channel*8+pos.inner+(binding->function==Map::Left ? -1 : 1);
		if (i>=0 && i<tracks*8) control->setChannel(i/8,i%8);
		break;
	}
	case Map::PreviousTrack: control->setChannel(pos.channel-1,0); break;
	case Map::NextTrack: control->setChannel(pos.channel+1,0); break;
	case Map::PreviousBlock: eventKeyDownBinding_PreviousPattern(); break;
	case Map::NextBlock: eventKeyDownBinding_NextPattern(); break;
	case Map::Edit:
		if (editMode==EditModeMilkyTracker) eventKeyDownBinding_Edit();
		else eventKeyDownBinding_ToggleFT2Edit();
		break;
	case Map::Space:
		if (control->getRowInsertAdd()) {
			mapSpacing=control->getRowInsertAdd();
			control->setRowInsertAdd(0);
		} else control->setRowInsertAdd(mapSpacing);
		updatePatternAddAndOctave();
		break;
	case Map::Erase: case Map::Hold:
		if (write && edit.editPattern([&](TXMPattern &p) {
			int ins=binding->function==Map::Hold ? moduleEditor->getCurrentInstrumentIndex()+1 : 0;
			return MEDMappedCell::clearNote(p,pos.channel,pos.row,ins);
		})) control->advanceRow(true,false);
		break;
	case Map::PreviousInstrument: selectPreviousInstrument(); break;
	case Map::NextInstrument: selectNextInstrument(); break;
	case Map::Chord: setChordMode(!mapChord); break;
	case Map::FirstRow: control->setRow(0); break;
	case Map::LastRow: control->setRow(rows-1); break;
	case Map::Note: {
		int note=binding ? MEDMappedCell::pitch(h,*binding,key,pitch) : pitch;
		if (note) {
			held=note;
			if (volume>=0) recorderLogic->setKeyVolume(PatternTools::normalizeVol(volume));
			recorderLogic->sendNoteDownToPatternEditor(nullptr,note,control,binding,source);
			if (volume>=0) recorderLogic->setKeyVolume(-1);
		}
		if (write && (binding ? edit.editPattern([&](TXMPattern &p) {
			return MEDMappedCell::write(h,p,pos.channel,pos.row,*binding,note,edit.getCurrentActiveInstrument());
		}) : edit.writeNote(note,true))) {
			if (mapChord) control->setChannel(chordTrack(source,true),0);
			else control->advanceRow(true,false);
		}
		break;
	}
	}
	if (control->isVisible()) screen->paintControl(control);
	return true;
}

void Tracker::processShortcuts(PPEvent* event)
{
	// Deliver held notes even when focus has moved to an editable field.
	const bool physical=moduleEditor && !forwardingMidi && event->getDataSize()>=4 &&
	                    (event->getID()==eKeyDown || event->getID()==eKeyUp);
	const unsigned scan=physical ? static_cast<const pp_uint16 *>(event->getDataPtr())[1] : 256;
	if (physical && scan==SC_RALT) medRightAlt=event->getID()==eKeyDown;
	if (medMarkHeld && !forwardingMidi && event->getID()==eKeyUp && event->getDataSize()>=2 &&
	    *static_cast<const pp_uint16 *>(event->getDataPtr())==VK_TAB) medMarkHeld=false;
	if (medCommandHeld!=0x7f && !forwardingMidi && event->getID()==eKeyUp && event->getDataSize()>=2) {
		const auto key=*static_cast<const pp_uint16 *>(event->getDataPtr());
		if (key==VK_CONTROL || medTypingKey(key,scan)==medCommandHeld) medCommandHeld=0x7f;
	}
	if (scan<256 && event->getID()==eKeyUp && releaseMappedKey(scan)) {
		event->cancel();
		return;
	}
	if (screen->getModalControl() && screen->getModalControl()->getID()==MESSAGEBOX_MEDFILES) return;
	if (screen->getModalControl() && (screen->getModalControl()->getID()==MESSAGEBOX_MEDBLOCK ||
	    screen->getModalControl()->getID()==MESSAGEBOX_MEDSCORE ||
	    screen->getModalControl()->getID()==MESSAGEBOX_MEDLIBRARY)) {
		if (forwardingMidi) event->cancel();
		return;
	}
	if (!medLayout && physical && medOptions.ptKeys && !screen->getModalControl() &&
	    getPatternEditorControl()->isVisible() && !isActiveEditing() && !sectionDiskMenu->fileBrowserHasFocus()) {
		TrackerActions::Action action=TrackerActions::None;
		const auto key=*static_cast<const pp_uint16 *>(event->getDataPtr());
		if (ptKeys.handle(key,scan,getKeyModifier(),event->getID()==eKeyUp,playerController->isPlaying(),action)) {
			if (action!=TrackerActions::None) medAction(action);
			event->cancel();
			return;
		}
	}
	if (!screen->getModalControl() && handleMEDPanelInput(event)) {
		event->cancel();
		return;
	}
	const bool instrument=screen->getModalControl() && screen->getModalControl()->getID()==MESSAGEBOX_MEDINSTRUMENT;
	if (instrument && forwardingMidi) {
		event->cancel();
		return;
	}
	if (instrument || editingMEDField()) {
		// SDL can send the shortcut's printable character after the key
		// has already put the caret in the field. Ignore it until key-up.
		if (!forwardingMidi && medCommandHeld!=0x7f && event->getDataSize() &&
		    (event->getID()==eKeyChar || event->getID()==eKeyDown)) {
			const auto key=event->getDataSize()==1 ? *static_cast<const pp_uint8 *>(event->getDataPtr())
				: *static_cast<const pp_uint16 *>(event->getDataPtr());
			if (medTypingKey(key>='a' && key<='z' ? key-'a'+'A' : key,scan)==medCommandHeld)
				event->cancel();
		}
		return;
	}
	// Resolve programmed cells before an input map or CHRD can play
	// the same physical number key. Text and data fields retain digits.
	if (physical && event->getID()==eKeyDown && editMode==EditModeOctaMED4 && !screen->getModalControl()) {
		const auto key=*static_cast<const pp_uint16 *>(event->getDataPtr());
		if (key==VK_CAPITAL || scan==SC_CAPSLOCK) {
			event->cancel();
			return;
		}
		auto *grid=getPatternEditorControl();
		if (!medLayout && standardKeys.alpha && !getKeyModifier() && !isActiveEditing()) {
			const auto selection=medAlphaKey(key,scan);
			if (selection!=TrackerActions::None && medAction(selection)) {
				event->cancel();
				return;
			}
		}
		const auto number=medTypingKey(key,scan);
		if (scan<256 && getKeyModifier()==KeyModifierALT && grid->isVisible() &&
		    !grid->getCursorPosInner() && !isActiveEditing() && !sectionDiskMenu->fileBrowserHasFocus()) {
			const auto action=TrackerActions::MEDKeys::lookup(number,medRightAlt?32:16,medLayout);
			if (action>=TrackerActions::LeftAltNote && action<=TrackerActions::LastAltNote) {
				const int pitch=grid->ScanCodeToNote(scan);
				if (!mapHeld[scan] && pitch>0 && pitch<PatternTools::getNoteOffNote()) {
					mapHeld[scan]=pitch;
					recorderLogic->sendNoteDownToPatternEditor(nullptr,pitch,grid,nullptr,scan,
						action>=TrackerActions::RightAltNote ? 11 : 10);
				}
				event->cancel();
				return;
			}
		}
		if (number>=1 && number<=10 && grid->isVisible() && !grid->getCursorPosInner() &&
		    !isActiveEditing() && !sectionDiskMenu->fileBrowserHasFocus()) {
			const auto action=TrackerActions::MEDKeys::lookup(number,medQualifier(*event,getKeyModifier()),medLayout);
			if (action!=TrackerActions::None && medAction(action)) {
				event->cancel();
				return;
			}
		}
	}
	if (scan<256 && event->getID()==eKeyDown &&
	    (mapHeld[scan] || ((moduleEditor->inputMap.active || mapChord) && !::getKeyModifier()))) {
		const int pitch=getPatternEditorControl()->ScanCodeToNote(scan);
		if ((mapHeld[scan] || (pitch>0 && pitch<PatternTools::getNoteOffNote())) &&
		    pressMappedKey(scan,MEDMappedCell::keyboardKey(moduleEditor->getModule()->header,pitch),pitch,-1)) {
			event->cancel();
			return;
		}
	}
	if (processMessageBoxShortcuts(event))
		return;

	switch (editMode)
	{
		case EditModeMilkyTracker:
			processShortcutsMilkyTracker(event);
			break;

		case EditModeOctaMED4:
			if (processMEDShortcut(event))
			{
				event->cancel();
				break;
			}
			// Retain the grid and text editing bindings for unassigned keys.
			// fall through
		case EditModeFastTracker:
			processShortcutsFastTracker(event);
			break;
			
		default:
			ASSERT(false);
	}
}

void Tracker::processShortcutsMilkyTracker(PPEvent* event)
{
	if (event->getID() == eKeyDown)
	{
		pp_uint16 keyCode = *((pp_uint16*)event->getDataPtr());
		pp_uint16 scanCode = *(((pp_uint16 *)event->getDataPtr()) + 1);
		bool isEditing = screen->getFocusedControl() == static_cast<PPControl*>(getPatternEditorControl());

		if (::getKeyModifier() == (KeyModifierALT))
		{

			switch (scanCode)
			{
				// insert/delete  new order using  + / -
				case SC_TICK:
				{
					moduleEditor->insertNewOrderPosition(listBoxOrderList->getSelectedIndex());
					updateOrderlist();
					event->cancel();
					break;
				}

				case SC_SS:
				{
					moduleEditor->deleteOrderPosition(listBoxOrderList->getSelectedIndex());
					updateOrderlist();
					event->cancel();
					break;
				}
			}
		}

		switch (keyCode)
		{
			case VK_F1:
			case VK_F2:
			case VK_F3:
			case VK_F4:
			case VK_F5:
			case VK_F6:
			case VK_F7:
			case VK_F8:
			case VK_F9:
			case VK_F10:
			case VK_F11:
			case VK_F12:
			{
				if (::getKeyModifier())
					goto processBindings;
					
				if (static_cast<PPControl*>(getPatternEditorControl()) != screen->getFocusedControl())
				{
					getPatternEditorControl()->dispatchEvent(event);
				}
				break;
			}
			case VK_TAB:{
				backtraceInstrument( ::getKeyModifier() == (KeyModifierCTRL) ? -1 : +1, false);
				break;
			}

			default:
			{
processBindings:
				pp_int32 keyModifier = ::getKeyModifier(); 
				bool res = executeBinding(eventKeyDownBindings, keyCode);
				if (res && !isActiveEditing())
					event->cancel();
					
				if (res || keyModifier)
					break;
			
				PatternEditorControl* patternEditorControl = getPatternEditorControl();

				// translate key to note
				pp_int32 note = patternEditorControl->ScanCodeToNote(scanCode);

				recorderLogic->sendNoteDownToPatternEditor(event, note, patternEditorControl);	
				break;
			}

			case VK_UP:
			case VK_DOWN:
			case VK_LEFT:
			case VK_RIGHT:
			case VK_HOME:
			case VK_END:
			case VK_PRIOR:
			case VK_NEXT: {

				if (!::getKeyModifier() ||
					::getKeyModifier() == KeyModifierALT ||
					::getKeyModifier() == (KeyModifierSHIFT | KeyModifierALT))
				{
					if (::getKeyModifier() == (KeyModifierALT))
					{
						switch (keyCode)
						{
							// Select nex/prev pattern in orderlist using Ctrl+Left/Right
							case VK_UP:
							{
								selectPreviousOrder();
								event->cancel();
								break;
							}
							case VK_DOWN:
							{
								selectNextOrder();
								event->cancel();
								break;
							}

							// Select pattern using Ctrl+SHIFT+Left/Right
							case VK_LEFT:
								moduleEditor->decreaseOrderPosition(listBoxOrderList->getSelectedIndex());
								updateOrderlist();
								event->cancel();
								break;

							case VK_RIGHT:
								moduleEditor->increaseOrderPosition(listBoxOrderList->getSelectedIndex());
								updateOrderlist();
								event->cancel();
								break;
						}
					}
					if (!::getKeyModifier() )
					{
						switch (keyCode)
						{
							// Stop following song if user wants to navigate current pattern 
							case VK_UP:
							case VK_DOWN:
								setFollowSong(false);
								break;

						}
					}
					if (isEditing){
						getPatternEditorControl()->dispatchEvent(event);
						event->cancel();
					}
				}
				else if (::getKeyModifier() == KeyModifierCTRL)
				{
					switch (keyCode)
					{

						// Select instrument using Ctrl+Up/Down when listbox unfocused
						case VK_UP:
						case VK_DOWN:
						case VK_NEXT:
						case VK_PRIOR:
							screen->setFocus(listBoxInstruments);
							listBoxInstruments->dispatchEvent(event);
							event->cancel();

							bool editing = screen->getFocusedControl() == static_cast<PPControl*>(getPatternEditorControl());
							if (editing && editMode == EditModeMilkyTracker ){
								patternEditorControl->updateUnderCursor( 0, keyCode == VK_UP || keyCode == VK_NEXT ? 1 : -1);
							}
							return;
							break;
					}
				}
				else if (::getKeyModifier() == (KeyModifierSHIFT | KeyModifierCTRL))
				{
					switch (keyCode)
					{
						// Select sample using CTRL+Shift+Up/Down
						case VK_UP:
						case VK_DOWN:
						case VK_NEXT:
						case VK_PRIOR:
							screen->setFocus(listBoxSamples);
							listBoxSamples->dispatchEvent(event);
							event->cancel();
							break;

					}
				}
			}

		}
		if (::getKeyModifier() == (KeyModifierSHIFT) && !screen->hasFocusModal() ){
			doASCIISTEP16(keyCode, ::getKeyModifier() == (KeyModifierCTRL) );
		}
		
	}
	else if (event->getID() == eKeyUp)
	{
		pp_uint16 keyCode = *((pp_uint16*)event->getDataPtr()); 
		pp_uint16 scanCode = *(((pp_uint16*)event->getDataPtr())+1);
		
		switch (keyCode)
		{
			case VK_SPACE:
			{
				playerLogic->finishTraceAndRowPlay();
				break;
			}
				
			default:
			{
				PatternEditorControl* patternEditorControl = getPatternEditorControl();
				
				pp_int32 note = patternEditorControl->ScanCodeToNote(scanCode);				
			
				recorderLogic->sendNoteUpToPatternEditor(event, note, patternEditorControl);	
			}
		}
	}
}

void Tracker::selectNextOrder(bool wrap/* = false*/)
{
	if (wrap && listBoxOrderList->isLastEntry())
	{
		setOrderListIndex(0);
		return;
	}

	pp_uint16 vk[3] = {VK_DOWN, 0, 0};
	PPEvent e(eKeyDown, &vk, sizeof(vk));
	listBoxOrderList->dispatchEvent(&e);
}

void Tracker::selectPreviousOrder(bool wrap/* = false*/)
{
	if (wrap && listBoxOrderList->isFirstEntry())
	{
		setOrderListIndex(listBoxOrderList->getNumItems()-1);
		return;
	}

	pp_uint16 vk[3] = {VK_UP, 0, 0};
	PPEvent e(eKeyDown, &vk, sizeof(vk));
	listBoxOrderList->dispatchEvent(&e);
}

void Tracker::selectNextInstrument()
{
	pp_uint16 vk[3] = {VK_DOWN, 0, 0};
	PPEvent e(eKeyDown, &vk, sizeof(vk));
	listBoxInstruments->dispatchEvent(&e);
}

void Tracker::selectPreviousInstrument()
{
	pp_uint16 vk[3] = {VK_UP, 0, 0};
	PPEvent e(eKeyDown, &vk, sizeof(vk));
	listBoxInstruments->dispatchEvent(&e);
}

///////////////////////////////////////////////////////////////////////////////
// The Fasttracker II compatibility mode is really just a big hack, because
// MilkyTracker uses focus handling on most editable controls while FT2 doesn't
// ----------------------------------------------------------------------------
// 1. a defined set of keys always are always routed to to the pattern editor
// 2. If record mode is ON all keyboard events are also routed to pattern editor 
//    (no matter if it can handle them or not)
// 3. Keys are not routed into any other control except for editing
///////////////////////////////////////////////////////////////////////////////
void Tracker::processShortcutsFastTracker(PPEvent* event)
{
	if (isActiveEditing())
		return;

	/*if (screen->getFocusedControl() != static_cast<PPControl*>(getPatternEditorControl()))
	{
		screen->setFocus(getPatternEditorControl());
		screen->paintControl(getPatternEditorControl());
	}*/

	if (event->getID() == eKeyDown)
	{
		pp_uint16 keyCode = *((pp_uint16*)event->getDataPtr());
		pp_uint16 scanCode = *(((pp_uint16*)event->getDataPtr())+1);
	
		switch (scanCode)
		{
			case SC_WTF:
				if (!::getKeyModifier() || ::getKeyModifier() == KeyModifierSHIFT)
				{
					getPatternEditorControl()->dispatchEvent(event);
					event->cancel();
					keyCode = 0;
				}
				break;

			// Place cursor in channel
			case SC_Q:
			case SC_W:
			case SC_E:
			case SC_R:
			case SC_T:
			case SC_Z:
			case SC_U:
			case SC_I:
			case SC_A:
			case SC_S:
			case SC_D:
			case SC_F:
			case SC_G:
			case SC_H:
			case SC_J:
			case SC_K:
				if (screen->getModalControl())
					break;
				
				if (::getKeyModifier() == KeyModifierALT)
				{
					getPatternEditorControl()->dispatchEvent(event);
					event->cancel();
					keyCode = 0;
				}
				break;

			// Increment/decrement instrument
			case SC_SS:
			case SC_TICK:
				if (screen->getModalControl())
					break;

				if (::getKeyModifier() == KeyModifierCTRL ||
					::getKeyModifier() == (KeyModifierSHIFT|KeyModifierCTRL))
				{
					getPatternEditorControl()->dispatchEvent(event);
					event->cancel();
					keyCode = 0;
				}
				break;
		}
	
		switch (keyCode)
		{
			case VK_SPACE:
			{
				if (screen->getModalControl())
					break;
					
				if (::getKeyModifier())
					goto processOthers;
			
				if (playerController->isPlaying() || playerController->isPlayingPattern())
				{
					playerLogic->stopSong();
					event->cancel();
					break;
				}
				
				playerLogic->stopSong();

				eventKeyDownBinding_ToggleFT2Edit();

				event->cancel();
				break;
			}

			// Those are the key combinations which are always routed to pattern editor control as long
			// as we're in Fasttracker editing mode
			case VK_ALT:
			case VK_SHIFT:
			case VK_CONTROL:
				if (screen->getModalControl())
					break;

				getPatternEditorControl()->dispatchEvent(event);
				event->cancel();
				break;
			
			// Transpose (regardless of modifers)
			case VK_F1:
			case VK_F2:
			case VK_F7:
			case VK_F8:
			case VK_F9:
			case VK_F10:
			case VK_F11:
			case VK_F12:
				processShortcutsMilkyTracker(event);
				break;

			// Cut copy paste
			case VK_F3:
			case VK_F4:
			case VK_F5:
			case VK_F6:
				// Global meaning here
				if (::getKeyModifier())
				{
					getPatternEditorControl()->dispatchEvent(event);
					event->cancel();
					break;
				}
				processShortcutsMilkyTracker(event);
				break;
				
			// Some special keys always going to the pattern editor (like undo, redo, mute etc.)
			case 'A':
			case 'C':
			case 'V':
			case 'X':
			case 'Z':
			case 'Y':
				if (screen->getModalControl())
				{
					// those seem to be piano keys, they're used in some
					// modal dialogs for instrument preview playback
					if (!::getKeyModifier())
						goto processOthers;
						
					break;
				}
				
				if (::getKeyModifier() == (KeyModifierCTRL|KeyModifierALT))
				{
					getPatternEditorControl()->dispatchEvent(event);
					event->cancel();
				}
				else goto processOthers;
				break;

			case 'I':
				if (screen->getModalControl())
					break;
				
				if (::getKeyModifier() == KeyModifierSHIFT)
				{
					getPatternEditorControl()->dispatchEvent(event);
					event->cancel();
				}
				else goto processOthers;
				break;

			case 'M':
				if (screen->getModalControl())
					break;
				
				if (::getKeyModifier() == KeyModifierSHIFT ||
					::getKeyModifier() == (KeyModifierSHIFT|KeyModifierCTRL))
				{
					getPatternEditorControl()->dispatchEvent(event);
					event->cancel();
				}
				else goto processOthers;
				break;

			case VK_UP:
			case VK_DOWN:
			case VK_LEFT:
			case VK_RIGHT:
			case VK_HOME:
			case VK_END:
			case VK_PRIOR:
			case VK_NEXT:
				if (screen->getModalControl())
					break;

				if (!::getKeyModifier() ||
					::getKeyModifier() == KeyModifierALT ||
					::getKeyModifier() == (KeyModifierSHIFT|KeyModifierALT))
				{
					getPatternEditorControl()->dispatchEvent(event);
					event->cancel();
				}
				else if (::getKeyModifier() == KeyModifierSHIFT)
				{
					switch (keyCode)
					{
						// Select instrument using Shift+Up/Down
						case VK_UP:
						case VK_DOWN:
						case VK_NEXT:
						case VK_PRIOR:
							listBoxInstruments->dispatchEvent(event);
							event->cancel();
							break;
						
						// Select new order using Shift+Left/Right
						case VK_LEFT:
						{
							selectPreviousOrder();
							event->cancel();
							break;
						}
						case VK_RIGHT:
						{
							selectNextOrder();
							event->cancel();
							break;
						}
					}
				}
				else if (::getKeyModifier() == (KeyModifierSHIFT|KeyModifierCTRL))
				{
					switch (keyCode)
					{
						// Select sample using Shift+Alt+Up/Down
						case VK_UP:
						case VK_DOWN:
						case VK_NEXT:
						case VK_PRIOR:
							listBoxSamples->dispatchEvent(event);
							event->cancel();
							break;
					}
				}
				else if (::getKeyModifier() == KeyModifierCTRL)
				{
					switch (keyCode)
					{
						// Select pattern using Ctrl+Left/Right
						case VK_LEFT:
							eventKeyDownBinding_PreviousPattern();
							event->cancel();
							break;
							
						case VK_RIGHT:
							eventKeyDownBinding_NextPattern();
							event->cancel();
							break;
					}
				}
				goto processOthers;
				break;

			case VK_TAB:
				if (screen->getModalControl())
					break;

				getPatternEditorControl()->dispatchEvent(event);
				event->cancel();
				break;

			default:
processOthers:
				processShortcutsMilkyTracker(event);

				if (screen->getModalControl())
					break;

				if (recorderLogic->getRecordMode())
				{
					getPatternEditorControl()->dispatchEvent(event);
					event->cancel();
				}
				// if recordMode is false and focus is on pattern editor
				// we need to cancel the event in order to prevent it
				// from going into the pattern editor
				else if (screen->getFocusedControl() == static_cast<PPControl*>(getPatternEditorControl()))
				{
					event->cancel();
				}
		}
	}
	else if (event->getID() == eKeyChar)
	{
		if (recorderLogic->getRecordMode())
		{
			getPatternEditorControl()->dispatchEvent(event);
			event->cancel();
		}
		// if recordMode is false and focus is on pattern editor
		// we need to cancel the event in order to prevent it
		// from going into the pattern editor
		else if (screen->getFocusedControl() == static_cast<PPControl*>(getPatternEditorControl()))
		{
			event->cancel();
		}
	}
	else if (event->getID() == eKeyUp)
	{
		pp_uint16 keyCode = *((pp_uint16*)event->getDataPtr());
		//pp_uint16 scanCode = *(((pp_uint16*)event->getDataPtr())+1);
	
		switch (keyCode)
		{
			// Those are the keykombinations which are always routed to pattern editor control as long
			// as we're in Fasttracker editing mode
			case VK_ALT:
			case VK_SHIFT:
			case VK_CONTROL:
				if (screen->getModalControl())
					break;

				getPatternEditorControl()->dispatchEvent(event);
				event->cancel();
				break;

			default:
				processShortcutsMilkyTracker(event);

				if (screen->hasFocusModal())
					/*break;*/return;

				if (recorderLogic->getRecordMode())
				{
					getPatternEditorControl()->dispatchEvent(event);
					event->cancel();
				}
				// if recordMode is false and focus is on pattern editor
				// we need to cancel the event in order to prevent it
				// from going into the pattern editor
				else if (screen->getFocusedControl() == static_cast<PPControl*>(getPatternEditorControl()))
				{
					event->cancel();
				}
		}
	}
}


void Tracker::switchEditMode(EditModes mode)
{
	if (mode < EditModeMilkyTracker || mode > EditModeOctaMED4) mode = EditModeMilkyTracker;
	bool b = (mode == EditModeMilkyTracker);

	PPContainer* container = static_cast<PPContainer*>(screen->getControlByID(CONTAINER_MENU));
	ASSERT(container);
	
	// Assign keyboard bindings
	getPatternEditorControl()->setShowFocus(b);
	listBoxInstruments->setShowFocus(b);
	listBoxSamples->setShowFocus(b);
	listBoxOrderList->setShowFocus(b);
	sectionDiskMenu->setFileBrowserShowFocus(b);
	sectionDiskMenu->setCycleFilenames(b);
	container = static_cast<PPContainer*>(screen->getControlByID(CONTAINER_ABOUT));
	ASSERT(container);
	static_cast<PPListBox*>(container->getControlByID(LISTBOX_SONGTITLE))->setShowFocus(b);
	
	if (b)
	{
		eventKeyDownBindings = eventKeyDownBindingsMilkyTracker;	
		screen->setFocus(listBoxInstruments, false);
	}
	else
	{
		eventKeyDownBindings = eventKeyDownBindingsFastTracker;	
		recorderLogic->setRecordMode(true);
		eventKeyDownBinding_ToggleFT2Edit();
	}
	
	getPatternEditorControl()->switchEditMode(mode);

	editMode = mode;
}

// Process messagebox shortcuts (RETURN & ESC)
// the modal dialogs only appear to be modal, we're still getting
// keyboard events here in case a modal dialog box appears
// this is the handler which allows for esc + return handling in case
// of a modal dialog
static void simulateMouseClickEvent(PPControl* ctrl)
{
	PPPoint p = ctrl->getLocation();
	p.x+=ctrl->getSize().width >> 1;
	p.y+=ctrl->getSize().height >> 1;
	
	PPEvent e1(eLMouseDown, &p, sizeof(PPPoint));
	PPEvent e2(eLMouseUp, &p, sizeof(PPPoint));
	
	ctrl->dispatchEvent(&e1);
	ctrl->dispatchEvent(&e2);
}

bool Tracker::processMessageBoxShortcuts(PPEvent* event)
{
	PPControl* ctrl = screen->getModalControl();

	if (ctrl == NULL || !ctrl->isContainer() || (event->getID() != eKeyDown
			&& event->getID() != eKeyChar))
		return false;

	PPSimpleVector<PPControl>& controls = static_cast<PPContainer*>(ctrl)->getControls();

	pp_int32 i;
	// if dialog contains list (list can also be an edit field btw.)
	// and something is being edited in that list we don't simulate
	// yes/no/cancel button presses
	for (i = 0; i < controls.size(); i++)
	{
		PPControl* ctrl = controls.get(i);
		if (ctrl->isListBox() && static_cast<PPListBox*>(ctrl)->isEditing())
			return true;
	}

	// A confirmation can reopen its parent dialog synchronously. Consume
	// the shortcut so Escape or Return cannot act on the new dialog too.
	if (event->getID() == eKeyDown)
	{
		pp_uint16 keyCode = *((pp_uint16*)event->getDataPtr());

		for (i = 0; i < controls.size(); i++)
		{
			PPControl* ctrl = controls.get(i);
			switch (ctrl->getID())
			{
				case PP_MESSAGEBOX_BUTTON_YES:
					if (keyCode == VK_RETURN)
					{
						event->cancel();
						simulateMouseClickEvent(ctrl);
						return true;
					}
					break;

				case PP_MESSAGEBOX_BUTTON_CANCEL:
				case PP_MESSAGEBOX_BUTTON_NO:
					if (keyCode == VK_ESCAPE)
					{
						event->cancel();
						simulateMouseClickEvent(ctrl);
						return true;
					}
					break;
			}
		}
	}

	return false;
}

void Tracker::doASCIISTEP16( pp_uint8 character, bool chselect ){
	// check for ASCIISTEP16 events
	PatternEditorTools::Position& cursor = getPatternEditor()->getCursor();
	pp_int32 stepsize = getPatternEditorControl()->getRowInsertAdd() + 1;
	pp_int32 bar      = cursor.row / (16*stepsize);
	pp_int32 step     = ASCIISTEP16(character,bar) * stepsize;
	pp_int32 ch       = ASCIISTEP16_channel(character);
	if ( ch > -1 ){
		if( chselect ){
			PatternEditor *p = getPatternEditor();
			PatternEditorTools::Position& cursor = p->getCursor();
			cursor.channel = ch < p->getNumChannels() ? ch : cursor.channel;
			getPatternEditorControl()->setChannel( cursor.channel, 0 );
		}else{
			muteChannels[ch] = !muteChannels[ch];
			bool mute = muteChannels[ch];
			playerController->muteChannel(ch,mute);
			scopesControl->muteChannel(ch,mute);
			getPatternEditorControl()->muteChannel(ch,mute);
			patternEditorControl->muteChannel( ch, mute ); // ASCIISTEP16 mute toggle
		}
		updatePatternEditorControl(true);
	}
	if ( step > -1 ){
		PatternEditorTools::Position cursor;
		// write ASCIISTEP16 step
		pp_uint32 note = TONOTE(getPatternEditor()->getCurrentOctave(),0);
		getPatternEditor()->writeStep( patternEditorControl->getCurrentChannel(), step, note, bar * (16*stepsize),true);
		updatePatternEditorControl(true);
	}
}

// Translate desktop keys once and use the same raw-key table as Amiga.
bool Tracker::processMEDShortcut(PPEvent *event)
{
	if (event->getID()!=eKeyDown || forwardingMidi || screen->getModalControl() ||
	    isActiveEditing() || sectionDiskMenu->fileBrowserHasFocus()) return false;
	const unsigned key=*static_cast<const pp_uint16 *>(event->getDataPtr());
	const int mod=::getKeyModifier();
	const unsigned scan=event->getDataSize()>=4 ? static_cast<const pp_uint16 *>(event->getDataPtr())[1] : 0;
	const auto letter=medTypingKey(key,scan);
	if (!(mod&KeyModifierCTRL)) medCommandHeld=0x7f;
	if (medCommandHeld!=0x7f && medCommandHeld==letter) return true;
	const auto command=medCommandKey(letter,mod,medLayout);
	const bool global=command==TrackerActions::ResetMidiEffects || MEDNavigation::instrumentShortcut(command);
	if (command!=TrackerActions::None && (global || (getPatternEditorControl()->isVisible() &&
	    (medLayout || getPatternEditorControl()->gotFocus())))) {
		// A repeated Cut would replace the buffer with an empty track.
		medCommandHeld=letter;
		return medAction(command);
	}
	const unsigned raw=medRawKey(key,scan);
	if (raw==0x7f) return false;
	if (key==VK_TAB) {
		auto *grid=getPatternEditorControl();
		if (mod || !grid->isVisible() || (!medLayout && !grid->gotFocus())) return false;
		// Native MUI filters repeat events. Desktop keydown repeats until
		// release, which would otherwise keep toggling the same mark.
		if (medMarkHeld) return true;
		medMarkHeld=true;
	}
	// In the data fields A is a digit. Keep it out of the note handler.
	if (raw==0x20 || raw==0x44) {
		auto *grid=getPatternEditorControl();
		if (!grid->isVisible()) return false;
		if (!medLayout && (!grid->gotFocus() || grid->getCursorPosInner())) return false;
		if (raw==0x20 && mod!=KeyModifierCTRL && grid->getCursorPosInner()) return false;
	}
	const unsigned qualifier=medQualifier(*event,mod,key==VK_SPACE);
	auto action=TrackerActions::MEDKeys::lookup(raw,qualifier,medLayout);
	if (!mod && (action==TrackerActions::None || raw==0x40)) {
		auto pad=medPad(raw);
		if (pad!=TrackerActions::None) action=pad;
	}
	return action!=TrackerActions::None && medAction(action);
}
