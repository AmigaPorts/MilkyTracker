#include "MEDLiveSynth.h"
#include "TrackerUI.h"
#include "MEDShortcuts.h"
#include <algorithm>
#include <cstdio>

using namespace TrackerActions;

Action SynthView::shortcut(int code,bool shift,bool entry) const
{
	switch (code) {
	case 0x4c: return SynthUp;
	case 0x4d: return SynthDown;
	case 0x4e: return SynthRight;
	case 0x4f: return SynthLeft;
	}
	if (!entry) return None;
	if (code==0x44) return SynthInsert;
	if (code==0x46) return SynthDelete;
	// Hunk 30+$2cba and +$2e0e use different command keys in VOL and WF.
	if (field==SynthCommand) {
		switch (code) {
		case 0x0a: return SynthNumeric;
		case 0x21: return Action(SynthOpcode+(!column && shift ? 6 : 0)); // S
		case 0x11: return Action(SynthOpcode+(column && shift ? 7 : 1)); // W
		case 0x22: return Action(SynthOpcode+2); // D
		case 0x16: return Action(SynthOpcode+3); // U
		case 0x12: return Action(SynthOpcode+(column ? 13 : shift ? 5 : 4)); // E
		case 0x25: return Action(SynthOpcode+11); // H
		case 0x26: return Action(SynthOpcode+(shift ? 10 : 14)); // J
		case 0x13: if (column) return Action(SynthOpcode+6); break; // R
		case 0x20: if (column) return Action(SynthOpcode+12); break; // A
		case 0x34: if (column) return Action(SynthOpcode+(shift ? 5 : 4)); break; // V
		}
		return None;
	}
	const int digit=MEDKeys::digit(code);
	return digit>=0 && digit<16 ? Action(SynthDigit+digit) : None;
}

void SynthView::selectField()
{
	const auto &t=tables[column];
	field=row<t.length && t.bytes[row]>=128 ? SynthCommand : SynthHigh;
}

bool SynthView::numeric(const char *text,int &input)
{
	if (!text || !*text) return false;
	const bool negative=*text=='-';
	if (negative && !*++text) return false;
	int n=0;
	for (;*text;++text) {
		if (*text<'0' || *text>'9' || n>999) return false;
		n=n*10+(*text-'0');
	}
	input=negative ? -n : n;
	return true;
}

bool SynthView::editTable(Action a,int input,bool entry,const char *&notice)
{
	notice=nullptr;
	switch (a) {
	case SynthRow: case SynthColumn:
		if (a==SynthColumn) {
			if (input<0 || input>=12) return false;
			column=input/6;
			input=input%6-2;
		}
		row=std::max(0,std::min(127,row+input));
		selectField();
		return false;
	// Hunk 30+$143c wraps upwards to the selected table's last byte.
	case SynthUp:
		row=row ? row-1 : std::max(0,int(tables[column].length)-1);
		selectField();
		return false;
	case SynthDown: row=(row+1)%128; selectField(); return false;
	case SynthCommand: case SynthHigh: case SynthLow: field=a; return false;
	case SynthLeft: case SynthRight: {
		const int cursor=(column*3+field-SynthCommand+(a==SynthLeft ? 5 : 1))%6;
		column=cursor/3;
		field=Action(SynthCommand+cursor%3);
		return false;
	}
	case SynthVolSpeed: case SynthWaveSpeed: speedTable=a==SynthWaveSpeed; return false;
	default: break;
	}
	auto &t=tables[column];
	MEDTableEditor edit(tables[0],tables[1],column);
	if (a==SynthFaster || a==SynthSlower) {
		auto &rate=tables[speedTable].speed;
		if (a==SynthFaster ? rate>=15 : rate<=1) return false;
		rate+=a==SynthFaster?1:-1;
	} else {
		if (!entry) { notice="Enable Edit first."; return false; }
		if (a==SynthInsert || a==SynthDelete || a==SynthTransition) {
			bool ok=a==SynthInsert ? edit.insert(row) :
			        a==SynthDelete ? edit.remove(row) : column && edit.transition(row);
			if (!ok) { notice="Check the table range."; return false; }
			selectField();
		} else {
			// Hunk 30+$2c72 keeps the terminator intact. Insert before it.
			if (row+1>=t.length) { notice="Insert before the end."; return false; }
			auto &b=t.bytes[row];
			if (a==SynthNumeric) {
				b=0;
				field=SynthHigh;
			} else if (a>=SynthOpcode && a<SynthOpcodeLast) {
				const int op=240+a-SynthOpcode;
				if (!MEDTableEditor::mnemonic(column,op)) return false;
				b=op;
				++row;
				field=SynthHigh;
			} else if (a>=SynthDigit && a<=SynthDigitLast) {
				const int digit=a-SynthDigit;
				if (b>=128 || field==SynthCommand) return false;
				if (field==SynthHigh) {
					if (digit>=8) return false;
					b=(b&15)|(digit<<4);
					field=SynthLow;
				} else {
					b=(b&240)|digit;
					++row;
					selectField();
				}
			} else return false;
		}
	}
	return true;
}

void SynthView::update(TrackerUIUpdates &ui) const
{
	auto number=[&](int id,int n,const char *format="%d") {
		char text[16]={};
		if (n>=0) std::snprintf(text,sizeof(text),format,n);
		ui.setLabel(id,text);
	};
	number(WaveIndex,count?index:-1);
	number(WaveHex,count?index:-1,"%02X");
	number(WaveCount,count-1,"%02d");
	number(WaveLength,waves[0].size?waves[0].size:-1);
	number(WaveStart,count?start:-1);
	number(WaveEnd,count?end:-1);
	ui.select(WavePixel,!line);
	ui.select(WaveLine,line);
	ui.select(WaveBlend,blend);
	for (int c=0;c<2;++c) ui.select(WaveEditLeft+c,count && int(right)==c);
	updateTables(ui,false);
}

void SynthView::updateTables(TrackerUIUpdates &ui,bool compact) const
{
	auto number=[&](int id,int n,const char *format) {
		char text[12]={};
		if (n>=0) std::snprintf(text,sizeof(text),format,n);
		ui.setLabel(id,text);
	};
	for (int c=0;c<2;++c) {
		number(SynthVolSpeed+c,count?tables[c].speed:-1,compact ? (c ? "WF %X" : "VOL %X") : "%X");
		ui.select(SynthVolSpeed+c,count && speedTable==c);
	}
	for (int i=0;i<6;++i) {
		const int address=row+i-2;
		const bool valid=count && address>=0 && address<128;
		number(SynthCell+i,valid?address:-1,"%03d");
		number(SynthCell+6+i,valid?address:-1,"%02X");
		for (int c=0;c<2;++c) {
			const auto &t=tables[c];
			const int id=SynthCell+(2+c)*6+i;
			if (valid && address<t.length) {
				auto *name=MEDTableEditor::mnemonic(c,t.bytes[address]);
				if (name) ui.setLabel(id,name);
				else number(id,t.bytes[address],compact ? "%02X" : " %02X");
			} else ui.setLabel(id,"");
			if (compact && i==2) ui.select(id,count && c==column);
		}
	}
}

void MEDTablePanel::update(TrackerUIUpdates &ui,const char *notice) const
{
	ui.setEnabled(SynthWavePage,view.count!=0);
	ui.setButtonText(SynthWavePage,page==Wave ? "Tables" : "Wave");
	if (page!=Tables) { updateWave(ui,notice); return; }
	ui.setValue(SynthWavePage,page,Bank);
	view.updateTables(ui,true);
	const auto &t=view.tables[view.column];
	const bool writable=view.count && view.row+1<t.length;
	const bool command=view.field==SynthCommand;
	char status[32];
	if (!view.count) {
		notice="No live MED program";
		ui.setEnabled(ToggleEntry,false);
		for (int i=SynthCell;i<=SynthCellLast;++i) ui.setEnabled(i,false);
		for (int i=SynthVolSpeed;i<=SynthRight;++i) ui.setEnabled(i,false);
		for (int i=SynthCommand;i<=SynthLow;++i) ui.setEnabled(i,false);
	}
	else if (!notice) {
		const char *name=view.column ? "WF" : "VOL";
		if (view.row>=t.length) std::snprintf(status,sizeof(status),"%s %03d Outside",name,view.row);
		else std::snprintf(status,sizeof(status),"%s %03d $%02X %s",name,view.row,t.bytes[view.row],
		                   writable ? (entry ? "Edit" : "Read") : "Last");
	}
	ui.setLabel(SynthTableStatus,notice ? notice : status);
	ui.select(ToggleEntry,entry);
	for (int i=SynthCommand;i<=SynthLow;++i) ui.select(i,view.field==i);
	ui.setEnabled(SynthInsert,entry && t.length<128 && view.row<t.length);
	ui.setEnabled(SynthDelete,entry && writable);
	ui.setEnabled(SynthTransition,entry && view.column && view.row>0 && view.row<t.length);
	ui.setEnabled(SynthNumeric,entry && writable);
	ui.setEnabled(SynthSlower,view.count && view.tables[view.speedTable].speed>1);
	ui.setEnabled(SynthFaster,view.count && view.tables[view.speedTable].speed<15);
	for (int i=0;i<16;++i) {
		const char digit[]={"0123456789ABCDEF"[i],0};
		const char *label=command ? MEDTableEditor::mnemonic(view.column,240+i) : digit;
		ui.setButtonText(SynthDigit+i,label ? label : "");
		const bool valid=command ? label && i!=15 : t.bytes[view.row]<128 && (view.field!=SynthHigh || i<8);
		ui.setEnabled(SynthDigit+i,entry && writable && valid);
	}
}

void MEDTablePanel::updateWave(TrackerUIUpdates &ui,const char *notice) const
{
	const int length=view.waves[0].size,work=view.waves[1].size;
	const int current=view.right ? work : length;
	const bool pcm=view.hybrid && !view.index;
	char text[40];
	std::snprintf(text,sizeof(text),"%s %d bytes",view.right ? "Work" : "Live",current);
	ui.setLabel(SynthTableStatus,notice ? notice : text);
	auto number=[&](Action id,const char *format,int value) {
		std::snprintf(text,sizeof(text),format,value);
		ui.setLabel(id,text);
	};
	if (page==Bank) {
		const int mark=controller.markedWave();
		std::snprintf(text,sizeof(text),"Wave %02d/%02d  %s  Mark %02d",view.index,view.count-1,
		              pcm ? "PCM" : "Synth",mark);
		ui.setLabel(SynthBankInfo,text);
		number(WaveIndex,"%d",view.index);
		number(WaveLength,"%d",length);
		ui.setEnabled(WaveLength,length!=0);
		ui.setEnabled(SynthSetLength,length!=0);
		ui.setEnabled(WaveShorter,length>2);
		ui.setEnabled(WaveLonger,length && length<128);
		ui.setEnabled(WaveInsert,length && view.count<64);
		ui.setEnabled(WaveAppend,(length || pcm) && view.count<64);
		ui.setEnabled(WaveDelete,!pcm && view.count>1);
		ui.setEnabled(WaveDropLast,view.count>1);
		ui.setEnabled(WaveReset,!view.hybrid);
		ui.setEnabled(WaveMark,length!=0);
		ui.setEnabled(WaveTransform,length && mark<view.count && (mark || !view.hybrid) &&
		              std::abs(mark-view.index)>=2);
	} else {
		std::snprintf(text,sizeof(text),pcm ? "PCM 00" : "WF %02d/%02d",view.index,view.count-1);
		ui.setLabel(SynthWaveNumber,text);
		number(WaveStart,"From %03d",view.start);
		number(WaveEnd,"To %03d",view.end);
		ui.setEnabled(WavePrev,view.index>0);
		ui.setEnabled(WaveNext,view.index+1<view.count);
		ui.setEnabled(WaveEditLeft,length!=0);
		ui.select(WaveEditLeft,!view.right);
		ui.select(WaveEditRight,view.right);
		ui.select(WavePixel,!view.line);
		ui.select(WaveLine,view.line);
		ui.select(WaveBlend,view.blend);
		ui.setEnabled(WaveUndo,controller.canUndo());
		ui.setEnabled(WaveStartDown,view.start>0);
		ui.setEnabled(WaveStartUp,view.start<view.end);
		ui.setEnabled(WaveEndDown,view.end>view.start);
		ui.setEnabled(WaveEndUp,view.end+1<current);
		ui.setEnabled(WaveCopyRight,length!=0);
		ui.setEnabled(WaveCopyLeft,length && length==work);
		ui.setEnabled(WaveExchange,length && length==work);
		ui.setEnabled(WaveMix,length!=0);
		ui.setEnabled(WaveAdd,length!=0);
		for (int i=WaveCut;i<=WavePaste;++i) ui.setEnabled(i,!view.right);
	}
	ui.setValue(SynthWavePage,page,Bank);
}
