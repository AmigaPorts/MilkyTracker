// MED data that cannot travel through the editor's temporary XM file.
#ifndef MILKYPLAY_MED_EDITOR_STATE_H
#define MILKYPLAY_MED_EDITOR_STATE_H

#include "XModule.h"
#include "MEDEffect.h"
#include <vector>

class MEDEditorState
{
	struct Command
	{
		mp_uword pattern, row;
		mp_ubyte channel, effect, operand, firstEffect, firstOperand;
	};
	std::vector<Command> commands;
	mp_ubyte gain[64], pan[64], rowsPerBeat;
	mp_uword bpm,speed,mainVolume;
	MEDSettings settings;
	std::unique_ptr<char[]> annotation;
	mp_uint32 annotationBytes=0;
	mp_ubyte widths[256];
	std::unique_ptr<MEDBank> bank;
	std::vector<XModule::MEDMask> highlights;
	std::vector<MEDMidiDump> dumps;

public:
	void capture(XModule &module)
	{
		settings=module.header.med;
		annotation.reset(module.message);
		annotationBytes=module.messageBytesAlloc;
		module.message=NULL;
		module.messageBytesAlloc=0;
		memset(widths,0,sizeof(widths));
		rowsPerBeat=module.header.medRowsPerBeat;
		bpm=module.header.medBPM;
		speed=module.header.speed;
		mainVolume=module.header.mainvol;
		memcpy(gain,module.header.trackGain,sizeof(gain));
		memcpy(pan,module.header.pan,sizeof(pan));
		commands.clear();
		for (unsigned i=0; i<module.header.patnum; ++i)
		{
			const TXMPattern &p=module.phead[i];
			if (i<256) widths[i]=p.medTracks;
			if (!p.patternData) continue;
			const mp_ubyte *slot=p.patternData;
			for (unsigned r=0; r<p.rows; ++r)
			for (unsigned c=0; c<p.channum; ++c,slot+=2+p.effnum*2)
			{
				// SoundStudio can put e.g. controller selection and value on
				// the same row. Keep their order across the two editor columns.
				if (p.effnum==2 && (slot[2] || slot[3]) && (slot[4] || slot[5]) &&
				    (MEDEffect::stored(slot[2]) || MEDEffect::stored(slot[4]))) {
					commands.push_back({mp_uword(i),mp_uword(r),mp_ubyte(c),slot[4],slot[5],slot[2],slot[3]});
					continue;
				}
				for (unsigned j=0; j<p.effnum; ++j)
					if (MEDEffect::stored(slot[2+j*2]) || slot[2+j*2]==XModule::MEDSynthJump || slot[2+j*2]==XModule::MEDTempo)
						commands.push_back({mp_uword(i),mp_uword(r),mp_ubyte(c),slot[2+j*2],slot[3+j*2],0,0});
			}
		}
		bank.swap(module.medBank);
		highlights.swap(module.medHighlights);
		dumps.swap(module.medDumps);
	}

	void restore(XModule &module)
	{
		module.header.flags |= XModule::MODULE_MEDTIMING;
		module.header.med=settings;
		delete[] module.message;
		module.message=annotation.release();
		module.messageBytesAlloc=annotationBytes;
		for (unsigned i=0; i<module.header.patnum && i<256; ++i)
			module.phead[i].medTracks=widths[i];
		module.header.medRowsPerBeat=rowsPerBeat;
		module.header.medBPM=bpm;
		module.header.speed=speed;
		module.header.mainvol=mainVolume;
		memcpy(module.header.trackGain,gain,sizeof(gain));
		memcpy(module.header.pan,pan,sizeof(pan));
		for (unsigned i=0; i<module.header.smpnum; ++i)
			module.smp[i].flags &= ~2; // MED panning belongs to tracks
		module.medBank.swap(bank);
		module.medHighlights.swap(highlights);
		module.medDumps.swap(dumps);
		if (module.medBank) module.medBank->bindSamples(module);

		for (const Command &cmd : commands)
		{
			if (cmd.pattern>=module.header.patnum) continue;
			TXMPattern &p=module.phead[cmd.pattern];
			if (!p.patternData || cmd.row>=p.rows || cmd.channel>=p.channum || !p.effnum) continue;
			mp_ubyte *slot=p.patternData+(cmd.row*p.channum+cmd.channel)*(2+p.effnum*2);
			// The last pair is the effect column. The first is XM volume.
			mp_ubyte *fx=slot+p.effnum*2;
			if (p.effnum==2 && (cmd.firstEffect || cmd.firstOperand)) {
				slot[2]=cmd.firstEffect;
				slot[3]=cmd.firstOperand;
			} else if (cmd.effect==XModule::MEDTempo) {
				// Replace only the Fxx that the temporary XM actually carried.
				if ((fx[0]!=15 && fx[0]!=0x16) || fx[1]!=module.header.medXMTempo(cmd.operand)) continue;
			} else if (fx[0]) continue;
			fx[0]=cmd.effect;
			fx[1]=cmd.operand;
		}
	}
};

#endif
