/*
 *  tracker/InputControlListener.cpp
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
 *  InputControlListener.cpp
 *  MilkyTracker
 *
 *  Created by Peter Barth on 22.04.05.
 *
 */

#include "InputControlListener.h"
#include "PPUI.h"
#include "Tracker.h"
#include "Screen.h"
#include "ControlIDs.h"
#include "PatternEditorControl.h"
#include "RecorderLogic.h"

static const pp_uint16 scanCodesLetters[]	= {SC_A, SC_B, SC_C, SC_D, SC_E, SC_F, SC_G, SC_H, SC_I, SC_J, SC_K, SC_L, SC_M,
											   SC_N, SC_O, SC_P, SC_Q, SC_R, SC_S, SC_T, SC_U, SC_V, SC_W, SC_X, SC_Z, SC_Y};

static const pp_uint16 scanCodesNumbers[]	= {SC_0, SC_1, SC_2, SC_3, SC_4, SC_5, SC_6, SC_7, SC_8, SC_9};

void InputControlListener::sendKey(EEventDescriptor event, pp_uint16 vk, pp_uint16 sc, pp_uint16 chr)
{
	// Preserve the same three-word event payload as the other PPUI input paths.
	pp_uint16 data[]={vk,sc,chr};
	PPEvent key(event,data,sizeof(data));
	tracker.screen->raiseEvent(&key);
}

void InputControlListener::sendNote(pp_int32 v, pp_int32 volume/* = -1*/)
{
	PPScreen* screen = tracker.screen;

	pp_int32 note = v & 0xFFFF;				
				
	pp_int32 realNote = note % 12;
				
	// virtual keys are actually not relevant for note input
	static const pp_uint16 noteKeys[12]			= {0x5a, 0x53, 0x58, 0x44, 0x43, 0x56, 0x47, 0x42, 0x48, 0x4e, 0x4a, 0x4d};
	static const pp_uint16 noteKeyScancodes[12]	= {SC_Y, SC_S, SC_X, SC_D, SC_C, SC_V, SC_G, SC_B, SC_H, SC_N, SC_J, SC_M};
	// ascii keys are actually not relevant for note input
	static const pp_uint16 noteKeyAscii[12]		= {'z', 's', 'x', 'd', 'c', 'v', 'g', 'b', 'h', 'n', 'j', 'm'};
				
	pp_uint16 vk[3];

	PatternEditorControl *grid=tracker.getPatternEditorControl();
	const pp_int32 previous=grid->setInputNote(note+1);
	tracker.recorderLogic->setKeyVolume(volume);
	
	vk[0] = noteKeys[realNote];
	vk[1] = noteKeyScancodes[realNote];
	vk[2] = noteKeyAscii[realNote];

	// Send keydown/keyup to simulate note key press
	PPEvent event((v >> 16) ? eKeyUp : eKeyDown, &vk, sizeof(vk));
	screen->raiseEvent(&event);	

	tracker.recorderLogic->setKeyVolume(-1);
	grid->setInputNote(previous);
}

void InputControlListener::typeCharacter(const TrackerInputKeys::Key &key)
{
	const int id=key.id;
	pp_uint16 vk,sc;
	if (id>=INPUT_BUTTON_0 && id<=INPUT_BUTTON_9) {
		vk='0'+id-INPUT_BUTTON_0;
		sc=scanCodesNumbers[id-INPUT_BUTTON_0];
	} else if (id>=INPUT_BUTTON_A && id<=INPUT_BUTTON_Z) {
		vk='A'+id-INPUT_BUTTON_A;
		sc=scanCodesLetters[id-INPUT_BUTTON_A];
	} else switch (id) {
		case INPUT_BUTTON_MINUS: vk=189; sc=12; break;
		case INPUT_BUTTON_PLUS: vk=187; sc=13; break;
		case INPUT_BUTTON_BRACKETOPEN: vk=219; sc=26; break;
		case INPUT_BUTTON_BRACKETCLOSE: vk=221; sc=27; break;
		case INPUT_BUTTON_SEMICOLON: vk=186; sc=39; break;
		case INPUT_BUTTON_TICK: vk=222; sc=40; break;
		case INPUT_BUTTON_BACKSLASH: vk=220; sc=43; break;
		case INPUT_BUTTON_TILDE: vk=226; sc=86; break;
		case INPUT_BUTTON_COMMA: vk=188; sc=51; break;
		case INPUT_BUTTON_PERIOD: vk=190; sc=52; break;
		case INPUT_BUTTON_SLASH: vk=191; sc=53; break;
		case INPUT_BUTTON_WTF: vk=VK_OEM_3; sc=SC_WTF; break;
		default: return;
	}
	// Send actual modifiers to the shortcut dispatcher. Text fields
	// already receive the converted character, including Caps symbols.
	const bool medShift=tracker.editMode==EditModeOctaMED4 &&
		tracker.inputContainerCurrent==tracker.inputContainerExtended && !tracker.isActiveEditing() &&
		((id==INPUT_BUTTON_A && keys.shift) || (id>=INPUT_BUTTON_0 && id<=INPUT_BUTTON_9 && keys.shifted()));
	const bool forceShift=medShift || (id==INPUT_BUTTON_WTF && keys.shifted());
	if (forceShift) {
		::setForceKeyModifier(KeyModifierSHIFT);
		sendKey(eKeyDown,VK_SHIFT,0,0);
	}
	const char character=*keys.label(key);
	sendKey(eKeyDown,vk,sc,character);
	sendKey(eKeyChar,character,id==INPUT_BUTTON_WTF ? 53 : sc,0);
	sendKey(eKeyUp,vk,sc,character);
	if (forceShift) {
		::clearForceKeyModifier(KeyModifierSHIFT);
		sendKey(eKeyUp,VK_SHIFT,0,0);
	}
	handleModifiers();
}

pp_int32 InputControlListener::handleEvent(PPObject* sender, PPEvent* event)
{
	if (event->getID() == eCommand || event->getID() == eCommandRepeat)
	{
		const int id=reinterpret_cast<PPControl*>(sender)->getID();
		if (event->getID()==eCommand && keys.toggle(id)) {
			refreshSIP();
			return 0;
		}
		if (const auto *key=TrackerInputKeys::find(id)) {
			typeCharacter(*key);
			return 0;
		}
		switch (id)
		{
			case INPUT_BUTTON_INS:
				sendKey(eKeyDown, VK_INSERT, 0, 0);
				sendKey(eKeyUp, VK_INSERT, 0, 0);
				break;

			case INPUT_BUTTON_DEL:
				sendKey(eKeyDown, VK_DELETE, 0, 0);
				sendKey(eKeyUp, VK_DELETE, 0, 0);
				break;

			case INPUT_BUTTON_BACK:
				sendKey(eKeyDown, VK_BACK, 0, 0);
				sendKey(eKeyUp, VK_BACK, 0, 0);
				break;

			case INPUT_BUTTON_INSLINE:
				sendKey(eKeyDown, VK_SHIFT, 0, 0);
				::setForceKeyModifier(KeyModifierSHIFT);
				sendKey(eKeyDown, VK_INSERT, 0, 0);
				sendKey(eKeyUp, VK_INSERT, 0, 0);
				::clearForceKeyModifier(KeyModifierSHIFT);
				sendKey(eKeyUp, VK_SHIFT, 0, 0);
				break;

			case INPUT_BUTTON_BACKLINE:
				sendKey(eKeyDown, VK_SHIFT, 0, 0);
				::setForceKeyModifier(KeyModifierSHIFT);
				sendKey(eKeyDown, VK_BACK, 0, 0);
				sendKey(eKeyUp, VK_BACK, 0, 0);
				::clearForceKeyModifier(KeyModifierSHIFT);
				sendKey(eKeyUp, VK_SHIFT, 0, 0);
				break;

			case INPUT_BUTTON_KEYOFF:
				sendKey(eKeyDown, 
						tracker.editMode == EditModeMilkyTracker ? VK_OEM_3 : VK_OEM_102, 
						tracker.editMode == EditModeMilkyTracker ? SC_WTF : SC_SMALLERGREATER, 0);
				sendKey(eKeyUp, 
						tracker.editMode == EditModeMilkyTracker ? VK_OEM_3 : VK_OEM_102, 
						tracker.editMode == EditModeMilkyTracker ? SC_WTF : SC_SMALLERGREATER, 0);	
				break;

			case INPUT_BUTTON_SPACE:
			case INPUT_BUTTON_ENTER:
			case INPUT_BUTTON_TAB:
			{
				const bool shift=keys.shift && !tracker.isActiveEditing();
				const pp_uint16 vk=id==INPUT_BUTTON_SPACE ? VK_SPACE : id==INPUT_BUTTON_ENTER ? VK_RETURN : VK_TAB;
				const pp_uint16 scan=id==INPUT_BUTTON_SPACE ? 666 : id==INPUT_BUTTON_ENTER ? 777 : 888;
				const pp_uint16 ch=id==INPUT_BUTTON_SPACE ? ' ' : id==INPUT_BUTTON_ENTER ? 0x0A : 0x08;
				if (shift) ::setForceKeyModifier(KeyModifierSHIFT);
				sendKey(eKeyDown,vk,scan,ch);
				sendKey(eKeyChar,ch,scan,0);
				sendKey(eKeyUp,vk,scan,ch);
				if (shift) ::clearForceKeyModifier(KeyModifierSHIFT);
				handleModifiers();
				break;
			}

			case INPUT_BUTTON_SHRINK:
			{
				if (event->getID() != eCommand)
					break;
				tracker.setInputControl(Tracker::SIPDefault);
				tracker.screen->paint();
				break;
			}

			case INPUT_BUTTON_EXPAND:
			{
				if (event->getID() != eCommand)
					break;
				tracker.setInputControl(Tracker::SIPExtended);
				tracker.screen->paint();
				break;
			}
		}
	}
	else if (event->getID() == eSelection)
	{
		switch (reinterpret_cast<PPControl*>(sender)->getID())
		{
			case PIANO_CONTROL:
			{
				pp_int32 v = *((pp_int32*)event->getDataPtr());

				sendNote(v);
				break;
			}
		}
	}
	
	return 0;	
}

void InputControlListener::handleModifiers()
{
	if (keys.consumeShift()) refreshSIP();
}

void InputControlListener::refreshSIP()
{
	PPContainer *container=tracker.inputContainerExtended;
	auto button=[&](int id) { return static_cast<PPButton*>(container->getControlByID(id)); };
	button(INPUT_BUTTON_LSHIFT)->setPressed(keys.shift);
	button(INPUT_BUTTON_CAPSLOCK)->setPressed(keys.caps);
	for (const auto &key:TrackerInputKeys::keys())
		button(key.id)->setText(keys.label(key));
	tracker.screen->paintControl(container);
}
