#include "MidiPage.h"
#include "TempoReadout.h"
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
#if defined(MILKY_MIDI) || defined(MILKY_LINK)
	if (auto *player=doc.getPlayerController()) {
		auto *stream=player->midiStream();
		add(BeatRows,"Rows/beat (0 auto)",32,stream ? int(stream->rowsPerBeat.load()) : 0);
	}
#endif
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
		add(Link,"Ableton Link",2,int(TrackerLink::mode()));
		add(Scale,"Link tempo",2,int(TrackerLink::rate()));
		const auto t=TrackerLink::transport();
		add(Transport,"Link start/stop",1,!TrackerLink::enabled() || t.receive || t.send);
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
		ui.create({choices(i)?TrackerUI::Choice:TrackerUI::Slider,i,8,24+i*17,304,15,f.label,0,&f.range});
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

const char *const *MidiPage::choices(int row) const
{
	static const char *const modes[]={"Off","In","Out",nullptr};
	static const char *const rates[]={"1/2","1x","2x",nullptr};
	switch (field(row).parameter) {
	case Link: return modes;
	case Scale: return rates;
	default: return nullptr;
	}
}

unsigned MidiPage::songPeriod() const
{
	auto *player=doc.getPlayerController();
	return player ? player->songPeriod(get(BeatRows)) : 0;
}

bool MidiPage::statusChanged() const
{
	if (kind==Instrument) return false;
#ifdef MILKY_LINK
	if (get(Link) && displayedLink!=TrackerLink::period()) return true;
#endif
	return displayedSong!=songPeriod();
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
	displayedSong=songPeriod();
	const unsigned bpm=TempoReadout::hundredths(displayedSong);
#ifdef MILKY_LINK
	if (get(Link)) {
		displayedLink=TrackerLink::period();
		const bool out=get(Link)==int(TrackerLink::Mode::Out);
		const auto rate=TrackerLink::Rate(get(Scale));
		const auto period=out ? LinkClock::scaledPeriod(displayedSong,rate) : displayedLink;
		const auto linked=TempoReadout::hundredths(period);
		const auto play=out ? bpm : TempoReadout::hundredths(LinkClock::scaledPeriod(period,rate));
		if (get(Follow)) std::snprintf(text,size,"Choose one clock source.");
		else if (out && !LinkClock::validPeriod(period))
			std::snprintf(text,size,"Link tempo outside 20 to 999 BPM");
		else if (!period)
			std::snprintf(text,size,"Song %u.%02u BPM  Link waiting",bpm/100,bpm%100);
		else std::snprintf(text,size,"Song %u.%02u Link %u.%02u Play %u.%02u",bpm/100,bpm%100,
			linked/100,linked%100,play/100,play%100);
		return;
	}
#endif
	if (!rows) std::snprintf(text,size,"Sync unavailable in this build.");
	else if (get(Dumps)) std::snprintf(text,size,"Dumps can change device settings.");
	else std::snprintf(text,size,"Song %u.%02u BPM  %u rows/beat",bpm/100,bpm%100,
		get(BeatRows) ? unsigned(get(BeatRows)) : doc.getModule()->header.syncRows());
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
		if (const char *error=TrackerLink::configure(*player,TrackerLink::Mode::Off,{},TrackerLink::Rate::Normal)) return error;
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
	if (kind!=ClockOnly && (changed(Link) || changed(Scale) || changed(Transport) || (get(Link) && changed(BeatRows)))) {
		const auto mode=TrackerLink::Mode(get(Link));
		const bool sync=get(Transport);
		if (const char *error=TrackerLink::configure(*player,mode,
			{sync && mode==TrackerLink::Mode::In,sync && mode==TrackerLink::Mode::Out},
			TrackerLink::Rate(get(Scale)),get(BeatRows))) return error;
	}
#endif
	if (player->midiStream()) player->midiStream()->rowsPerBeat=get(BeatRows);
	return nullptr;
}
