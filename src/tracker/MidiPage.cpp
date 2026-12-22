#include "MidiPage.h"
#include "ModuleEditor.h"
#include "PlayerController.h"
#include "SampleEditor.h"
#include "MidiStream.h"
#include "XModule.h"
#ifdef MILKY_LINK
#include "TrackerLink.h"
#endif
#ifdef MILKY_CAMD
#include "amiga/AmigaMIDI.h"
#elif defined(MILKY_DESKTOP_MIDI)
#include "DesktopMIDI.h"
#endif
#include <cstdio>

void MidiPage::add(Parameter p,const char *label,int max,int value)
{
	fields[rows++]={p,label,{0,max,value},value};
}

MidiPage::MidiPage(ModuleEditor &editor,Kind page)
	:doc(editor),kind(page),instrument(editor.getCurrentInstrumentIndex())
{
	if (kind==Instrument) {
		if (instrument<0 || instrument>=doc.getNumInstruments()) return;
		if (instrument<63) {
			const auto &route=doc.getModule()->header.med.midi[instrument];
			add(OutChannel,"Out channel (0 off)",16,route.channel);
			add(Preset,"Preset (0 none)",128,route.preset);
			add(Suppress,"Suppress note off",1,route.suppressOff!=0);
			auto *sample=doc.getSampleEditor()->getSample();
			if (!sample || !sample->sample) add(Volume,"MIDI volume",64,route.volume());
		}
		add(InChannel,"In 0 all / 17 off",17,doc.midiInput.channel[instrument]);
		return;
	}
#ifdef MILKY_MIDI
	if (kind!=LinkOnly) {
		auto *player=doc.getPlayerController();
		auto *stream=player ? player->midiStream() : nullptr;
		add(Follow,"MIDI clock in",1,stream && stream->clockIn);
		add(Divide,"Out div (0 off)",24,stream ? int(stream->divisor) : 0);
#ifdef MILKY_DESKTOP_MIDI
		add(Ports,"MIDI ports",1,stream && stream->output);
#endif
		if (!doc.getModule()->medDumps.empty()) add(Dumps,"Send MED dumps",1,doc.getModule()->sendMEDDumps);
	}
#endif
#ifdef MILKY_LINK
	if (kind!=ClockOnly) {
		add(Link,"Ableton Link",1,TrackerLink::enabled());
		add(Receive,"Link start/stop in",1,TrackerLink::transport().receive);
		add(Tempo,"Send BPM (0 keep)",999,0);
		add(Send,"Link start/stop out",1,TrackerLink::transport().send);
		add(Create,"Create session",1,TrackerLink::participating());
	}
#endif
}

const char *MidiPage::title() const
{
	if (kind==Instrument) return "Instrument MIDI";
#ifdef MILKY_LINK
	return "MIDI sync / Ableton Link";
#else
	return "MIDI sync";
#endif
}

void MidiPage::build(TrackerUI &ui) const
{
	for (int i=0;i<rows;++i) {
		const auto &f=fields[i];
		ui.create({TrackerUI::Slider,i,8,24+i*17,304,15,f.label,0,&f.range});
	}
}

void MidiPage::change(int i,int value)
{
	if (i>=0 && i<rows && value>=0 && value<=fields[i].range.max) fields[i].value=value;
}

int MidiPage::get(Parameter p) const
{
	for (int i=0;i<rows;++i) if (fields[i].parameter==p) return fields[i].value;
	return 0;
}

bool MidiPage::changed(Parameter p) const
{
	for (int i=0;i<rows;++i) if (fields[i].parameter==p) return fields[i].value!=fields[i].range.initial;
	return false;
}

#ifdef MILKY_LINK
unsigned MidiPage::linkRate() const
{
	if (get(Tempo) || !get(Create) || TrackerLink::participating()) return get(Tempo);
	const int bpm=doc.getSongBPM();
	return bpm>=20 && bpm<=999 ? bpm : 125;
}
#endif

bool MidiPage::statusChanged() const
{
#ifdef MILKY_LINK
	return get(Link) && (displayedBpm!=TrackerLink::bpm() || displayedPeers!=TrackerLink::peers());
#else
	return false;
#endif
}

void MidiPage::describe(char *text,unsigned size)
{
	if (kind==Instrument) {
		if (!rows) std::snprintf(text,size,"Select an instrument first.");
		else if (instrument>=63) std::snprintf(text,size,"MED output uses slots 1 to 63.");
		else std::snprintf(text,size,"Instrument %02X    In %s    Out %s",instrument+1,
			!get(InChannel)?"all":get(InChannel)==17?"off":"filtered",get(OutChannel)?"on":"off");
		return;
	}
#ifdef MILKY_LINK
	if (get(Link)) {
		displayedBpm=TrackerLink::bpm();
		displayedPeers=TrackerLink::peers();
		if (get(Follow)) std::snprintf(text,size,"Choose one clock source.");
		else if (get(Create) && !TrackerLink::participating())
			std::snprintf(text,size,"Start session at %u BPM",linkRate());
		else if (!displayedBpm) std::snprintf(text,size,"Follow Link / waiting for tempo");
		else std::snprintf(text,size,"Link %u BPM / %u peers",displayedBpm,displayedPeers);
		return;
	}
#endif
	if (!rows) std::snprintf(text,size,"Sync unavailable in this build.");
	else if (get(Dumps)) std::snprintf(text,size,"Dumps can change device settings.");
	else if (kind==LinkOnly) std::snprintf(text,size,"Link off");
	else std::snprintf(text,size,"Clock in %s / out %s",get(Follow)?"on":"off",
		!get(Divide)?"off":get(Divide)==1?"normal":get(Divide)==2?"half speed":"divided");
}

const char *MidiPage::apply()
{
	if (kind==Instrument) {
		if (!rows || instrument!=doc.getCurrentInstrumentIndex() || instrument>=doc.getNumInstruments())
			return "Select an instrument first.";
		if (changed(OutChannel) || changed(Preset) || changed(Suppress) || changed(Volume)) {
			auto route=doc.getModule()->header.med.midi[instrument];
			route.channel=get(OutChannel);
			route.preset=get(Preset);
			route.suppressOff=get(Suppress);
			if (changed(Volume)) route.volumePlusOne=get(Volume)+1;
			if (!doc.setMidiRoute(instrument,route)) return "Invalid MIDI route.";
		}
		doc.midiInput.channel[instrument]=get(InChannel);
		return nullptr;
	}
	auto *player=doc.getPlayerController();
	if (!player) return "No player attached.";
	if (get(Follow) && get(Link)) return "Choose MIDI clock or Link input.";
#ifdef MILKY_MIDI
	auto *stream=player->midiStream();
	if (kind!=LinkOnly && !stream) return "No MIDI stream available.";
#ifdef MILKY_DESKTOP_MIDI
	if (!get(Ports) && (get(Dumps) || get(Follow) || get(Divide))) return "Enable MIDI ports first.";
#else
	if (get(Dumps) && !stream->output) return "MED dumps require MIDIOUT.";
#endif
#ifdef MILKY_LINK
	// Relinquish the old clock before asking the other adapter to take over.
	if (kind==Sync && get(Follow) && stream->linkIn)
		if (const char *error=TrackerLink::configure(*player,false,{},false,0)) return error;
#endif
	if (changed(Ports) || changed(Follow) || changed(Divide)) {
#ifdef MILKY_DESKTOP_MIDI
		if (const char *error=DesktopMIDI::configure(*player,get(Ports),get(Follow),get(Divide))) return error;
#else
		if (!AmigaMIDI::configure(*player,get(Follow),get(Divide))) return "Check MIDIIN and MIDIOUT.";
#endif
	}
	if (kind!=LinkOnly) doc.getModule()->sendMEDDumps=get(Dumps);
#endif
#ifdef MILKY_LINK
	if (kind!=ClockOnly && (get(Link)!=TrackerLink::enabled() || changed(Create) ||
		changed(Receive) || changed(Send) || get(Tempo)))
		return TrackerLink::configure(*player,get(Link),{get(Receive)!=0,get(Send)!=0},get(Create),linkRate());
#endif
	return nullptr;
}
