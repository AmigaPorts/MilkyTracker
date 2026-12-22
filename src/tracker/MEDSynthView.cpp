#include "MEDLiveSynth.h"
#include "TrackerUI.h"
#include <cstdio>

using namespace TrackerActions;

Action SynthView::shortcut(int code,int digit,bool entry)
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
	return digit>=0 && digit<16 ? Action(SynthDigit+digit) : None;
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
	for (int c=0;c<2;++c) {
		number(SynthVolSpeed+c,count?tables[c].speed:-1,"%X");
		ui.select(SynthVolSpeed+c,count && speedTable==c);
		ui.select(WaveEditLeft+c,count && int(right)==c);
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
				else number(id,t.bytes[address],"%02X");
			} else ui.setLabel(id,"");
			if (i==2) ui.select(id,count && c==column);
		}
	}
}
