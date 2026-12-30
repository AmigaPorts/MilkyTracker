/*
 *  tracker/RecPosProvider.h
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
 
#pragma once
#include "BasicTypes.h"
#include "MEDInputMap.h"
#include "XModule.h"


class RecPosProvider
{
private:
	class PlayerController& playerController;
	
	bool roundToClosestRow;
	
public:
	TXMPattern *patternAt(int order) const;
	struct Position {
		pp_int32 order, row, tick;
		bool rounded;

		// Song positions can reuse a pattern. A release must never replace
		// its own note even if playback has moved to another order.
		bool sameCell(const TXMHeader &song,int previousOrder,int previousRow) const
		{
			if (row!=previousRow) return false;
			if (order==-1) return previousOrder==-1;
			return order>=0 && order<song.ordnum && previousOrder>=0 && previousOrder<song.ordnum &&
			       song.ord[order]==song.ord[previousOrder];
		}
	};
	Position position();
	int tracks(int order) const;
	bool writeNote(const Position &pos,int channel,int note,int instrument,int volume,
	               const MEDInputMap::Entry *binding,bool recordDelay);
	bool writeRelease(Position pos,int channel,int previousOrder,int previousRow,bool recordDelay);

	RecPosProvider(PlayerController& playerController) :
		playerController(playerController),
		roundToClosestRow(true)
	{
	}
	
	RecPosProvider(PlayerController& playerController, bool roundToClosestRow) :
		playerController(playerController),
		roundToClosestRow(roundToClosestRow)
	{
	}
	
	void getPosition(pp_int32& order, pp_int32& row);
	bool getPosition(pp_int32& order, pp_int32& row, pp_int32& ticker);	
	void incrementRow(pp_int32& order, pp_int32& row);
 };
 
