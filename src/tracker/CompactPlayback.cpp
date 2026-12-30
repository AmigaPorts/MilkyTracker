#include "CompactPlayback.h"
#include "CompactTracker.h"
#include "XMFile.h"

namespace {
// In-memory, read-only view of the current edit, including unsaved PCM.
class EditorFile : public XMFileBase {
	const CompactMOD &song;
	mp_uint32 offset=0;
public:
	explicit EditorFile(const CompactMOD &mod) : song(mod) {}
	mp_sint32 read(void *ptr,mp_sint32 bytes,mp_sint32 count) override {
		if (bytes<=0 || count<=0 || offset>=size()) return 0;
		const unsigned available=(size()-offset)/bytes;
		const unsigned n=(unsigned(count)<available ? count : available)*bytes;
		std::memcpy(ptr,song.bytes+offset,n);
		offset+=n;
		return n;
	}
	mp_sint32 write(const void*,mp_sint32,mp_sint32) override { return 0; }
	void seek(mp_uint32 position,SeekOffsetTypes origin) override {
		offset=position+(origin==SeekOffsetTypeCurrent ? offset : origin==SeekOffsetTypeEnd ? size() : 0);
	}
	mp_uint32 pos() override { return offset; }
	mp_uint32 size() override { return song.size; }
	const SYSCHAR *getFileName() override { static const SYSCHAR name[]={'e','d','i','t','o','r','.','m','o','d',0}; return name; }
	const char *getFileNameASCII() override { return "editor.mod"; }
	bool isOpen() override { return song.bytes!=nullptr; }
	bool isOpenForWriting() override { return false; }
};
}

CompactPlayback::CompactPlayback(AudioDriverInterface *driver) : mixer(22050,512,1,driver) {}
CompactPlayback::~CompactPlayback() { stop(); }

void CompactPlayback::stop()
{
	// Stop the driver before releasing any data reachable from its interrupt.
	if (player) {
		mixer.stop();
		mixer.removeDevice(player.get());
		player->stopPlaying();
		player.reset();
	}
	mixer.closeAudioDevice();
	notes.discard();
	meters=TrackerActions::ClassicMeters();
	module=nullptr;
	edited.reset();
}

bool CompactPlayback::prepare(const CompactTracker &e,bool preview)
{
	stop();
	module=e.imported.get();
	if (!module) {
		EditorFile file(e.song);
		edited.reset(new(std::nothrow) XModule(XModule::Storage::Playback));
		if (!edited || edited->loadModule(file)!=MP_OK) { edited.reset(); return false; }
		module=edited.get();
		module->header.med.playTranspose=e.transpose.amount;
		module->header.speed=e.bpm;
		module->header.tempo=e.speed;
	}
	auto &h=module->header;
	if (unsigned(e.order)>=h.ordnum || mixer.openAudioDevice()<0) return false;
	player.reset(new PlayerSTD(mixer.getSampleRate(),nullptr,h.channum,mixer.getBufferSize()));
	player->setNoteEvents(&notes);
	player->setEnvelopeTracking(false);
	player->setPlayMode((h.flags&XModule::MODULE_MEDTIMING) && h.med.channels ?
		PlayerBase::PlayMode_OctaMED4 : PlayerBase::PlayMode_FastTracker2);
	if (player->startPlaying(module,true,e.order,e.row,-1,nullptr,preview,
	                         e.loop ? h.ord[e.order] : -1)<0) return false;
	if (!preview) {
		for (int ch=0;ch<e.channels() && ch<16;++ch) { mute(e,ch); volume(e,ch); }
		if (e.imported && (e.bpm!=h.speed || e.speed!=h.tempo)) tempo(e);
	}
	lastDecay=0;
	return mixer.addDevice(player.get());
}

bool CompactPlayback::start(const CompactTracker &e)
{
	if (prepare(e,false) && mixer.start()==MP_OK) return true;
	stop();
	return false;
}

bool CompactPlayback::audition(const CompactTracker &e,bool range)
{
	const auto &v=e.sample.graph();
	if (!v.length || e.imported || !prepare(e,true)) { stop(); return false; }
	const int first=range ? v.start : v.offset;
	const int end=range ? v.end+1 : v.offset+v.span;
	const int index=module->instr[e.instrument-1].snum[0];
	if (index>=0 && index<module->header.smpnum && end>first) {
		player->previewSample(0,&module->smp[index],0,first,end,v.pitch);
		if (mixer.start()==MP_OK) return true;
	}
	stop();
	return false;
}

void CompactPlayback::tempo(const CompactTracker &e)
{
	if (!player) return;
	player->setTempo(e.bpm);
	player->setSpeed(e.speed);
}

void CompactPlayback::mute(const CompactTracker &e,int ch)
{
	if (player && ch>=0 && ch<16 && ch<module->header.channum)
		player->muteChannel(ch,e.muted&(1u<<ch));
}

void CompactPlayback::volume(const CompactTracker &e,int ch)
{
	if (!player || ch<0 || ch>=16 || ch>=module->header.channum) return;
	if (module->header.trackVolume(ch)!=e.volume.levels[ch]) {
		module->header.trackGain[ch]=e.volume.levels[ch]+1;
		player->resetTrackVolume(ch);
	}
	if (!ch) {
		const auto master=module->header.mainvol;
		player->setSongMainVolume(XModule::vol255to64(master)==e.volume.master ?
		                          master : XModule::vol64to255(e.volume.master));
	}
}

bool CompactPlayback::update(CompactTracker &e,unsigned milliseconds)
{
	if (!player || player->hasSongHalted()) { e.playing=false; return true; }
	mp_sint32 order,row;
	player->getPosition(order,row);
	const int bpm=player->getTempo(),speed=player->getSpeed();
	const bool changed=order!=e.order || row!=e.row || bpm!=e.bpm || speed!=e.speed;
	if (unsigned(order)<e.orders() && row>=0 && row<e.rows(order)) {
		e.order=order;
		e.row=row;
	}
	if (bpm>0) e.bpm=bpm;
	if (speed>0) e.speed=speed;
	const auto &h=module->header;
	const int offset=(h.flags&XModule::MODULE_MEDTIMING) ? h.med.noteOffset : 36;
	return meters.advance(notes,milliseconds,lastDecay,offset+h.med.playTranspose,0,false,
	                      e.options.effects[0],false) || changed;
}

const TXMSample *CompactPlayback::scope(int ch,TPlayerChannelInfo &info) const
{
	if (!player || ch>=module->header.channum || !player->isChannelPlaying(ch) ||
	    !player->grabChannelInfo(ch,info) || !info.instrument || info.instrument>module->header.insnum)
		return nullptr;
	const auto &ins=module->instr[info.instrument-1];
	const int sample=ins.snum[info.note && info.note<=120 ? info.note-1 : 0];
	return sample>=0 && sample<module->header.smpnum ? &module->smp[sample] : nullptr;
}
