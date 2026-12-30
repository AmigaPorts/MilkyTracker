#ifndef MILKY_COMPACT_PLAYBACK_H
#define MILKY_COMPACT_PLAYBACK_H

#include "ClassicMeters.h"
#include "MasterMixer.h"
#include "PlayerSTD.h"
#include <memory>

struct CompactTracker;

// The GadTools editor keeps its editable MOD bytes for lossless saves.
// Load that document through the normal loaders when starting playback.
// Other formats already have a MilkyPlay document and need no conversion.
class CompactPlayback {
	std::unique_ptr<XModule> edited;
	XModule *module=nullptr;
	NoteEvents notes;
	std::unique_ptr<PlayerSTD> player;
	MasterMixer mixer;
	unsigned lastDecay=0;
	bool prepare(const CompactTracker &editor,bool preview);
public:
	explicit CompactPlayback(AudioDriverInterface *driver=nullptr);
	~CompactPlayback();
	TrackerActions::ClassicMeters meters;
	bool start(const CompactTracker &editor);
	bool audition(const CompactTracker &editor,bool range);
	void stop();
	void tempo(const CompactTracker &editor);
	void mute(const CompactTracker &editor,int ch);
	void volume(const CompactTracker &editor,int ch);
	bool update(CompactTracker &editor,unsigned milliseconds);
	const TXMSample *scope(int ch,TPlayerChannelInfo &info) const;
};
#endif
