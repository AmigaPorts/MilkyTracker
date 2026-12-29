/*
 *  tracker/SIPButtons.h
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

#ifndef __SIPBUTTONS_H__
#define __SIPBUTTONS_H__

#include "ControlIDs.h"
#include <cstring>

// Both backends use the same persistent labels and one-shot Shift state.
// The original small keyboard applies Caps to punctuation and digits too.
struct TrackerInputKeys
{
	struct Key { int id; const char *plain,*shifted; };
	typedef Key Keys[48];
	static const Keys &keys()
	{
		static const Keys table={
			{INPUT_BUTTON_WTF,"`","`"},
			{INPUT_BUTTON_1,"1","!"},
			{INPUT_BUTTON_2,"2","@"},
			{INPUT_BUTTON_3,"3","#"},
			{INPUT_BUTTON_4,"4","$"},
			{INPUT_BUTTON_5,"5","%"},
			{INPUT_BUTTON_6,"6","^"},
			{INPUT_BUTTON_7,"7","&"},
			{INPUT_BUTTON_8,"8","*"},
			{INPUT_BUTTON_9,"9","("},
			{INPUT_BUTTON_0,"0",")"},
			{INPUT_BUTTON_MINUS,"-","_"},
			{INPUT_BUTTON_PLUS,"=","+"},

			{INPUT_BUTTON_Q,"q","Q"},
			{INPUT_BUTTON_W,"w","W"},
			{INPUT_BUTTON_E,"e","E"},
			{INPUT_BUTTON_R,"r","R"},
			{INPUT_BUTTON_T,"t","T"},
			{INPUT_BUTTON_Y,"y","Y"},
			{INPUT_BUTTON_U,"u","U"},
			{INPUT_BUTTON_I,"i","I"},
			{INPUT_BUTTON_O,"o","O"},
			{INPUT_BUTTON_P,"p","P"},
			{INPUT_BUTTON_BRACKETOPEN,"[","{"},
			{INPUT_BUTTON_BRACKETCLOSE,"]","}"},

			{INPUT_BUTTON_A,"a","A"},
			{INPUT_BUTTON_S,"s","S"},
			{INPUT_BUTTON_D,"d","D"},
			{INPUT_BUTTON_F,"f","F"},
			{INPUT_BUTTON_G,"g","G"},
			{INPUT_BUTTON_H,"h","H"},
			{INPUT_BUTTON_J,"j","J"},
			{INPUT_BUTTON_K,"k","K"},
			{INPUT_BUTTON_L,"l","L"},
			{INPUT_BUTTON_SEMICOLON,";",":"},
			{INPUT_BUTTON_TICK,"'","\""},
			{INPUT_BUTTON_BACKSLASH,"\\","|"},

			{INPUT_BUTTON_TILDE,"~","|"},
			{INPUT_BUTTON_Z,"z","Z"},
			{INPUT_BUTTON_X,"x","X"},
			{INPUT_BUTTON_C,"c","C"},
			{INPUT_BUTTON_V,"v","V"},
			{INPUT_BUTTON_B,"b","B"},
			{INPUT_BUTTON_N,"n","N"},
			{INPUT_BUTTON_M,"m","M"},
			{INPUT_BUTTON_COMMA,",","<"},
			{INPUT_BUTTON_PERIOD,".",">"},
			{INPUT_BUTTON_SLASH,"/","?"},
		};
		return table;
	}
	static const Key *find(int id)
	{
		for (const Key &key:keys()) if (key.id==id) return &key;
		return nullptr;
	}

	static int noteOffset(int id);
	static bool printable(int id)
	{
		return id==INPUT_BUTTON_TAB || id==INPUT_BUTTON_ENTER || id==INPUT_BUTTON_SPACE || find(id);
	}

	bool caps=false,shift=false;
	bool shifted() const { return caps || shift; }
	const char *label(const Key &key) const { return shifted() ? key.shifted : key.plain; }
	bool toggle(int id)
	{
		if (id==INPUT_BUTTON_CAPSLOCK) caps=!caps;
		else if (id==INPUT_BUTTON_LSHIFT) shift=!shift;
		else return false;
		return true;
	}
	// Native string gadgets expose a caret and a bounded byte string.
	// PPUI delivers the same character via its focused control.
	bool edit(char *text,int limit,int &caret,int id) const
	{
		int len=int(std::strlen(text));
		if (caret<0 || caret>len || len>limit) return false;
		if (id==INPUT_BUTTON_BACK || id==INPUT_BUTTON_DEL) {
			if (id==INPUT_BUTTON_BACK) {
				if (!caret) return false;
				--caret;
			} else if (caret==len) return false;
			std::memmove(text+caret,text+caret+1,len-caret);
			return true;
		}
		const auto *key=find(id);
		if ((!key && id!=INPUT_BUTTON_SPACE) || len==limit) return false;
		std::memmove(text+caret+1,text+caret,len-caret+1);
		text[caret++]=key ? *label(*key) : ' ';
		return true;
	}
	bool consumeShift()
	{
		bool wasDown=shift;
		shift=false;
		return wasDown;
	}
};
#endif
