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
#include <algorithm>

#ifdef MILKY_LINK
namespace {
const unsigned grids[]={1,2,3,4,6,8,16};
constexpr int lastGrid=sizeof(grids)/sizeof(*grids)-1;
}
#endif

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
			add(OutputMode,"When routed",1,route.channel && !route.midiOnly);
			add(Preset,"Preset (0 none)",128,route.preset);
			add(Suppress,"Suppress note off",1,route.suppressOff!=0);
			auto *sample=doc.getSampleEditor()->getSample();
			if (!sample || !sample->sample) add(Volume,"MIDI volume",64,route.volume());
		}
		add(InChannel,"In 0 all / 17 off",17,doc.midiInput.channel[instrument]);
		return;
	}
#if defined(MILKY_MIDI) && defined(MILKY_LINK)
	if (kind==Sync) add(Source,"Sync via",1,TrackerLink::enabled());
#endif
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
#ifdef MILKY_DESKTOP_MIDI
		add(Ports,"Virtual MIDI I/O",1,stream && stream->output);
#endif
		add(Follow,"MIDI clock in",1,stream && stream->clockIn);
		add(Divide,"Out div (0 off)",24,stream ? int(stream->divisor) : 0);
		if (!doc.getModule()->medDumps.empty()) add(Dumps,"Send MED dumps",1,doc.getModule()->sendMEDDumps);
	}
#endif
#ifdef MILKY_LINK
	if (kind!=ClockOnly) {
		// When switching from MIDI to Link, default to following. Do not
		// publish a new session until the user explicitly selects Out.
		add(Link,hasSelector() ? "Link direction" : "Ableton Link",2,
		    hasSelector() && !TrackerLink::enabled() ? int(TrackerLink::Mode::In) : int(TrackerLink::mode()));
		add(Scale,"Link tempo",2,int(TrackerLink::rate()));
		const auto t=TrackerLink::transport();
		add(Transport,"Link start/stop",1,!TrackerLink::enabled() || t.receive || t.send);
		if (kind==Sync && doc.getPlayerController()) {
			const auto &start=doc.getPlayerController()->linkLaunch;
			int grid=0;
			while (grid<lastGrid && grids[grid]!=start.quantum) ++grid;
			add(Launch,"Launch grid",lastGrid,grid);
			add(FirstBeat,"From beat (0 start)",256,start.firstBeat);
			add(LoopBeats,"Loop beats (0 off)",128,start.loopBeats);
		}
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

bool MidiPage::visible(int row) const
{
	if (kind!=Sync) return true;
#ifdef MILKY_LINK
	if ((fields[row].parameter==FirstBeat || fields[row].parameter==LoopBeats) &&
	    doc.getPlayerController()->live.connected) return false;
#endif
	if (fields[row].parameter>=Launch && fields[row].parameter<=LoopBeats)
		return linkSelected() && get(Link)==1 && get(Transport);
	if (!hasSelector()) return true;
	switch (fields[row].parameter) {
	case Source: case BeatRows: return true;
	case Link: return linkSelected();
	case Scale: case Transport: return linkSelected() && get(Link)!=0;
	default: return !linkSelected();
	}
}

int MidiPage::heightInRows() const
{
	// Both alternatives follow the selector and rows/beat. Allocate
	// enough space for the larger group without resizing a modal window.
	if (!hasSelector()) return rows;
	for (int i=0;i<rows;++i)
		if (fields[i].parameter==Link) return std::max(i,2+rows-i);
	return rows;
}

void MidiPage::build(TrackerUI &ui) const
{
	int line=0;
	for (int i=0;i<rows;++i) {
		const auto &f=fields[i];
		if (hasSelector() && f.parameter==Link) line=2;
		ui.create({choices(i)?TrackerUI::Choice:TrackerUI::Slider,i,8,24+line*17,304,15,f.label,0,&f.range});
		++line;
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
	static const char *const sources[]={"MIDI clock","Ableton Link",nullptr};
	static const char *const outputs[]={"MIDI only","Hybrid",nullptr};
	static const char *const switches[]={"Off","On",nullptr};
	static const char *const launches[]={"1 beat","2 beats","3 beats","4 beats","6 beats","8 beats","16 beats",nullptr};
	static const char *const modes[]={"Off","In","Out",nullptr};
	static const char *const rates[]={"1/2","1x","2x",nullptr};
	switch (field(row).parameter) {
	case Source: return sources;
	case OutputMode: return outputs;
	case Launch: return launches;
	case Ports: case Follow: case Transport: case Dumps: return switches;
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
	if (linkSelected() && get(Link) && displayedLink!=TrackerLink::period()) return true;
	if (kind==Sync && doc.getPlayerController() && !(displayedRange==doc.getPlayerController()->live)) return true;
#endif
	return displayedSong!=songPeriod();
}

void MidiPage::describe(char *text,unsigned size)
{
	if (kind==Instrument) {
		if (!rows) std::snprintf(text,size,"Select an instrument first.");
		else if (instrument>=63) std::snprintf(text,size,"MED output uses slots 1 to 63.");
		else std::snprintf(text,size,"Instrument %02X    In %s    Out %s",instrument+1,
			!get(InChannel)?"all":get(InChannel)==17?"off":"filtered",!get(OutChannel)?"off":get(OutputMode)?"hybrid":"MIDI");
		return;
	}
	displayedSong=songPeriod();
	const unsigned bpm=TempoReadout::hundredths(displayedSong);
#ifdef MILKY_LINK
	if (kind==Sync && doc.getPlayerController()) displayedRange=doc.getPlayerController()->live;
	if (linkSelected() && get(Link)) {
		displayedLink=TrackerLink::period();
		const bool out=get(Link)==int(TrackerLink::Mode::Out);
		const auto rate=TrackerLink::Rate(get(Scale));
		const auto period=out ? LinkClock::scaledPeriod(displayedSong,rate) : displayedLink;
		const auto linked=TempoReadout::hundredths(period);
		const auto play=out ? bpm : TempoReadout::hundredths(LinkClock::scaledPeriod(period,rate));
		if (!out && TrackerLink::mode()!=TrackerLink::Mode::In)
			std::snprintf(text,size,"Song %u.%02u BPM  Apply to join Link",bpm/100,bpm%100);
		else if (out && !LinkClock::validPeriod(period))
			std::snprintf(text,size,"Link tempo outside 20 to 999 BPM");
		else if (!period)
			std::snprintf(text,size,"Song %u.%02u BPM  Link waiting",bpm/100,bpm%100);
		else if (!out && get(Transport) && displayedRange.connected) {
			char range[40];
			if (doc.getPlayerController()->invalidLiveRange) std::snprintf(range,sizeof(range),"invalid range");
			else if (!displayedRange.length) std::snprintf(range,sizeof(range),"loop off");
			else std::snprintf(range,sizeof(range),"%g+%g",displayedRange.first/960.,displayedRange.length/960.);
			std::snprintf(text,size,"Song %u.%02u Link %u.%02u Live %s",bpm/100,bpm%100,linked/100,linked%100,range);
		}
		else std::snprintf(text,size,"Song %u.%02u Link %u.%02u Play %u.%02u",bpm/100,bpm%100,
			linked/100,linked%100,play/100,play%100);
		return;
	}
#endif
#ifdef MILKY_DESKTOP_MIDI
	if (kind!=LinkOnly && (!hasSelector() || !linkSelected()) && !get(Ports)) {
		std::snprintf(text,size,"Song %u.%02u BPM  Virtual MIDI I/O creates app ports.",bpm/100,bpm%100);
		return;
	}
#endif
	if (!rows) std::snprintf(text,size,"Sync unavailable in this build.");
	else if ((!hasSelector() || !linkSelected()) && get(Dumps)) std::snprintf(text,size,"Dumps can change device settings.");
	else std::snprintf(text,size,"Song %u.%02u BPM  %u rows/beat",bpm/100,bpm%100,
		get(BeatRows) ? unsigned(get(BeatRows)) : doc.getModule()->header.syncRows());
}

const char *MidiPage::apply()
{
	if (kind==Instrument) {
		if (!rows || instrument!=doc.getCurrentInstrumentIndex() || instrument>=doc.getNumInstruments())
			return "Select an instrument first.";
		if (changed(OutChannel) || changed(OutputMode) || changed(Preset) || changed(Suppress) || changed(Volume)) {
			auto route=doc.getModule()->header.med.midi[instrument];
			route.channel=get(OutChannel);
			route.midiOnly=route.channel && !get(OutputMode);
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
#ifdef MILKY_LINK
	auto launch=player->linkLaunch;
	const bool following=kind==Sync && linkSelected() && get(Link)==int(TrackerLink::Mode::In) && get(Transport);
	if (following) {
		launch.quantum=grids[get(Launch)];
		launch.firstBeat=get(FirstBeat);
		launch.loopBeats=get(LoopBeats);
		if (!player->live.connected && !player->linkRegion(launch,get(BeatRows),
		    LinkClock::resolution(TrackerLink::Rate(get(Scale)),false)))
			return "Choose whole rows within the song for the Link range.";
	}
#endif
	// Only the selected clock can drive playback. Keep virtual ports open
	// for instrument notes when switching from MIDI clock to Link.
#ifdef MILKY_MIDI
	auto *stream=player->midiStream();
	if (kind!=LinkOnly && !stream) return "No MIDI stream available.";
	const bool midi=kind!=LinkOnly && (!hasSelector() || !linkSelected());
	const bool follow=midi && get(Follow);
	const unsigned divide=midi ? get(Divide) : 0;
#ifdef MILKY_DESKTOP_MIDI
	if (midi && !get(Ports) && (get(Dumps) || follow || divide))
		return "Enable virtual MIDI I/O first.";
#else
	if (midi && get(Dumps) && !stream->output) return "MED dumps require MIDIOUT.";
#endif
#ifdef MILKY_LINK
	if (hasSelector() && midi && TrackerLink::enabled()) {
		if (const char *error=TrackerLink::configure(*player,TrackerLink::Mode::Off,{},TrackerLink::Rate::Normal))
			return error;
	}
#endif
	if ((midi && (changed(Ports) || changed(Follow) || changed(Divide))) ||
	    (changed(Source) && !midi && (stream->clockIn || stream->divisor))) {
#ifdef MILKY_DESKTOP_MIDI
		if (const char *error=DesktopMIDI::configure(*player,midi ? get(Ports)!=0 : stream->output.load()!=0,
		                                             follow,divide)) return error;
#else
		if (!AmigaMIDI::configure(*player,follow,divide)) return "Check MIDIIN and MIDIOUT.";
#endif
	}
	if (midi) doc.getModule()->sendMEDDumps=get(Dumps);
#endif
#ifdef MILKY_LINK
	if (kind!=ClockOnly && linkSelected() &&
	    (changed(Source) || changed(Link) || changed(Scale) || changed(Transport) || (get(Link) && changed(BeatRows)))) {
		const auto mode=TrackerLink::Mode(get(Link));
		const bool sync=get(Transport);
		if (const char *error=TrackerLink::configure(*player,mode,
			{sync && mode==TrackerLink::Mode::In,sync && mode==TrackerLink::Mode::Out},
			TrackerLink::Rate(get(Scale)),get(BeatRows))) return error;
	}
	if (following) player->linkLaunch=launch;
#endif
	if (player->midiStream()) player->midiStream()->rowsPerBeat=get(BeatRows);
	return nullptr;
}
