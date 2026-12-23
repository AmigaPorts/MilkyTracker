#ifndef MILKYTRACKER_MED_TABLE_EDITOR_H
#define MILKYTRACKER_MED_TABLE_EDITOR_H

#include "MEDSynth.h"
#include <cstring>

// The two command streams share a 7-bit address space. A local jump
// targets its own stream, JVS/JWS target the other stream.
class MEDTableEditor
{
	using Table=MEDProgram::Table;
	Table &table,&other;

	static void relocate(Table &t,int command,int row,int delta)
	{
		for (int i=0;i+1<t.length;++i) {
			if (t.bytes[i]!=command) continue;
			auto &dest=t.bytes[i+1];
			if (dest>=row && dest<127 && (delta>0 || dest)) dest+=delta;
		}
	}
public:
	MEDTableEditor(Table &volume,Table &wave,bool waveform) :
		table(waveform?wave:volume),other(waveform?volume:wave) {}

	static const char *mnemonic(bool wave,int op)
	{
		static const char *const names[2][16]={
			{"SPD","WAI","CHD","CHU","EN1","EN2","EST",nullptr,nullptr,nullptr,"JWS","HLT",nullptr,nullptr,"JMP","END"},
			{"SPD","WAI","CHD","CHU","VBD","VBS","RES","VWF",nullptr,nullptr,"JVS","HLT","ARP","ARE","JMP","END"}
		};
		return op>=240 && op<256 ? names[wave][op-240] : nullptr;
	}

	bool insert(unsigned row)
	{
		if (row>=table.length || table.length>=128) return false;
		std::memmove(table.bytes+row+1,table.bytes+row,127-row);
		table.bytes[row]=0;
		++table.length;
		relocate(table,0xfe,row,1);
		relocate(other,0xfa,row,1);
		return true;
	}
	bool remove(unsigned row)
	{
		if (row>=127 || row+1>=unsigned(table.length)) return false;
		std::memmove(table.bytes+row,table.bytes+row+1,127-row);
		table.bytes[127]=0;
		--table.length;
		relocate(table,0xfe,row,-1);
		relocate(other,0xfa,row,-1);
		return true;
	}
	// G.TRN fills the gap between adjacent waveform numbers. It never
	// interpolates commands or partially changes an overfull table.
	bool transition(unsigned row)
	{
		if (!row || row>=table.length) return false;
		int from=table.bytes[row-1],to=table.bytes[row];
		if (from>=128 || to>=128) return false;
		int distance=from>to ? from-to : to-from;
		if (distance<2 || table.length+distance>129) return false;
		for (int i=1;i<distance;++i) {
			insert(row);
			table.bytes[row]=to+(from>to?i:-i);
		}
		return true;
	}
};
#endif
