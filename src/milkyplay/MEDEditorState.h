// MED data that cannot travel through the editor's temporary XM file.
#ifndef MILKYPLAY_MED_EDITOR_STATE_H
#define MILKYPLAY_MED_EDITOR_STATE_H

#include "XModule.h"
#include <vector>

class MEDEditorState
{
	struct Jump
	{
		mp_uword pattern, row;
		mp_ubyte channel, position;
	};
	std::vector<Jump> jumps;
	mp_ubyte gain[64], pan[64], rowsPerBeat;
	mp_uword bpm,speed;
	MEDSettings settings;
	mp_ubyte widths[256];
	std::unique_ptr<MEDBank> bank;

public:
	void capture(XModule &module)
	{
		settings=module.header.med;
		memset(widths,0,sizeof(widths));
		rowsPerBeat=module.header.medRowsPerBeat;
		bpm=module.header.medBPM;
		speed=module.header.speed;
		memcpy(gain,module.header.trackGain,sizeof(gain));
		memcpy(pan,module.header.pan,sizeof(pan));
		jumps.clear();
		for (unsigned i=0; i<module.header.patnum; ++i)
		{
			const TXMPattern &p=module.phead[i];
			if (i<256) widths[i]=p.medTracks;
			if (!p.patternData) continue;
			const mp_ubyte *slot=p.patternData;
			for (unsigned r=0; r<p.rows; ++r)
			for (unsigned c=0; c<p.channum; ++c,slot+=2+p.effnum*2)
				for (unsigned j=0; j<p.effnum; ++j)
					if (slot[2+j*2]==XModule::MEDSynthJump)
						jumps.push_back({mp_uword(i),mp_uword(r),mp_ubyte(c),slot[3+j*2]});
		}
		bank.swap(module.medBank);
	}

	void restore(XModule &module)
	{
		module.header.flags |= XModule::MODULE_MEDTIMING;
		module.header.med=settings;
		for (unsigned i=0; i<module.header.patnum && i<256; ++i)
			module.phead[i].medTracks=widths[i];
		module.header.medRowsPerBeat=rowsPerBeat;
		module.header.medBPM=bpm;
		module.header.speed=speed;
		memcpy(module.header.trackGain,gain,sizeof(gain));
		memcpy(module.header.pan,pan,sizeof(pan));
		for (unsigned i=0; i<module.header.smpnum; ++i)
			module.smp[i].flags &= ~2; // MED panning belongs to tracks
		module.medBank.swap(bank);
		if (module.medBank) module.medBank->bindSamples(module);

		for (const Jump &jump : jumps)
		{
			if (jump.pattern>=module.header.patnum) continue;
			TXMPattern &p=module.phead[jump.pattern];
			if (!p.patternData || jump.row>=p.rows || jump.channel>=p.channum || !p.effnum) continue;
			mp_ubyte *slot=p.patternData+(jump.row*p.channum+jump.channel)*(2+p.effnum*2);
			// The last pair is the effect column. The first is XM volume.
			if (!slot[p.effnum*2])
			{
				slot[p.effnum*2]=XModule::MEDSynthJump;
				slot[p.effnum*2+1]=jump.position;
			}
		}
	}
};

#endif
