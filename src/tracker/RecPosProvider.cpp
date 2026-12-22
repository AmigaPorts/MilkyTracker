/*
 *  tracker/RecPosProvider.cpp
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
 
#include "RecPosProvider.h"
#include "PlayerController.h"
#include "ModuleEditor.h"
#include "BlockEditor.h"
#include "PatternEditor.h"
#include "PatternTools.h"
#include "MEDMappedCell.h"

void RecPosProvider::getPosition(pp_int32& order, pp_int32& row)
{
	playerController.getPosition((mp_sint32&)order, (mp_sint32&)row);
	if (playerController.isPlayingPattern())
		order = -1;
}

bool RecPosProvider::getPosition(pp_int32& order, pp_int32& row, pp_int32& ticker)
{
	playerController.getPosition((mp_sint32&)order, (mp_sint32&)row, (mp_sint32&)ticker);
	if (playerController.isPlayingPattern())
		order = -1;
	
	bool rounded = false;
	if (roundToClosestRow)
	{
		mp_sint32 speed, bpm;
		playerController.getSpeed(bpm, speed);
		// snap position to the closest row
		if (speed>0 && ticker*2>=speed)
		{
			rounded = true;
			ticker = 0;

			incrementRow(order, row);		
		}
	}

	return rounded;
}

void RecPosProvider::incrementRow(pp_int32& order, pp_int32& row)
{
    ModuleEditor* moduleEditor = playerController.getModuleEditor();
    row++;
    if (order != -1)
    {
        pp_int32 patIndex = moduleEditor->getOrderPosition(order);
        if (row >= moduleEditor->getPattern(patIndex)->rows)
        {
            row = 0;
            order++;
            if (order >= moduleEditor->getNumOrders())
                order = 0;
        }
    }
    else
    {
        pp_int32 patIndex = moduleEditor->getCurrentPatternIndex();
        if (row >= moduleEditor->getPattern(patIndex)->rows)
            row = 0;
    }
}

RecPosProvider::Position RecPosProvider::position()
{
	Position pos={-1,-1,0,false};
	pos.rounded=getPosition(pos.order,pos.row,pos.tick);
	return pos;
}

// Always use the width of the block sounding at the time of input. The
// on-screen cursor may still be showing the previous block.
TXMPattern *RecPosProvider::patternAt(int order) const
{
	auto *doc=playerController.getModuleEditor();
	if (order==-1) return doc->getPatternEditor()->getPattern();
	if (order<0 || order>=doc->getNumOrders()) return nullptr;
	auto &module=*doc->getModule();
	return &module.phead[module.header.ord[order]];
}

int RecPosProvider::tracks(int order) const
{
	const auto *pattern=patternAt(order);
	return pattern ? BlockEditor::trackCount(*pattern,playerController.getModuleEditor()->getNumChannels()) : 0;
}

bool RecPosProvider::writeNote(const Position &pos,int channel,int note,int instrument,int volume,
                               const MEDInputMap::Entry *binding,bool recordDelay)
{
	auto *pattern=patternAt(pos.order);
	if (!pattern || !pattern->patternData || pos.row<0 || pos.row>=pattern->rows ||
	    channel<0 || channel>=tracks(pos.order)) return false;
	auto *doc=playerController.getModuleEditor();
	auto *editor=doc->getPatternEditor();
	if (pattern->effnum>=2) {
		// Replacing a recorded tap must not retrigger its old release or
		// delay. Keep unrelated effects and explicit map commands intact.
		if (note && !binding) {
			PatternTools cell;
			cell.setPosition(pattern,channel,pos.row);
			pp_int32 effect,operand;
			cell.getEffect(1,effect,operand);
			if (effect==0x14 || effect==0x3D) cell.setEffect(1,0,0);
		}
		if (pos.tick && recordDelay)
			editor->writeDirectEffect(1,0x3D,pos.tick>15 ? 15 : pos.tick,channel,pos.row,pos.order);
		else if (pos.rounded)
			editor->writeDirectEffect(1,0x80,0,channel,pos.row,pos.order);
		if (volume>=0 && volume<=255)
			editor->writeDirectEffect(0,0xC,volume,channel,pos.row,pos.order);
	}
	if (binding)
		return MEDMappedCell::write(doc->getModule()->header,*pattern,channel,pos.row,*binding,note,instrument);
	editor->setCurrentInstrument(instrument);
	editor->writeDirectNote(note,channel,pos.row,pos.order);
	return true;
}

bool RecPosProvider::writeRelease(Position pos,int channel,int previousOrder,int previousRow,bool recordDelay)
{
	// A short tap must not overwrite its own note-on.
	bool same=previousOrder==pos.order && previousRow==pos.row;
	if (same && roundToClosestRow) {
		incrementRow(pos.order,pos.row);
		same=previousOrder==pos.order && previousRow==pos.row;
	}
	const auto *pattern=patternAt(pos.order);
	if (!pattern || !pattern->patternData || pos.row<0 || pos.row>=pattern->rows ||
	    channel<0 || channel>=tracks(pos.order)) return false;
	auto *editor=playerController.getModuleEditor()->getPatternEditor();
	if (same || (recordDelay && pos.tick)) {
		if (pattern->effnum<2) return false;
		editor->writeDirectEffect(1,0x14,pos.tick ? pos.tick : 1,channel,pos.row,pos.order);
	} else {
		editor->writeDirectNote(PatternTools::getNoteOffNote(),channel,pos.row,pos.order);
	}
	return true;
}
