// Application-thread controller for the native backend. The document, pattern
// editor and audio engine are shared with the desktop tracker.
#include "MUIInterface.h"
#include "MEDShortcuts.h"
#include "ClassicPreferences.h"
#include "NoteEvents.h"
#ifdef MILKY_LINK
#include "TrackerLink.h"
#endif
#ifdef MILKY_CAMD
#include "AmigaMIDI.h"
#endif
#include "TrackerUI.h"
#include "ModuleEditor.h"
#include "MEDSongList.h"
#include "BlockEditor.h"
#include "MEDKeyEditor.h"
#include "MEDMappedCell.h"
#include "MEDChordEntry.h"
#include "MEDWaveBank.h"
#include "MEDTranspose.h"
#include "MEDRange.h"
#include "TrackerSettingsDatabase.h"
#include "PPSystem.h"
#include "PlayerMaster.h"
#include "PatternEditor.h"
#include "SampleEditor.h"
#include "SampleLoaderGeneric.h"
#include "SongLengthEstimator.h"
#include "PatternTools.h"
#include "MEDEffect.h"
#include "XMFile.h"
#include "version.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <utility>
#include <initializer_list>
#ifndef MILKY_AMIGA_PPC
#include "../../milkyplay/drivers/amiga/AudioDriver_Amiga.h"
#endif

namespace {
void cell(char *out, const mp_ubyte *slot, unsigned effects, bool classic, bool med, bool decimal)
{
	char note[4]="---";
	if (slot[0] && slot[0]<PatternTools::getNoteOffNote())
		PatternTools::getNoteName(note,med && slot[0]>24 ? slot[0]-24 : slot[0]);
	else if (slot[0]) strcpy(note,"OFF");
	int command=0, param=0;
	for (unsigned j=0; j<effects; ++j) {
		int e=slot[2+j*2], v=slot[3+j*2];
		if (!e && !v) continue;
		if (e==XModule::MEDSynthJump) { command=classic?14:32; param=v; }
		else if (classic && e==MEDEffect::Dump) { command=0x10; param=v; }
		else if (classic && e==0x30 && v<=1) { command=15; param=0xf9-v; }
		else if (e==0x1c) { command=9; param=v; }
		else if (e==0x0c) { command=12; param=(v*64+127)/255; }
		else {
			PatternTools::convertEffectsToFT2(e,v);
			command=e;
			param=v;
		}
	}
	if (decimal && command==12) param=(param/10)*16+param%10;
	const int number=slot[1];
	if (!classic) {
		// The standard editor uses hexadecimal instrument numbers and a
		// one-character effect column. The classic editor uses MED notation.
		static const char digits[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
		memcpy(out,slot[0]?note:"...",3);
		out[3]=' ';
		out[4]=number?digits[number>>4]:'.';
		out[5]=number?digits[number&15]:'.';
		out[6]=' ';
		out[7]=command || param ? digits[command>=0 && command<36 ? command : 0] : '.';
		out[8]=command || param ? digits[(param>>4)&15] : '.';
		out[9]=command || param ? digits[param&15] : '.';
		return;
	}
	// MED uses a five-bit digit and a leading 1 for instruments 32–63.
	// Use the last blank in the same field for larger tracker numbers.
	using MUIInterface::ClassicGrid;
	if (!slot[0] && number) note[1]='|';
	snprintf(out,10,"%.3s%c%c%02X%02X",note,number<32?' ':ClassicGrid::instrumentDigit(number>>5),
	         ClassicGrid::instrumentDigit(number),command&255,param&255);
}
}

namespace MUIInterface {
namespace {
struct SongFormat {
	Action action;
	const char *extension;
	ModuleEditor::ModSaveTypes type;
};

static const SongFormat &songFormatFor(const char *name)
{
	static const SongFormat formats[]={
		{FormatXM,".xm",ModuleEditor::ModSaveTypeXM},
		{FormatMED,".med",ModuleEditor::ModSaveTypeMED},
		{FormatMOD,".mod",ModuleEditor::ModSaveTypeMOD},
		{FormatTMM,".tmm",ModuleEditor::ModSaveTypeTMM}
	};
	const Action selected=saveFormat();
	const char *ext=strrchr(name,'.');
	for (const auto &format:formats) {
		if (selected==format.action || (selected==None && ext && !strcasecmp(ext,format.extension)))
			return format;
	}
	return formats[0];
}

#ifdef MILKY_MUI_OCTAMED
#include "MUILiveSynthController.inc"
#endif

class Session
{
	std::unique_ptr<ModuleEditor> editor;
	NoteEvents notes;
	void mapFunction(MEDInputMap::Function fn)
	{
		static const Action actions[]={
			None,Play,PlayBlock,ContinueSong,ContinueBlock,Stop,
			CursorUp,CursorDown,FieldLeft,FieldRight,CursorLeft,CursorRight,
			PrevBlock,NextBlock,ToggleEntry,AutoSpace,EraseNoteInstrument,HoldNote,
			PrevInstrument,NextInstrument,ToggleChord,RowStart,RowLast
		};
		static_assert(sizeof(actions)/sizeof(*actions)==MEDInputMap::LastRow+1,"Map command count");
		chordEntry.cancel();
		if (!isClassic() && (fn==MEDInputMap::Left || fn==MEDInputMap::Right)) {
			auto &pos=editor->getPatternEditor()->getCursor();
			int inner=pos.inner+(fn==MEDInputMap::Left ? -1 : 1);
			if (inner<0 || inner>7) {
				int before=pos.channel;
				command(inner<0 ? CursorLeft : CursorRight);
				if (pos.channel==before) return;
			}
			pos.inner=(inner+8)%8;
			return;
		}
		command(actions[fn]);
	}

	bool mappedInput(int key,int pitch,int volume,int source,bool preview)
	{
		const auto *binding=editor->inputMap.lookup(key);
		if (!binding) return false;
		if (binding->function!=MEDInputMap::Note) {
			mapFunction(binding->function);
			return true;
		}
		const bool midi=source>=MEDChordEntry::MidiBase;
		auto &edit=*editor->getPatternEditor();
		const auto &header=editor->getModule()->header;
		const int track=edit.getCursor().channel,row=edit.getCursor().row;
		if (track<0 || track>=int(editor->getNumChannels())) return true;
		int note=MEDMappedCell::pitch(header,*binding,key,pitch);
		int ins=editor->getCurrentInstrumentIndex()+1;
		if (binding->keep[1]!=63) ins=binding->merge(1,ins)&63;
		if (note && ins>0 && ins<=editor->getNumInstruments()) {
#ifdef MILKY_CAMD
			if (midi) rememberMidiKey(key,track,ins);
#endif
			if (!midi) previewChannel=preview ? track : -1;
			player->playNote(track,note,ins,volume);
		}
		const bool live=recording && player->isPlayingPattern();
		if (entry && (!player->isPlaying() || live) && edit.getNumRows()) {
			bool written=edit.editPattern([&](TXMPattern &p) {
				return MEDMappedCell::write(header,p,track,row,*binding,note,ins);
			});
			if (written && !live) advanceNote(source);
		}
		return true;
	}
#ifdef MILKY_CAMD
	// One preview per track. A new note on the same track takes ownership
	// so a late note-off cannot cut its replacement.
	struct MidiPreview { unsigned char track,instrument; };
	MidiPreview previews[MEDInputMap::Keys]={};

	void releasePreview(MidiPreview &voice)
	{
		if (voice.instrument && voice.track<editor->getNumChannels())
			player->playNote(voice.track,PatternTools::getNoteOffNote(),voice.instrument);
		voice.instrument=0;
	}
	void rememberMidiKey(int key,int track,int ins)
	{
		for (auto &voice:previews) {
			if (!voice.instrument) continue;
			if (voice.track==track) voice.instrument=0;
			else if (!chord || &voice==&previews[key]) releasePreview(voice);
		}
		previews[key]={static_cast<unsigned char>(track),static_cast<unsigned char>(ins)};
	}
	void midiInput(int key,int volume)
	{
		if (unsigned(key)>=MEDInputMap::Keys) return;
		int source=MEDChordEntry::MidiBase+key;
		auto &edit=*editor->getPatternEditor();
		if (!volume) {
			releasePreview(previews[key]);
			finishChord(source);
			return;
		}
		// Still deliver key releases when a dialog has taken focus.
		if (!acceptsNotes()) return;
		int pitch=key-11;
		if (mappedInput(key,pitch,volume,source,false) || pitch<1 || pitch>96) return;
		int track=edit.getCursor().channel,ins=editor->getCurrentInstrumentIndex()+1;
		if (track<0 || track>=int(editor->getNumChannels()) || ins<1 || ins>editor->getNumInstruments()) return;
		rememberMidiKey(key,track,ins);
		player->playNote(track,pitch,ins,volume);
		const bool live=recording && player->isPlayingPattern();
		if (!entry || (player->isPlaying() && !live) || !edit.getNumRows()) return;
		edit.setCurrentInstrument(ins);
		if (edit.writeNote(pitch,true) && !live) advanceNote(source);
	}
#endif
	unsigned lastDecay=0;
	PlayerMaster master;
	PlayerController *player;
	bool muted[TrackerConfig::MAXCHANNELS]={};
	int firstTrack=0, volumeTrack=0;
#ifdef MILKY_MUI_OCTAMED
	LiveSynthController liveSynth;
	MEDScore::Settings score={};
	bool notationReady=false;
#endif
	Preferences prefs;
	ClassicOptions options;
	bool effects[4]={true,true,true,false};
	int savedStep=1;
	bool chord=false, chordReset=true;
	MEDTrackMask selectedTracks;
	MEDChordEntry chordEntry;
	int echoDistance=4, echoMinimum=1;
	int nextScope=0,previewChannel=-1;
	unsigned start=0, elapsed=0;
	unsigned lastPeak=0;
	int estimate=-1, factor=2;
	BlockEditor::Clipboard blockBuffer;
	MEDKeyEditor program;
	EditView editState={};
	TransposeView trans={};
	bool wasPlaying=false, gridReady=false;
	// Only the classic sequence view has a selectable blank row. The
	// document and replayer must always hold an actual order index.
	bool afterLast=false, entry=false, recording=false;
	View view;

	static std::unique_ptr<ModuleEditor> emptySong()
	{
		return std::unique_ptr<ModuleEditor>(isClassic() ?
			new ModuleEditor(4,ModuleEditor::ModSaveTypeMED) : new ModuleEditor);
	}

	void attach(std::unique_ptr<ModuleEditor> song)
	{
		// Keep the previous document alive until the player has switched.
		editor.swap(song);
		resetPlayback();
	}

	void resetPlayback()
	{
		memset(muted,0,sizeof(muted));
		editor->setCurrentOrderIndex(0);
		editor->setCurrentPatternIndex(editor->getOrderPosition(0));
		editor->reloadCurrentPattern();
		editor->setCurrentInstrumentIndex(0);
		editor->setCurrentSampleIndex(0);
		if (editor->getNumInstruments()) editor->reloadSample(0,0);
		editor->setPlayerController(player);
		player->attachModuleEditor(editor.get());
		player->resetMainVolume();
		for (int i=0;i<TrackerConfig::numPlayerChannels;++i) player->muteChannel(i,false);
		editor->attachPlayerCriticalSection(player->getCriticalSection());
		if (isClassic()) {
			notes.discard();
			view.meters=ClassicMeters();
			lastDecay=PPGetTickCount();
			auto &med=editor->getModule()->header.med;
#ifdef MILKY_MUI_OCTAMED
			if (!med.notation.initialized) med.notation.reset();
			score={};
			score.notation=med.notation;
			score.duration=2;
			liveSynth.leave();
			view.live={};
			view.live.waves[1].size=128;
#endif
			loadColors(med.hasPalette ? med.colors : NULL);
			readColors(med.colors);
			med.hasPalette=true;
		}
		editState.column=0;
		editState.alpha=false;
		afterLast=entry=recording=false;
		firstTrack=volumeTrack=0;
		trans={};
		selectedTracks.set();
		chordEntry.cancel();
#ifdef MILKY_CAMD
		memset(previews,0,sizeof(previews));
#endif
		previewChannel=-1;
		elapsed=0;
		estimate=-1;
		wasPlaying=false;
		refreshLists(*editor);
	}

	void selectBlock(int index)
	{
		if (index<0 || index>=ModuleEditor::MAX_PATTERNS) return;
		if (index!=editor->getCurrentPatternIndex()) editor->getPatternEditor()->resetSelection();
		editor->setCurrentPatternIndex(index);
		editor->reloadCurrentPattern();
		PatternEditor &edit=*editor->getPatternEditor();
		if (edit.getCursor().row>=edit.getNumRows()) edit.getCursor().row=0;
	}

	void loadOrSave(Action action)
	{
		const bool save=action==Save || action==SaveInstrument || action==SaveSample;
		const bool instrument=action==LoadInstrument || action==SaveInstrument;
		const bool sample=action==LoadSample || action==SaveSample;
		const int i=editor->getCurrentInstrumentIndex(), s=editor->getCurrentSampleIndex();
		if ((sample || instrument) && (i<0 || i>=editor->getNumInstruments())) return;
		if (sample && (s<0 || s>=editor->getNumSamples(i))) return;
		if (action==SaveSample && !editor->getSampleEditor()->isEditableSample()) {
			message("Select a non-empty sample.");
			return;
		}
		PPSystemString path(fileName(action));
		const char *name=path.getStrBuffer();
		if (!name || !*name) {
			if (isClassic()) message("Select a file or enter a filename.");
			return;
		}
		const SongFormat &songFormat=songFormatFor(name);
		if (save && isClassic()) {
			const char *ext=strrchr(name,'.');
			const char *suffix=songFormat.extension;
			if (instrument) suffix=".xi";
			if (sample) suffix=saveSampleAsIFF() ? ".iff" : ".wav";
			const bool sampleExtension=sample && ext &&
				(!strcasecmp(ext,".iff") || !strcasecmp(ext,".8svx") || !strcasecmp(ext,".wav"));
			if (!sampleExtension && (!ext || strcasecmp(ext,suffix))) {
				path.append(suffix);
				name=path.getStrBuffer();
			}
		}
		if (save && XMFile::exists(name)) {
			if (action==Save && MEDSongList(name).multiple()) {
				message("This file contains several songs. Choose a new filename.");
				return;
			}
			if (!confirm("Replace the existing file?")) return;
		}
		if (action==Open && editor->hasChanged() && !confirm("Discard unsaved changes?")) return;
		bool ok;
		if (action==Open) {
			// A failed load must leave the current document and its player intact.
			int index;
			if (!selectMEDSong(MEDSongList(name),index)) return;
			std::unique_ptr<ModuleEditor> song(new ModuleEditor);
			ok=song->openSong(name,NULL,index);
			if (ok) {
				attach(std::move(song));
				if (isClassic()) {
					selectPage(PatternPage);
					selectPage(PlayPage);
				}
			}
		} else if (instrument || sample) {
			if (instrument)
				ok=save ? editor->saveInstrument(name,i) : editor->loadInstrument(name,i);
			else if (save) {
				const char *ext=strrchr(name,'.');
				bool iff=ext && (!strcasecmp(ext,".iff") || !strcasecmp(ext,".8svx"));
				ok=editor->saveSample(name,i,s,iff ? ModuleEditor::SampleFormatTypeIFF : ModuleEditor::SampleFormatTypeWAV);
			} else {
#ifdef MILKY_MUI_OCTAMED
				// SLIST directories may contain songs and unrelated files.
				// Do not let the generic raw fallback treat those as PCM.
				if (sampleListEntry() && !SampleLoaderGeneric(name,*editor->getModule(),false).identifySample()) {
					message("Unrecognised sample. Use FILES to import raw data.");
					return;
				}
#endif
				int channels=editor->getNumSampleChannels(name);
				ok=channels>0 && editor->loadSample(name,i,s,channels>1 ? -1 : 0);
			}
			if (ok && !save) {
				if (instrument) editor->setCurrentSampleIndex(0);
				if (options.addPaths && strlen(name)<=ModuleEditor::MAX_INSTEXT)
					editor->setInstrumentName(i,name,MP_MAXTEXT);
				editor->reloadSample(i,editor->getCurrentSampleIndex());
#ifdef MILKY_MUI_OCTAMED
				if (sample && sampleListEntry()) {
					const char *entry=sampleListEntry();
					if (!options.addPaths || strlen(name)>ModuleEditor::MAX_INSTEXT)
						editor->setInstrumentName(i,MEDPaths::leaf(entry).substr(0,ModuleEditor::MAX_INSTEXT).c_str(),ModuleEditor::MAX_INSTEXT);
					auto &loaded=*editor->getSampleEditor();
					unsigned start,length;
					if (loaded.isEditableSample() && MEDPaths::loop(entry,loaded.getSample()->samplen,start,length)) {
						loaded.setRepeatStart(start);
						loaded.setRepeatLength(length);
						loaded.setLoopType(1);
					}
				}
#endif
				refreshLists(*editor);
			}
		} else {
			MEDSaveScope scope=MEDSaveScope::CurrentSong;
			if (songFormat.type==ModuleEditor::ModSaveTypeMED && editor->hasMEDCollection()) {
				scope=chooseMEDSaveScope(editor->canSaveAllMEDSongs());
				if (scope==MEDSaveScope::Cancel) return;
			}
			ok=editor->saveSong(name,songFormat.type,saveInfo(),options.removePaths,scope);
			if (!ok && scope==MEDSaveScope::AllSongs) {
				message("Cannot save all songs.\nTry Current for this edit.");
				return;
			}
		}
		if (!ok) message(save ? "Could not save in this format." : "Could not load this file.");
		else if (save) refreshFiles();
	}

	void moveRow(PatternEditor &edit,int delta)
	{
		int row=edit.getCursor().row+delta,n=edit.getNumRows();
		if (n<=0) return;
		edit.getCursor().row=prefs.wrap ? (row+n)%n : (row<0?0:row>=n?n-1:row);
	}

	void applyPatternEdit(const PatternEdit &request)
	{
		ModuleEditor &doc=*editor;
		PatternEditor &edit=*doc.getPatternEditor();
		if (request.operation==TrackerSection::Optimize) {
			if (doc.removeUnusedPatterns(false)) {
				edit.reset();
				selectBlock(doc.getOrderPosition(doc.getCurrentOrderIndex()));
			} else message("No unused patterns.");
			return;
		}
		const bool song=request.scope==PatternEdit::Song;
		const bool track=request.scope==PatternEdit::Track;
		if (song && !confirm("Change the entire song?\nThis clears pattern undo.")) return;
		int changed=0;
		if (request.operation==TrackerSection::Advanced) {
			if (request.from==request.to) return;
			changed=song ? doc.insRemapSong(request.from,request.to) :
				track ? edit.insRemapTrack(request.from,request.to) : edit.insRemapPattern(request.from,request.to);
		} else {
			if (!request.semitones) return;
			PatternEditorTools::TransposeParameters params;
			params.amount=request.semitones;
			params.insRangeStart=request.from;
			params.insRangeEnd=request.from ? request.from : ModuleEditor::MAX_INSTRUMENTS;
			params.noteRangeStart=request.firstNote;
			params.noteRangeEnd=request.lastNote;
			auto transpose=[&](bool evaluate) {
				return song ? doc.noteTransposeSong(params,evaluate) :
					track ? edit.noteTransposeTrackCore(params,evaluate) : edit.noteTransposePatternCore(params,evaluate);
			};
			int outside=transpose(true);
			if (outside) {
				char warning[96];
				snprintf(warning,sizeof(warning),"Clear %d notes outside\nthe playable range?",outside);
				if (!confirm(warning)) return;
			}
			changed=transpose(false)+outside;
		}
		if (changed) {
			if (song) edit.reset();
			doc.setChanged();
		} else message("No matching notes.");
	}

	InstrumentView instrumentDetails()
	{
		InstrumentView result={};
		const int i=editor->getCurrentInstrumentIndex();
		auto &s=*editor->getSampleEditor();
		if (i<0 || i>=editor->getNumInstruments() || !s.isEditableSample()) return result;
		const TXMSample &base=*s.getSample();
		const XModule &m=*editor->getModule();
		const MEDProgram *program=m.medBank ? m.medBank->find(i+1,base) : NULL;
		if (program) {
			result.kind=program->hybrid ? InstrumentView::Hybrid : InstrumentView::Synth;
			result.hold=program->hold;
			result.decay=program->decay;
		} else if (i<63) {
			const auto &gate=m.header.med.sampleGate[i];
			if (base.venvnum && base.venvnum<=m.numVEnvs && gate.matches(m.venvs[base.venvnum-1])) {
				result.hold=gate.hold;
				result.decay=gate.decay;
			}
		}
		result.length=base.samplen;
		result.start=s.getRepeatStart();
		result.repeat=s.getLoopType() ? s.getRepeatLength() : 0;
		result.pitch=s.getRelNoteNum();
		result.fine=s.getFinetune()/16;
		result.level=s.getFT2Volume();
		return result;
	}

	void editInstrument(Action action)
	{
		const int index=editor->getCurrentInstrumentIndex();
		if (index<0 || index>=editor->getNumInstruments()) return;
		if (action==InstrumentName) {
			if (strcmp(instrumentName(),view.instrument))
				editor->setInstrumentName(index,instrumentName(),ModuleEditor::MAX_INSTEXT);
			return;
		}
		auto &s=*editor->getSampleEditor();
		if (!s.isEditableSample()) return;
		const auto current=instrumentDetails();
		int n=inputValue();
		switch (action) {
		case PitchDown: case PitchUp: case SamplePitch:
			if (action!=SamplePitch) n=current.pitch+(action==PitchUp ? n : -n);
			if (n==current.pitch || n< -48 || n>71) return;
			s.increaseRelNoteNum(n-current.pitch);
			break;
		case FineDown: case FineUp: case SampleFine:
			if (action!=SampleFine) n=current.fine+(action==FineUp ? 1 : -1);
			if (n< -8 || n>7 || n*16==s.getFinetune()) return;
			s.setFinetune(n*16);
			break;
		case LevelDown: case LevelUp: case SampleLevel:
			if (action!=SampleLevel) n=current.level+(action==LevelUp ? 1 : -1);
			if (n<0 || n>64 || n==current.level) return;
			s.setFT2Volume(n);
			break;
		case LoopStart:
			if (current.kind==InstrumentView::Synth || n<0 || unsigned(n)>=current.length ||
			    unsigned(n)==current.start) return;
			s.setRepeatStart(n);
			break;
		case LoopLength:
			if (current.kind==InstrumentView::Synth || n<0 || unsigned(n)>current.length-current.start ||
			    unsigned(n)==current.repeat) return;
			if (!n) s.setLoopType(0);
			s.setRepeatLength(n);
			if (n && !s.getLoopType()) s.setLoopType(1);
			break;
		case SampleHold: case SampleDecay: {
			if (n<0 || n>127) return;
			const int hold=action==SampleHold ? n : current.hold;
			const int decay=action==SampleDecay ? n : current.decay;
			if (hold==current.hold && decay==current.decay) return;
			if (!editor->setMEDHoldDecay(index,*s.getSample(),{mp_ubyte(hold),mp_ubyte(decay)}))
				message("Use a MED instrument (1-63) without a custom volume envelope.");
			return;
		}
		default: return;
		}
		editor->setChanged();
	}

	void selectInstrument(int i)
	{
		if (i<0 || i>=editor->getNumInstruments() || i==editor->getCurrentInstrumentIndex()) return;
		editor->setCurrentInstrumentIndex(i);
		editor->setCurrentSampleIndex(0);
		editor->reloadSample(i,0);
		refreshLists(*editor);
	}

	void moveField(int direction)
	{
		auto &pos=editor->getPatternEditor()->getCursor();
		if (view.tracks<1) return;
		int i=pos.channel*7+editState.column+direction;
		i=(i+view.tracks*7)%(view.tracks*7);
		pos.channel=i/7;
		editState.column=i%7;
		firstTrack=ClassicGrid(view.tracks,options.eightColumns).bank(pos.channel);
	}

	void showTrack(int c)
	{
		if (isClassic()) firstTrack=ClassicGrid(view.tracks,options.eightColumns).bank(c);
		else if (c<firstTrack) firstTrack=c;
		else if (c>=firstTrack+gridTracks()) firstTrack=c-gridTracks()+1;
	}

	void advanceNote(int source)
	{
		if (!chord || view.tracks<1) { advanceEdit(); return; }
		auto &c=editor->getPatternEditor()->getCursor().channel;
		const int first=chordEntry.press(source,c);
		c=MEDRange::nextTrack(selectedTracks,view.tracks,c,first);
		showTrack(c);
	}

	void finishChord(int source)
	{
		int first=chordEntry.release(source);
		if (first<0 || first>=view.tracks || !entry || player->isPlaying() || !acceptsNotes()) return;
		if (chordReset) editor->getPatternEditor()->getCursor().channel=first;
		advanceEdit();
		if (!isClassic()) showTrack(editor->getPatternEditor()->getCursor().channel);
	}

	void advanceEdit()
	{
		auto &edit=*editor->getPatternEditor();
		auto &pos=edit.getCursor();
		const auto &e=editState;
		if (!isClassic()) { moveRow(edit,prefs.step); return; }
		if (view.tracks<1) return;
		if (e.column && e.field) {
			moveField(e.field);
		} else {
			if (e.track) {
				pos.channel=(pos.channel+e.track+view.tracks)%view.tracks;
				editState.column=0;
			}
			pos.row=MEDKeyEditor::advanceRow(pos.row,edit.getNumRows(),e.vertical,prefs.step,prefs.wrap);
		}
		firstTrack=ClassicGrid(view.tracks,options.eightColumns).bank(pos.channel);
	}

	void editCommand(Action action)
	{
		auto &edit=*editor->getPatternEditor();
		auto &e=editState;
		auto &pos=edit.getCursor();
		const int track=pos.channel, row=pos.row;
		const int ins=editor->getCurrentInstrumentIndex();
		auto &p=*edit.getPattern();
		if (action>=EditOctave1 && action<=EditOctave9) {
			prefs.octave=1+action-EditOctave1;
			return;
		}
		if (action>=PadInstrument0 && action<=PadInstrument15) {
			int i=action-PadInstrument0;
			if (e.map2) {
				if (!i) return;
				i=(ins&32)+i-1;
			}
			selectInstrument(i);
			return;
		}
		auto toggle=[](int &value,int dir) { value=value==dir?0:dir; };
		switch (action) {
		case TracksOn: case TracksOff:
			for (int i=firstTrack&~15;i<view.tracks && i<(firstTrack&~15)+16;++i) {
				muted[i]=action==TracksOff;
				player->muteChannel(i,muted[i]);
			}
			return;
		case PadTracks: case PadInstrument: e.instrumentPad=action==PadInstrument; e.alpha=false; return;
		case PadMap2: e.map2=!e.map2; e.alpha=false; return;
		case PadBank: selectInstrument(ins^32); return;
		case PadAlpha: e.alpha=!e.alpha; return;
		case NearestInstrument:
			if (p.patternData && track<p.channum) {
				for (int d=0;d<p.rows;++d) for (int r:{row-d,row+d}) {
					if (r<0 || r>=p.rows) continue;
					int n=p.patternData[(r*p.channum+track)*BlockEditor::slotSize(p)+1];
					if (n) { selectInstrument(n-1); return; }
				}
			}
			return;
		case FieldLeft: case FieldRight: moveField(action==FieldRight?1:-1); return;
		case SpaceDelete: e.spaceDelete=!e.spaceDelete; return;
		case SetSpacing:
			if (inputValue()>=1 && inputValue()<=16) {
				savedStep=inputValue();
				if (prefs.step) prefs.step=savedStep;
			}
			return;
		case AuditionRow: e.audition=!e.audition; return;
		case AdvanceUp: case AdvanceDown: case ToggleAdvance:
			toggle(e.vertical,action==AdvanceUp?-1:1); return;
		case AdvanceTrackLeft: case AdvanceTrackRight: toggle(e.track,action==AdvanceTrackLeft?-1:1); return;
		case AdvanceFieldLeft: case AdvanceFieldRight: toggle(e.field,action==AdvanceFieldLeft?-1:1); return;
		case PrevProgram: case NextProgram: program.cycle(action==NextProgram?1:-1); return;
		case NumberProgram: program.cycle(0); return;
		case LeftProgram: case RightProgram: program.select(action==LeftProgram?10:11); return;
		case ClearProgram: program.clear(); return;
		case PickBuffer: program.pickBuffer(blockBuffer); return;
		case PickRange: {
			auto &s=edit.getSelection();
			if (s.isValid()) program.pick(p,s.start.channel,s.start.row,s.end.channel,s.end.row);
			return;
		}
		case PickNote: program.pick(p,track,row,track,row); return;
		default: break;
		}
		if (action>=PickKey0 && action<=PickKey9) {
			program.select(action-PickKey0);
			program.pick(p,track,row,track,row);
			return;
		}
		if (action>=FieldDigit0 && action<=FieldDigit31 && e.alpha) {
			e.alpha=false;
			selectInstrument((ins&32)+action-FieldDigit0-1);
			return;
		}
		if (!entry || player->isPlaying() || !p.patternData || track<0 || track>=view.tracks ||
		    track>=p.channum || row<0 || row>=p.rows) return;
		if (action>=FieldDigit0 && action<=FieldDigit31) {
			int digit=action-FieldDigit0;
			if (!e.column || (e.column!=2 && digit>15)) return;
			if (edit.editPattern([&](TXMPattern &pat) {
				auto *slot=pat.patternData+(row*pat.channum+track)*BlockEditor::slotSize(pat);
				if (e.column<=2) {
					int index=e.column==1 ? digit*32+(slot[1]&31) : (slot[1]&224)+digit;
					if (index>editor->getNumInstruments()) return false;
					slot[1]=index;
				} else {
					if (!pat.effnum) return false;
					// Edit the same command that cell() displays, including
					// sparse SoundStudio pages and a lone volume command.
					auto *fx=slot+(pat.effnum==1 ? 2 : 4);
					for (unsigned j=0;j<pat.effnum;++j)
						if (slot[2+2*j] || slot[3+2*j]) fx=slot+2+2*j;
					int cmd=fx[0], arg=fx[1];
					if (cmd==XModule::MEDSynthJump) cmd=14;
					else if (cmd==MEDEffect::Dump) cmd=0x10;
					else PatternTools::convertEffectsToFT2(cmd,arg);
					int &byte=e.column<5?cmd:arg;
					byte=(e.column&1)?(byte&15)+digit*16:(byte&240)+digit;
					PatternTools tools;
					tools.setPosition(&pat,track,row);
					tools.encodeEffect(editor->getModule(),fx[0],cmd,arg,true);
					fx[0]=cmd; fx[1]=arg;
				}
				return true;
			})) advanceEdit();
		} else if (action==HoldNote || action==EraseNoteInstrument) {
			if (edit.editPattern([&](TXMPattern &pat) {
				return MEDMappedCell::clearNote(pat,track,row,action==HoldNote ? ins+1 : 0);
			})) advanceEdit();
		} else if (action>=WriteKey0 && action<=WriteKey9) {
			if (edit.editPattern([&](TXMPattern &pat) {
				return program.apply(pat,action-WriteKey0,track,row,view.tracks);
			})) advanceEdit();
		}
		estimate=-1;
	}

	void blockCommand(Action action)
	{
		using BlockEditor::Clipboard;
		using BlockEditor::Structure;
		auto &edit=*editor->getPatternEditor();
		auto &m=*editor->getModule();
		const unsigned index=editor->getCurrentPatternIndex();
		if (index>=m.header.patnum) return;
		auto &p=m.phead[index];
		const unsigned width=p.medTracks ? std::min<unsigned>(p.medTracks,m.header.channum) : m.header.channum;
		const unsigned channel=edit.getCursor().channel, row=edit.getCursor().row;
		if (action==FreeBuffer) { blockBuffer.clear(); return; }
		if (action==SetFactor) {
			if (inputValue()>=2 && inputValue()<=99) factor=inputValue();
			return;
		}
		if (action>=Mark1 && action<=MarkRow) {
			static const unsigned steps[]={1,2,3,4,8,16,0};
			if (action==MarkRow) BlockEditor::highlight(m,index,row,p.rows);
			else BlockEditor::highlight(m,index,0,steps[action-Mark1]);
			editor->setChanged();
			return;
		}
		if (player->isPlaying()) return;
		if (action>=AppendBlock && action<=JoinBlock) {
			static const Structure operations[]={Structure::Append,Structure::Append,
				Structure::Insert,Structure::Insert,Structure::RemoveLast,Structure::Delete,
				Structure::Split,Structure::Join};
			if (action==RemoveLast && index+1>=m.header.patnum) return;
			if ((action==RemoveLast || action==DeleteBlock) &&
			    (m.header.patnum<=1 || !confirm(action==RemoveLast?"Remove the last block?":"Delete this block?"))) return;
			if (action==SplitBlock && !row) return;
			const bool defaults=action==AppendDefault || action==InsertDefault;
			if (!editor->editBlocks(operations[action-AppendBlock],defaults?(m.header.med.channels>4?8:4):0)) {
				message("Cannot change blocks. Check the block and row limits.");
				return;
			}
			firstTrack=0;
		} else if (action==InsertTrack || action==DeleteTrack) {
			if (!edit.editPattern([&](TXMPattern &pat) {
				return BlockEditor::shiftTrack(pat,channel,width,action==InsertTrack);
			})) return;
		} else if ((action>=CutTrack && action<=PasteBlock) || action==SwapTrack || action==SwapBlock) {
			bool track=action==SwapTrack || (action>=CutTrack && action<=PasteTrack);
			unsigned first=track?channel:0, count=track?1:width;
			if (action==CopyTrack || action==CopyBlock) {
				blockBuffer.transfer(p,first,count,Clipboard::Copy);
				return;
			}
			auto mode=action==CutTrack || action==CutBlock ? Clipboard::Cut :
			          action==SwapTrack || action==SwapBlock ? Clipboard::Swap : Clipboard::Paste;
			if (!edit.editPattern([&](TXMPattern &pat) { return blockBuffer.transfer(pat,first,count,mode); })) return;
		} else {
			BlockEditor::RowEdit op=BlockEditor::Resize;
			int n=factor;
			switch (action) {
			case Expand: op=BlockEditor::ExpandRows; break;
			case Shrink: op=BlockEditor::ShrinkRows; break;
			case GrowLine: op=BlockEditor::InsertRow; break;
			case RemoveLine: op=BlockEditor::RemoveRow; break;
			case SetBlockRows: n=inputValue(); break;
			case FewerLines: n=p.rows-1; break;
			case MoreLines: n=p.rows+1; break;
			case TenFewerLines: n=p.rows-10; break;
			case TenMoreLines: n=p.rows+10; break;
			default: return;
			}
			if (!edit.editPattern([&](TXMPattern &pat) {
				return BlockEditor::changeRows(pat,op,row,n);
			})) return;
			m.clearHighlights(index);
		}
		editor->setChanged();
		estimate=-1;
	}

	void rangeCommand(Action action)
	{
		auto &edit=*editor->getPatternEditor();
		auto &module=*editor->getModule();
		auto &cursor=edit.getCursor();
		const int bank=firstTrack&~15;
		if (action<=RangeTrack15) {
			int track=bank+action-RangeTrack0;
			if (unsigned(track)<selectedTracks.size()) selectedTracks.flip(track);
			return;
		}
		switch (action) {
		case RangeSet: case RangeClearTracks:
			for (int i=0;i<16;++i) selectedTracks[bank+i]=action==RangeSet;
			return;
		case EchoDistance: echoDistance=inputValue(); return;
		case EchoMinimum: echoMinimum=inputValue(); return;
		case ChordMode: chord=!chord; chordEntry.cancel(); return;
		case ChordReset: chordReset=!chordReset; return;
		case ChordReleased: finishChord(inputValue()); return;
		case RangeCancel: edit.resetSelection(); return;
		default: break;
		}
		auto *p=edit.getPattern();
		if (!p || !p->patternData || !p->rows) return;
		const int tracks=std::min<int>(view.tracks,p->channum);
		if (tracks<1 || cursor.channel<0 || cursor.channel>=tracks) return;
		auto &selection=edit.getSelection();
		if (action==RangeSelectTrack || action==RangeSelectBlock) {
			selection.start={action==RangeSelectBlock ? 0 : cursor.channel,0,0};
			selection.end={action==RangeSelectBlock ? tracks-1 : cursor.channel,p->rows-1,7};
			return;
		}
		const MEDRange::Selection s={std::min(selection.start.channel,selection.end.channel),
			std::min(selection.start.row,selection.end.row),std::max(selection.start.channel,selection.end.channel),
			std::max(selection.start.row,selection.end.row)};
		const bool paste=action==RangePaste || action==RangePasteSelected;
		const bool slide=action>=RangeSlide1 && action<=RangeSlideVolume;
		if (!paste && !slide && !s.valid(tracks,p->rows)) return;
		if (player->isPlaying() && action!=RangeCopy) return;
		if (action==RangeCopy || action==RangeCut) {
			if (!blockBuffer.capture(*p,s.left,s.top,s.right-s.left+1,s.bottom-s.top+1)) return;
			if (action==RangeCopy) { edit.resetSelection(); return; }
		}
		if ((slide || action==RangeEcho) && !entry) return;
		if (paste && blockBuffer.empty()) return;
		bool changed=edit.editPattern([&](TXMPattern &pat) {
			if (paste) return blockBuffer.place(pat,cursor.channel,cursor.row,tracks,false,
				action==RangePasteSelected ? &selectedTracks : nullptr);
			if (action==RangeClear || action==RangeCut) return MEDRange::clear(pat,s);
			if (action>=RangeSpread2 && action<=RangeSpread4)
				return MEDRange::spread(pat,s,tracks,2+action-RangeSpread2);
			if (slide) return MEDRange::slide(module,pat,cursor.channel,cursor.row,
				editor->getCurrentInstrumentIndex()+1,MEDRange::Slide(action-RangeSlide1));
			if (action==RangeEcho) return MEDRange::echo(module,pat,s,echoDistance,echoMinimum);
			return false;
		});
		if (changed) {
			if (action==RangeClear || action==RangeCut) edit.resetSelection();
			editor->setChanged();
		}
	}

	void transposeCommand(Action action)
	{
		auto &doc=*editor;
		auto &edit=*doc.getPatternEditor();
		auto &module=*doc.getModule();
		const int current=doc.getCurrentInstrumentIndex()+1;
		if (action<=AffectRange) { trans.scope=action-AffectSong; return; }
		if (action<=AffectCurrent) { trans.current=action==AffectCurrent; return; }
		if (action==CancelNotePick) { trans.picking=0; return; }
		if (action==SourceNote || action==TargetNote) {
			int index=action==SourceNote ? 1 : 2;
			trans.picking=trans.picking==index ? 0 : index;
			return;
		}
		if (action==SourceInstrument || action==TargetInstrument) {
			trans.instrument[action==TargetInstrument]=current;
			return;
		}
		if (action>=PlayTransposeDown && action<=PlayTransposeUp) {
			auto &amount=module.header.med.playTranspose;
			int n=action==SetPlayTranspose ? inputValue() : amount+(action==PlayTransposeUp?1:-1);
			n=std::max(-12,std::min(12,n));
			if (amount!=n) { amount=n; doc.setChanged(); }
			return;
		}
		if (action==SetAnnotation) {
			const char *text=annotationText();
			if (!text || !strcmp(view.annotation,text)) return;
			if (module.message && strlen(module.message)>70 &&
			    !confirm("Replace the entire song message?")) return;
			const unsigned size=strlen(text)+1;
			if (module.messageBytesAlloc<size) module.allocateSongMessage(size);
			if (!module.message) { message("Cannot allocate the song message."); return; }
			memcpy(module.message,text,size);
			doc.setChanged();
			return;
		}

		MEDTranspose op;
		if (trans.current) op.instrument=current;
		if (action>=TransposeUp && action<=OctaveDown) {
			static const int shifts[]={1,-1,12,-12};
			op.amount=shifts[action-TransposeUp];
		} else if (action==ReplaceNote || action==SwapNotes) {
			op.operation=action==SwapNotes ? MEDTranspose::ExchangePitch : MEDTranspose::ReplacePitch;
			op.from=trans.note[0];
			op.to=trans.note[1];
			if (!op.from || !op.to) { message("Click each note field and play a note."); return; }
		} else {
			op.operation=action==DeleteInstrumentNotes ? MEDTranspose::DeleteID :
				action==SwapInstruments ? MEDTranspose::ExchangeID : MEDTranspose::ReplaceID;
			op.from=trans.instrument[0];
			op.to=trans.instrument[1];
			if (!op.from || (!op.to && op.operation!=MEDTranspose::DeleteID)) {
				message("Select an instrument and click its number field."); return;
			}
		}

		Action scope=Action(AffectSong+trans.scope);
		if (scope==AffectSong) {
			if (!confirm("Change the entire song?\nThis clears pattern undo.")) return;
			if (doc.transformSong(op)) edit.reset();
			return;
		}
		if (scope==AffectTrack) op.firstTrack=op.lastTrack=edit.getCursor().channel;
		if (scope==AffectTracks) op.selected=&selectedTracks;
		if (scope==AffectRange) {
			auto &s=edit.getSelection();
			if (!s.isValid()) { message("Shift-click in the pattern to select a range."); return; }
			op.firstTrack=std::min(s.start.channel,s.end.channel);
			op.lastTrack=std::max(s.start.channel,s.end.channel);
			op.firstRow=std::min(s.start.row,s.end.row);
			op.lastRow=std::max(s.start.row,s.end.row);
		}
		if (edit.editPattern([&](TXMPattern &p) { return op.apply(p); })) doc.setChanged();
	}

	void changeVolume(Action action)
	{
		if (action<=VolumeTrack15) {
			volumeTrack=action-VolumeTrack0;
			return;
		}
		auto &h=editor->getModule()->header;
		const bool master=action>=MasterDown10;
		const unsigned track=(firstTrack&~15)+volumeTrack;
		if (!master && track>=64) return;
		const int current=master ? XModule::vol255to64(h.mainvol) : h.trackVolume(track);
		const int offset=action-(master ? SetMasterVolume : SetTrackVolume);
		const int delta[]={-10,-1,0,1,10};
		const int requested=offset ? current+delta[2+offset] : inputValue();
		const int level=std::max(1,std::min(64,requested));
		if (level==current) return;
		if (master) {
			h.mainvol=XModule::vol64to255(level);
			player->queueVolumeUpdate();
		} else {
			h.trackGain[track]=level+1;
			player->queueVolumeUpdate(track);
		}
		editor->setChanged();
	}

#ifdef MILKY_MUI_OCTAMED
	void scoreCommand(Action action)
	{
		auto &m=*editor->getModule();
		auto &n=score.notation;
		int instrument=editor->getCurrentInstrumentIndex()+1;
		if (action==StaffClick) {
			auto &edit=*editor->getPatternEditor();
			const int x=inputValue()&1023,y=inputValue()>>10;
			int column=MEDScore::column(n.rows(),x);
			if (column<0 || column>=view.bar.count || player->isPlaying()) return;
			const int row=view.bar.first+column;
			int ch=n.selected(score.preset);
			if (!entry) {
				edit.getCursor().row=row;
				return;
			}
			if (ch<0 || ch>=view.tracks) {
				message(ch<0 ? "No track selected." : "Selected track does not exist.");
				return;
			}
			const int note=MEDScore::pitch(y)-n.transpose(instrument);
			const int key=score.rest ? int(XModule::NOTE_CUT) : note+MEDScore::base(m.header);
			if (score.tool!=MEDScore::Delete && !score.rest &&
			    (!MEDScore::pitch(y) || note<1 || note>63 || key>=XModule::NOTE_OFF ||
			     instrument<1 || instrument>m.header.insnum)) return;
			if (edit.editPattern([&](TXMPattern &p) {
				return MEDScore::write(p,row,ch,key,instrument,score.duration,score.tool);
			})) {
				edit.getCursor().channel=ch;
				firstTrack=ClassicGrid(view.tracks,options.eightColumns).bank(ch);
				edit.getCursor().row=std::min(int(edit.getNumRows())-1,row+(score.tool==MEDScore::Delete?0:score.duration));
				editor->setChanged();
			}
			return;
		}
		if (action>=ScoreValue && action<=ScoreValueLast) {
			int index=action-ScoreValue;
			score.rest=index>=5;
			int length=16>>(index%5);
			score.duration=inputValue() ? score.duration^length : length;
			if (!score.duration) score.duration=length;
			if (score.tool==MEDScore::Delete) score.tool=MEDScore::Replace;
			return;
		}
		if (action>=ScorePreset && action<=ScorePresetLast) {
			score.preset=action-ScorePreset;
			return;
		}
		if (action>=ScoreShow && action<=ScoreLast) {
			int ch=(action-ScoreShow)%16;
			if (action>=ScoreSelect) {
				n.select(score.preset,ch);
				if (ch<view.tracks) {
					editor->getPatternEditor()->getCursor().channel=ch;
					firstTrack=ClassicGrid(view.tracks,options.eightColumns).bank(ch);
				}
			} else {
				auto state=action>=ScoreGhost ? MEDNotation::Ghost : MEDNotation::Shown;
				n.setVisibility(score.preset,ch,n.visibility(score.preset,ch)==state ? MEDNotation::Hidden : state);
			}
		} else switch (action) {
		case ScoreInsert: score.tool=score.tool==MEDScore::Insert?MEDScore::Replace:MEDScore::Insert; return;
		case ScoreDelete: score.tool=score.tool==MEDScore::Delete?MEDScore::Replace:MEDScore::Delete; return;
		case ScoreNumbers: score.numbers=!score.numbers; return;
		case ScoreClear: n.clear(score.preset); break;
		case ScoreSave: n.save=!n.save; break;
		case ScoreHide: n.setInstrument(instrument,n.transpose(instrument),!n.hidden(instrument)); break;
		case ScoreTranspose: n.setInstrument(instrument,inputValue(),n.hidden(instrument)); break;
		case Sharps: case Flats: n.setFlag(MEDNotation::Flats,action==Flats); break;
		case ThreeFour: case FourFour: n.setFlag(MEDNotation::ThreeFour,action==ThreeFour); break;
		case FewerSigns: case MoreSigns: n.setSignature(n.signature()+(action==MoreSigns?1:-1)); break;
		default: return;
		}
		m.header.med.notation=n;
		if (n.save || action==ScoreSave) editor->setChanged();
	}

	void sampleListCommand(Action action)
	{
		if (action==ListAddDir || action>=ListDeleteFile) {
			sampleListDiskCommand(action);
			return;
		}
		auto *dir=listDirectory();
		if (!dir) { message("Use DIR ADD to add the current FILES drawer."); return; }
		const bool all=action==ListSaveAll;
		const int index=editor->getCurrentInstrumentIndex();
		const int count=editor->getNumInstruments();
		if (!all && (index<0 || index>=count)) return;
		if (all && !confirm("Save all non-empty instruments as XI files?\nExisting files will be skipped.")) return;
		bool skipped=false, saved=false;
		for (int i=all?0:index;i<(all?count:index+1);++i) {
			char name[ModuleEditor::MAX_INSTEXT+1]={};
			editor->getInstrumentName(i,name,ModuleEditor::MAX_INSTEXT);
			std::string base=name;
			base.erase(0,base.find_last_of(":/")+1);
			if (action==ListAddName) {
				if (!MEDPaths::validName(base)) { message("Set an instrument name first."); return; }
				InstrumentView details=instrumentDetails();
				if (details.repeat && details.repeat<=131071 && details.start<=131071) {
					char loop[40];
					snprintf(loop,sizeof(loop),"::%u/%u",details.start,details.repeat);
					base+=loop;
				}
				if (!dir->add(base)) message("Name already in list or invalid.");
				refreshSampleList();
				return;
			}
			int slot=0;
			while (slot<editor->getNumSamples(i) && !editor->getSampleInfo(i,slot)->samplen) ++slot;
			if (slot==editor->getNumSamples(i)) continue;
			if (!MEDPaths::validName(base)) base="Instrument";
			if (base.size()>3 && !strcasecmp(base.c_str()+base.size()-3,".xi")) base.resize(base.size()-3);
			char prefix[12]={};
			if (all || base=="Instrument") snprintf(prefix,sizeof(prefix),"%03d-",i+1);
			const std::string entry=prefix+base.substr(0,23)+".xi";
			const std::string path=dir->file(entry);
			if (path.empty()) { skipped=true; continue; }
			if (XMFile::exists(path.c_str())) {
				if (all) { skipped=true; continue; }
				if (!confirm("Replace the existing XI instrument?")) return;
			}
			if (!editor->saveInstrument(path.c_str(),i)) { skipped=true; break; }
			dir->add(entry);
			saved=true;
		}
		if (saved) refreshSampleList();
		if (skipped) message("Some files already existed or could not be saved.");
		else if (!saved) message("No sample data to export.");
	}
#endif

	void command(Action action)
	{
		// MIDI mappings and native gadgets must invalidate the same queued
		// audio and recording state when changing transport.
		if (action==Stop || action==Play || action==PlayBlock || action==RecordBlock ||
		    action==ContinueSong || action==ContinueBlock) {
			recording=false;
			chordEntry.cancel();
#ifdef MILKY_CAMD
			memset(previews,0,sizeof(previews));
#endif
#ifndef MILKY_AMIGA_PPC
			auto *driver=static_cast<AudioDriverInterface_Amiga *>(const_cast<AudioDriverInterface *>(master.getCurrentDriver()));
			if (driver) driver->discardQueuedAudio();
#endif
		}
		if (action==ToggleEntry || action==PlayRow) recording=false;
		ModuleEditor &doc=*editor;
		PatternEditor &edit=*doc.getPatternEditor();
		const int order=doc.getCurrentOrderIndex(), block=doc.getCurrentPatternIndex();
		const int row=edit.getCursor().row, ins=doc.getCurrentInstrumentIndex();
#ifdef MILKY_MUI_OCTAMED
		if (action>=SynthRow && action<=WaveDrawRight) {
			liveSynth.command(doc,view.live,entry,action,inputValue());
			return;
		}
		if (action==SynthApplied) liveSynth.leave();
		else liveSynth.cancelDigit();
		if (action>=StaffClick && action<=ScoreLast) { scoreCommand(action); return; }
		if (action>=ListAddName && action<=SavePathsSystem) { sampleListCommand(action); return; }
#endif
		if (action>=RangeTrack0 && action<=ChordReleased) { rangeCommand(action); return; }
		if (action>=AffectSong && action<=CancelNotePick) { transposeCommand(action); return; }
		if (action>=VolumeTrack0 && action<=MasterUp10) { changeVolume(action); return; }
		if (action>=InstrumentName && action<=LevelUp) { editInstrument(action); return; }
		if (action>=EditOctave1 && action<=HoldNote && action!=SelectRange &&
		    !(action>=LeftAltNote && action<=LastAltNote)) {
			editCommand(action);
			return;
		}
		int alt=-1, noteKey=inputValue();
		if (action>=LeftAltNote && action<=LastAltNote) {
			alt=action>=RightAltNote ? 11 : 10;
			noteKey=action-(alt==10?LeftAltNote:RightAltNote);
			action=EnterNote;
		}
		if ((action>=SwapTrack && action<=JoinBlock) ||
		    ((isClassic() || prefs.medKeys) && action>=CutTrack && action<=PasteBlock) ||
		    (isClassic() && (action==Expand || action==Shrink))) {
			blockCommand(action);
			return;
		}
		int index=order+int(afterLast);
		mp_sint32 bpm,ticks;
		switch (action) {
		case MessageFile:
			transferMessage();
			return;
		case Open: case Save: case SaveInstrument: case LoadInstrument: case LoadSample: case SaveSample:
			loadOrSave(action);
			return;
		case PaletteChanged:
			readColors(doc.getModule()->header.med.colors);
			doc.getModule()->header.med.hasPalette=true;
			doc.setChanged();
			return;
		case Width4: case Width8: case Width12: case Width16: {
			if (player->isPlaying()) return;
			unsigned width=4*(1+action-Width4);
			TXMPattern *p=edit.getPattern();
			if (!p || !p->patternData || width>p->channum) return;
			const unsigned bytes=2+2*p->effnum;
			const unsigned tail=(p->channum-width)*bytes;
			bool used=false;
			for (unsigned r=0;r<p->rows && !used;++r) {
				const mp_ubyte *data=p->patternData+(r*p->channum+width)*bytes;
				for (unsigned i=0;i<tail && !used;++i) used=data[i]!=0;
			}
			if (used && !confirm("Delete notes outside the new block width?")) return;
			if (used) for (unsigned r=0;r<p->rows;++r)
				memset(p->patternData+(r*p->channum+width)*bytes,0,tail);
			doc.extendBlockWidth(width);
			p->medTracks=width;
			if (unsigned(edit.getCursor().channel)>=width) edit.getCursor().channel=width-1;
			firstTrack=0;
			doc.setChanged();
			estimate=-1;
			return;
		}
		case AddPaths: options.addPaths=!options.addPaths; return;
		case RemovePaths: options.removePaths=!options.removePaths; return;
		case NoteB: options.noteB=!options.noteB; return;
		case PTKeys: options.ptKeys=!options.ptKeys; return;
		case MouseCursor: options.mouseCursor=!options.mouseCursor; return;
		case DepthTwo: options.depthTwo=!options.depthTwo; return;
		case EightColumns:
			options.eightColumns=!options.eightColumns;
			firstTrack=ClassicGrid(view.tracks,options.eightColumns).bank(edit.getCursor().channel);
			return;
		case WorkbenchOpen: case WorkbenchClose: workbench(action==WorkbenchOpen); return;
		case SaveClassicPrefs:
			readEffects(effects);
			if (!ClassicPreferences::save(options,prefs,editState,savedStep,effects))
				message("Could not save classic preferences to ENVARC:.");
			return;
		case ClearSequence:
			edit.reset();
			edit.resetCursor();
			doc.createEmptySong(true,false);
			resetPlayback();
			return;
		case ClearSong: case ClearAllConfirmed:
			if (action==ClearAllConfirmed || confirm("Clear the song and all instruments?")) {
				attach(emptySong());
			}
			return;
		case ClearInstrument:
			if (ins>=0 && ins<doc.getNumInstruments() && confirm("Clear this instrument and its samples?")) {
				if (!doc.zapInstrument(ins)) { message("Could not clear the instrument."); return; }
				doc.setCurrentSampleIndex(0);
				doc.reloadSample(ins,0);
				refreshLists(doc);
			}
			return;
		case ClearSample:
			if (doc.getSampleEditor()->isEditableSample() && confirm("Clear the selected sample?")) {
				doc.getSampleEditor()->clearSample();
				doc.setChanged();
				refreshLists(doc);
			}
			return;
		case RecordBlock:
			entry=recording=true;
			editState.alpha=false;
			editState.column=0;
			player->playPatternFromUI(block,order,0,muted);
			return;
		case Play: elapsed=0; wasPlaying=false; player->playSongFromUI(0,0,muted); return;
		case ContinueSong: player->playSongFromUI(order,row,muted); return;
		case PlayRow: player->playPattern(block,order,row,muted,true); return;
		case PlayBlock: case ContinueBlock:
			player->playPatternFromUI(block,order,action==PlayBlock ? 0 : row,muted);
			return;
		case Stop: player->stopFromUI(); return;
		case Hex: case Decimal: {
			auto &med=doc.getModule()->header.med;
			if (med.decimalVolume!=(action==Decimal)) {
				med.decimalVolume=action==Decimal;
				doc.setChanged();
			}
			return;
		}
		case ToggleSTSlides: {
			auto &med=doc.getModule()->header.med;
			med.slideFirstTick=!med.slideFirstTick;
			doc.setChanged();
			return;
		}
		case SampleFilter: {
			const bool enabled=!player->getAmigaFilter();
			if (doc.getModule()->header.med.filterOn!=enabled) doc.setChanged();
			player->setAmigaFilter(enabled);
			return;
		}
		case WriteFilter: {
			const TXMPattern *pattern=edit.getPattern();
			if (!player->isPlaying() && pattern && pattern->patternData && pattern->effnum &&
			    edit.getCursor().channel<pattern->channum && row>=0 && row<pattern->rows)
				edit.writeEffect(pattern->effnum-1,0x30,player->getAmigaFilter() ? 0 : 1,true);
			return;
		}
		case SetTitle: doc.setTitle(songTitle(),20); return;
		case EstimateTime:
			estimate=SongLengthEstimator(doc.getModule()).estimateSongLengthInSeconds();
			if (estimate<0) message("Could not estimate length.");
			return;
		case SetFirstTrack:
			if (inputValue()>=0 && inputValue()<int(doc.getNumChannels())) firstTrack=inputValue();
			return;
		case Octave12: case Octave23: case Octave34: case Octave45: case Octave56:
			prefs.octave=1+(action-Octave12);
			return;
		case CycleOctave: prefs.octave=prefs.octave>=9 ? 1 : prefs.octave+1; return;
		case AutoSpace:
			if (prefs.step) { savedStep=prefs.step; prefs.step=0; }
			else prefs.step=savedStep;
			return;
		case ToggleChord: rangeCommand(ChordMode); return;
		case FirstBlock: case LastBlock:
			if (!player->isPlaying()) selectBlock(action==FirstBlock?0:doc.getModule()->header.patnum-1);
			return;
		case RowStart: case RowQuarter: case RowMiddle: case RowThreeQuarters: case RowLast:
			if (!player->isPlaying() && edit.getNumRows())
				edit.getCursor().row=MEDKeys::destination(action,edit.getNumRows());
			return;
		case EraseCell:
			if (entry && !player->isPlaying() && edit.getNumRows()) {
				edit.deleteCursorSlotDataEntire();
				advanceEdit();
			}
			return;
		case ToggleEntry: chordEntry.cancel(); entry=!entry; editState.alpha=false; return;
		case ToggleInstrument: edit.enableInstrument(!edit.isInstrumentEnabled()); return;
		case ToggleFollow: prefs.follow=!prefs.follow; return;
		case ToggleWrap: prefs.wrap=!prefs.wrap; return;
		case ReleaseNote:
			if (previewChannel>=0 && previewChannel<int(doc.getNumChannels()))
				player->playNote(previewChannel,PatternTools::getNoteOffNote(),ins+1);
			previewChannel=-1;
			return;
		case ScreenLeft: case ScreenRight: case CursorLeft: case CursorRight: {
			auto &cursor=edit.getCursor();
			const int width=isClassic()?ClassicGrid(view.tracks,options.eightColumns).columns:gridTracks();
			int c=cursor.channel+(action==ScreenRight?width:action==ScreenLeft?-width:action==CursorRight?1:-1);
			editState.column=0;
			if (action==ScreenRight && c>=view.tracks) c=view.tracks-1;
			if (action==ScreenLeft && c<0) c=0;
			if (c<0 || c>=(isClassic()?view.tracks:int(doc.getNumChannels()))) return;
			cursor.channel=c;
			showTrack(c);
			return;
		}
		case CursorUp: case CursorDown:
			if (!player->isPlaying() && edit.getNumRows()) {
				if (isClassic() && editState.audition) {
					const auto &p=*edit.getPattern();
					if (p.patternData) for (int c=0;c<view.tracks && c<p.channum;++c) {
						const auto *slot=p.patternData+(row*p.channum+c)*BlockEditor::slotSize(p);
						if (!muted[c] && slot[0] && slot[0]<PatternTools::getNoteOffNote())
							player->playNote(c,slot[0],slot[1]?slot[1]:ins+1);
					}
				}
				moveRow(edit,action==CursorDown?1:-1);
			}
			return;
		case EnterHex: {
			if (!entry || player->isPlaying()) return;
			bool high=edit.getCursor().inner!=2;
			if (edit.writeInstrument(high?PatternEditor::NibbleTypeHigh:PatternEditor::NibbleTypeLow,inputValue(),true)) {
				edit.getCursor().inner=high?2:0;
				if (!high) moveRow(edit,prefs.step);
			}
			return;
		}
		case InsertCell: case DeleteCell:
			if (prefs.medKeys && (!entry || player->isPlaying())) return;
			if (action==InsertCell) edit.insertNote(edit.getCursor().channel,edit.getCursor().row);
			else edit.deleteNote(edit.getCursor().channel,edit.getCursor().row);
			return;
		case PreviewNote: case NoteOff: case EraseNote: case EnterNote: {
			const int transpose=isClassic() && (doc.getModule()->header.flags&XModule::MODULE_MEDTIMING) ? 24 : 0;
			int pitch=prefs.octave*12+noteKey+1+transpose;
			// Align high MED notes with the loader's octave folding. XM
			// entries outside the note range retain the normal editor guard.
			if (transpose) while (pitch>=PatternTools::getNoteOffNote()) pitch-=12;
			if (trans.picking && (action==EnterNote || action==PreviewNote)) {
				if (pitch>0 && pitch<PatternTools::getNoteOffNote()) {
					trans.note[trans.picking-1]=pitch;
					trans.picking=0;
				}
				return;
			}
			if (alt<0 && (action==PreviewNote || action==EnterNote) &&
			    mappedInput(MEDMappedCell::keyboardKey(doc.getModule()->header,pitch),pitch,-1,noteKey,action==PreviewNote))
				return;
			const bool live=recording && action==EnterNote && player->isPlayingPattern();
			if (action==EnterNote && player->isPlaying() && !live) return;
			if (action==PreviewNote || action==NoteOff || (prefs.medKeys && action==EnterNote)) {
				int key=action==NoteOff ? PatternTools::getNoteOffNote() : pitch;
				if ((action!=NoteOff && key>=PatternTools::getNoteOffNote()) || edit.getCursor().channel>=int(doc.getNumChannels())) return;
				previewChannel=action==PreviewNote ? edit.getCursor().channel : -1;
				player->playNote(edit.getCursor().channel,key,ins+1);
				if (!entry) return;
			}
			if (!entry || (!live && player->isPlaying()) || !edit.getNumRows()) return;
			if (edit.getCursor().channel>=int(doc.getNumChannels())) return;
			int note=pitch;
			if (action==EraseNote) note=0xff;
			else if (action==NoteOff) note=PatternTools::getNoteOffNote();
			else if (note>=PatternTools::getNoteOffNote()) return;
			edit.setCurrentInstrument(ins+1);
			bool written;
			if (alt>=0) {
				written=edit.editPattern([&](TXMPattern &p) {
					const int ch=edit.getCursor().channel;
					if (!p.patternData || ch>=p.channum || row>=p.rows) return false;
					auto *slot=p.patternData+(row*p.channum+ch)*BlockEditor::slotSize(p);
					slot[0]=note;
					slot[1]=ins+1;
					program.apply(p,alt,ch,row,view.tracks);
					return true;
				});
			} else written=edit.writeNote(note,true);
			if (written && !live) {
				if (action==EnterNote && alt<0) advanceNote(noteKey);
				else advanceEdit();
			}
			return;
		}
		case SetRow: case GridSelect: case SelectRange: {
			const int width=isClassic()?ClassicGrid(view.tracks,options.eightColumns).columns:gridTracks();
			int r=inputValue();
			if (action!=SetRow) {
				int c=firstTrack+inputValue()%width;
				r=row+inputValue()/width-(isClassic()?ClassicGrid::Center:gridRows()/2);
				if (c>=view.tracks || r<0 || r>=edit.getNumRows()) return;
				if (action==SelectRange) {
					edit.setSelectionStart(edit.getCursor());
					edit.getSelection().start.inner=0;
					edit.getSelection().end={c,r,7};
					return;
				}
				edit.resetSelection();
				editState.column=0;
				edit.getCursor().channel=c;
			}
			if (r>=0 && r<edit.getNumRows()) {
				player->stop();
				edit.getCursor().row=r;
			}
			return;
		}
		case AddInstrument: case RemoveInstrument: {
			if (action==AddInstrument) {
				if (doc.allocateInstrument()<0) { message("Instrument limit reached."); return; }
			} else {
				if (doc.getNumInstruments()<=1) { message("Keep at least one instrument."); return; }
				if (!confirm("Remove the last instrument?")) return;
				doc.freeInstrument();
			}
			if (ins<0 || ins>=doc.getNumInstruments()) {
				doc.setCurrentInstrumentIndex(doc.getNumInstruments()-1);
				doc.setCurrentSampleIndex(0);
				doc.reloadSample(doc.getCurrentInstrumentIndex(),0);
			}
			refreshLists(doc);
			return;
		}
		case FirstInstrument: case LastInstrument: case LastUsedInstrument: case InstrumentUp: case InstrumentDown:
		case SetInstrument: case PrevInstrument: case NextInstrument: {
			int i=action==SetInstrument ? inputValue()-1 : ins+(action==NextInstrument ? 1:-1);
			if (action==FirstInstrument) i=0;
			if (action==LastInstrument) i=doc.getNumInstruments()-1;
			if (action==LastUsedInstrument) {
				for (i=doc.getNumInstruments()-1;i>0;--i) {
					int slot=0;
					while (slot<doc.getNumSamples(i) && !doc.getSampleInfo(i,slot)->samplen) ++slot;
					if (slot<doc.getNumSamples(i)) break;
				}
			}
			if (action==InstrumentUp) i=ins>16 ? ins-16 : 0;
			if (action==InstrumentDown) i=ins+16<doc.getNumInstruments() ? ins+16 : doc.getNumInstruments()-1;
			selectInstrument(i);
			return;
		}
		case SetSample:
			if (ins>=0 && ins<doc.getNumInstruments() && inputValue()>=0 && inputValue()<doc.getNumSamples(ins)) {
				doc.setCurrentSampleIndex(inputValue());
				doc.reloadSample(ins,inputValue());
			}
			return;
		case PrevTracks: case NextTracks: {
			const int step=options.eightColumns?8:16;
			const int target=firstTrack+(action==NextTracks?step:-step);
			if (target>=0 && target<view.tracks) firstTrack=target;
			return;
		}
		case ToggleTempoMode: {
			auto &h=doc.getModule()->header;
			if (view.bpm<1 || view.bpm>240) {
				message("SPD needs a tempo from 1 to 240.");
				return;
			}
			unsigned beat=h.medSPD() ? (h.med.savedBeat ? h.med.savedBeat : 8) : 0;
			h.setMEDTempo(view.bpm,beat);
			player->setSpeed(h.speed,h.tempo);
			estimate=-1;
			doc.setChanged();
			return;
		}
		case SetBPM: case SetTicks: case Slower: case Faster: case FewerTicks: case MoreTicks:
			estimate=-1;
			player->getSpeed(bpm,ticks);
			if (isClassic() && doc.getModule()->header.medSPD()) {
				auto &h=doc.getModule()->header;
				int rate=action==SetBPM ? inputValue() : view.bpm+(action==Faster)-(action==Slower);
				int length=action==SetTicks ? inputValue() : ticks+(action==MoreTicks)-(action==FewerTicks);
				if (rate<1 || rate>240 || length<1 || length>32) return;
				h.setMEDTempo(rate,0);
				player->setSpeed(h.speed,length);
				doc.setChanged();
				return;
			}
			if (isClassic() && doc.getModule()->header.medRowsPerBeat) {
				auto &h=doc.getModule()->header;
				int rate=action==SetBPM ? inputValue() : view.bpm+(action==Faster)-(action==Slower);
				int beat=action==SetTicks ? inputValue() : h.medRowsPerBeat+(action==MoreTicks)-(action==FewerTicks);
				if (rate<1 || beat<1 || beat>32 || (rate*beat+2)/4>XModule::MED_MAX_BPM) return;
				h.setMEDTempo(rate,beat);
				player->setSpeed(h.speed,ticks);
				doc.setChanged();
				return;
			}
			player->setSpeed(action==SetBPM ? inputValue() : bpm+(action==Faster)-(action==Slower),
			                 action==SetTicks ? inputValue() : ticks+(action==MoreTicks)-(action==FewerTicks));
			doc.setChanged();
			return;
		case Channels4: case Channels5: case Channels6: case Channels7: case Channels8:
		case SplitHQ: {
			if (player->isPlaying()) return;
			auto &h=doc.getModule()->header;
			if (action==SplitHQ) h.med.highQuality=!h.med.highQuality;
			else {
				unsigned mode=4+action-Channels4;
				if (h.med.spd && h.med.rawSpeed) {
					h.med.channels=mode;
					player->setSpeed(h.medTempo(h.med.rawSpeed),h.tempo);
				} else if (!h.medRowsPerBeat && mode>4 && h.med.channels<=4) {
					h.med.beforeSplit=h.speed;
					if (!h.med.rawSpeed) {
						unsigned best=1;
						for (unsigned s=2;s<=10;++s)
							if (abs(int(MEDSettings::bpm(s))-h.speed)<abs(int(MEDSettings::bpm(best))-h.speed)) best=s;
						h.med.rawSpeed=best;
					}
					player->setSpeed(MEDSettings::bpm(h.med.rawSpeed),h.tempo);
				} else if (!h.medRowsPerBeat && mode==4 && h.med.channels>4 && h.med.beforeSplit)
					player->setSpeed(h.med.beforeSplit,h.tempo);
				h.med.channels=mode;
				estimate=-1;
				doc.setChanged();
			}
			return;
		}
		case MoreChannels: case FewerChannels: {
			int n=int(doc.getNumChannels())+(action==MoreChannels?1:-1);
			if (!player->isPlaying() && n>=1 && n<=TrackerConfig::numPlayerChannels) {
				doc.setNumChannels(n);
				if (edit.getCursor().channel>=n) edit.getCursor().channel=n-1;
			}
			return;
		}
		case MoreRows: case FewerRows: {
			int n=edit.getNumRows()+(action==MoreRows?1:-1);
			if (n>=1 && n<=256) { edit.resizePattern(n); estimate=-1; }
			return;
		}
		case NextOctave: if (prefs.octave<7) ++prefs.octave; return;
		case PrevOctave: if (prefs.octave>0) --prefs.octave; return;
		case MoreStep: if (prefs.step<16) ++prefs.step; return;
		case LessStep: if (prefs.step>0) --prefs.step; return;
		case PrevBlock: case NextBlock:
			if (!isClassic() || action==PrevBlock || block+1<doc.getModule()->header.patnum)
				selectBlock(block+(action==NextBlock?1:-1));
			return;
		case Longer: if (!player->isPlaying()) doc.increaseSongLength(); break;
		case Shorter: if (!player->isPlaying()) doc.decreaseSongLength(); break;
		case IncRepeat: doc.increaseRepeatPos(); return;
		case DecRepeat: doc.decreaseRepeatPos(); return;
		case SeqOrder: case CloneOrder:
			if (player->isPlaying()) return;
			if (doc.seqCurrentOrderPosition(order,action==CloneOrder)) ++index;
			break;
		case SetOrder:
			if (inputValue()<0) return;
			index=inputValue();
			break;
		case PrevOrder: --index; break;
		case NextOrder: ++index; break;
		case FirstOrder: index=0; break;
		case LastOrder: index=doc.getNumOrders()-1; break;
		case InsertOrder: case InsertAdvance:
			if (player->isPlaying()) return;
			if (doc.insertNewOrderPosition(order) && isClassic())
				doc.getModule()->header.ord[index]=action==InsertOrder ? 0 : block;
			break;
		case DeleteOrder:
			if (afterLast || player->isPlaying()) return;
			doc.deleteOrderPosition(order);
			break;
		case IncBlock:
			if (player->isPlaying()) return;
			if (afterLast) {
				if (doc.insertNewOrderPosition(order)) doc.getModule()->header.ord[index]=0;
			} else if (!isClassic() || doc.getOrderPosition(order)+1<view.blockCount)
				doc.increaseOrderPosition(order);
			break;
		case DecBlock:
			if (player->isPlaying()) return;
			if (afterLast) {
				doc.decreaseSongLength();
				index=doc.getNumOrders();
			} else doc.decreaseOrderPosition(order);
			break;
		case Undo: if (edit.canUndo()) edit.undo(); return;
		case Redo: if (edit.canRedo()) edit.redo(); return;
		case CopyTrack: case CopyBlock: case CutTrack: case CutBlock: case PasteTrack: case PasteBlock: {
			auto clipboard=action<=PasteTrack ? PatternEditor::ClipBoardTypeTrack : PatternEditor::ClipBoardTypePattern;
			if (action==CopyTrack || action==CopyBlock) edit.copy(clipboard);
			else if (action==CutTrack || action==CutBlock) edit.cut(clipboard);
			else edit.paste(clipboard);
			return;
		}
		case InsertLine: edit.insertLine(edit.getCursor().row); return;
		case DeleteLine: edit.deleteLine(edit.getCursor().row); return;
		case Expand: edit.expandPattern(); estimate=-1; return;
		case Shrink: edit.shrinkPattern(); estimate=-1; return;
		case ApplyPatternEdit: applyPatternEdit(patternEdit()); return;
		case Advanced: case Transpose: case Optimize:
		case Volume: case OpenSection: case Instruments: case Samples: case Settings: case Quick: {
			TrackerSection request=action==OpenSection ? TrackerSection(inputValue()) :
				action==Advanced ? TrackerSection::Advanced : action==Transpose ? TrackerSection::Transpose :
				action==Optimize ? TrackerSection::Optimize :
				(action==Samples || action==Volume) ? TrackerSection::Sample : action==Instruments ?
				TrackerSection::Instrument : TrackerSection::Configuration;
			// Keep the target pattern and track fixed until Apply or Cancel.
			if (request==TrackerSection::Advanced || request==TrackerSection::Transpose ||
			    request==TrackerSection::Optimize) player->stop();
			openSection(request,doc,prefs,master.getCurrentDriverName());
			return;
		}
		case MessageEditor: case SynthEditor: case MEDSynth: case MEDHybrid:
			if (ins>=0 && ins<doc.getNumInstruments()) editSynth(doc,master,action);
			return;
		case SectionApplied: case SynthApplied:
			if (!prefs.medKeys) { editState.column=0; editState.alpha=false; }
			refreshLists(doc);
			return;
		case SoloVisible: {
			int active=firstTrack+inputValue();
			if (active>=int(doc.getNumChannels())) return;
			bool solo=!muted[active];
			for (unsigned i=0;i<doc.getNumChannels();++i)
				if (int(i)!=active && !muted[i]) solo=false;
			for (unsigned i=0;i<doc.getNumChannels();++i)
				player->muteChannel(i,muted[i]=!solo && int(i)!=active);
			return;
		}
		case About: message(MILKYTRACKER_VERSION_STRING); return;
		default:
			if (action==MuteVisible || (action>=Mute0 && action<=Mute15)) {
				int c=action==MuteVisible ? firstTrack+inputValue() : (firstTrack&~15)+action-Mute0;
				if (c<int(doc.getNumChannels())) {
					muted[c]=!muted[c];
					player->muteChannel(c,muted[c]);
				}
			}
			return;
		}
		if (action==Longer || action==Shorter || action==SeqOrder || action==CloneOrder ||
		    action==InsertOrder || action==InsertAdvance || action==DeleteOrder ||
		    action==IncBlock || action==DecBlock) estimate=-1;
		afterLast=isClassic() && index>=doc.getNumOrders();
		if (index<0) index=0;
		if (index>=doc.getNumOrders()) index=doc.getNumOrders()-1;
		doc.setCurrentOrderIndex(index);
		if (!isClassic()) selectBlock(doc.getOrderPosition(index));
	}

	void update(unsigned now,bool edited)
	{
		const XModule &m=*editor->getModule();
		const bool playing=player->isPlaying();
		PatternEditor &edit=*editor->getPatternEditor();
		mp_sint32 order=editor->getCurrentOrderIndex(),row=edit.getCursor().row,bpm,ticks;
		if (playing && (isClassic() || prefs.follow)) {
			afterLast=false;
			player->getPosition(order,row);
			if (order<0 || order>=m.header.ordnum) order=0;
			editor->setCurrentOrderIndex(order);
			if (!player->isPlayingPattern() && m.header.ord[order]!=editor->getCurrentPatternIndex())
				selectBlock(m.header.ord[order]);
			if (row>=0 && row<edit.getNumRows()) edit.getCursor().row=row;
		}
		if (playing && !wasPlaying) start=now-elapsed;
		if (playing) elapsed=now-start;
		wasPlaying=playing;
		const bool classic=isClassic();
		const TXMPattern &p=*edit.getPattern();
		const int tracks=classic && p.medTracks && p.medTracks<m.header.channum ? p.medTracks : m.header.channum;
		if (firstTrack>=tracks) firstTrack=0;
		if (classic) {
			const bool history=showEffect(History), bars=showEffect(Meters);
			if (!history) {
				memset(view.meters.instruments,0,sizeof(view.meters.instruments));
				memset(view.meters.pitches,0,sizeof(view.meters.pitches));
			}
			if (!bars || firstTrack!=view.firstTrack)
				memset(view.meters.channels,0,sizeof(view.meters.channels));
			// PAL vertical blanks, independent of how often MUI paints.
			unsigned frames=(now-lastDecay)/20;
			lastDecay+=frames*20;
			bool changed=view.meters.decay(frames);
			NoteEvents::Start event;
			int offset=(m.header.flags&XModule::MODULE_MEDTIMING) ? m.header.med.noteOffset : 36;
			offset+=m.header.med.playTranspose;
			while (notes.pop(event)) {
				view.meters.trigger(history ? event.instrument : 0,event.note-offset,
				                    bars ? int(event.channel)-firstTrack : -1,event.volume);
				changed=true;
			}
			if (!playing && changed) edited=true;
		}
		if (!needsUpdate(now,playing,edited)) return;
		// Reuse already formatted rows during playback. Only rows entering
		// the viewport need conversion until an edit or pattern change.
		int advance=edit.getCursor().row-view.row;
		const int visibleRows=classic ? ClassicGrid::Rows : gridRows();
#ifdef MILKY_MUI_OCTAMED
		const bool notation=notationActive();
		const bool gridVisible=patternVisible();
		const bool sameBar=!edited && notationReady && playing && view.playing &&
			view.block==editor->getCurrentPatternIndex() && view.tracks==tracks && view.rowCount==edit.getNumRows();
		notationReady=notation;
#else
		const bool gridVisible=true;
#endif
		const bool reuse=gridVisible && gridReady && !edited && playing && view.playing && advance>=0 && advance<visibleRows &&
			view.block==editor->getCurrentPatternIndex() && view.firstTrack==firstTrack &&
			view.tracks==tracks && view.rowCount==edit.getNumRows();
		const int retained=reuse ? visibleRows-advance : 0;
		if (retained && advance) {
			if (classic) memmove(view.rows,view.rows+advance,retained*sizeof(view.rows[0]));
			else memmove(view.lines,view.lines+advance,retained*sizeof(view.lines[0]));
		}
		// Leave the scrolling frame to the native blitter. Stagger signal
		// updates between row advances to keep the PAL audio deadline.
		const bool stagger=!edited && !isClassic() && playing && view.playing &&
			view.firstTrack==firstTrack && view.tracks==m.header.channum;
		const bool keepScopes=!showScopes() || (stagger && (advance || !reuse));
		const bool spread=stagger && !keepScopes;
		if (!stagger) {
			memset(view.levels,0,sizeof(view.levels));
			memset(view.trace,0,sizeof(view.trace));
		}
		memset(view.muted,0,sizeof(view.muted));
		if (gridVisible && classic && retained<visibleRows)
			memset(view.rows+retained,0,(visibleRows-retained)*sizeof(view.rows[0]));
		view.block=editor->getCurrentPatternIndex();
		view.tracks=tracks;
		if (classic && edit.getCursor().channel>=tracks) edit.getCursor().channel=tracks-1;
		if (!isClassic() && firstTrack+gridTracks()>view.tracks)
			firstTrack=view.tracks>gridTracks() ? view.tracks-gridTracks() : 0;
		view.firstTrack=firstTrack;
		player->getSpeed(bpm,ticks);
		view.seconds=elapsed/1000;
		view.estimate=estimate;
		view.mainVolume=player->getSongMainVolume()*64/255;
		if (classic) {
			if (edited) {
				view.trans=trans;
				view.playTranspose=m.header.med.playTranspose;
				snprintf(view.annotation,sizeof(view.annotation),"%.70s",m.message?m.message:"");
				for (int i=0;i<2;++i) {
					int n=trans.note[i];
					if (n>24 && (m.header.flags&XModule::MODULE_MEDTIMING)) n-=24;
					if (n) PatternTools::getNoteName(view.transposeNotes[i],n);
					else strcpy(view.transposeNotes[i],"---");
				}
			}
			view.volumeTrack=volumeTrack;
			view.masterVolume=XModule::vol255to64(m.header.mainvol);
			for (int i=0;i<16;++i) view.trackVolumes[i]=m.header.trackVolume((firstTrack&~15)+i);
		}
		view.follow=prefs.follow;
		view.wrap=prefs.wrap;
		view.order=order+int(afterLast);
		view.orderCount=m.header.ordnum;
		view.blockCount=m.header.patnum;
		view.row=edit.getCursor().row;
#ifdef MILKY_MUI_OCTAMED
		if (notation && (!sameBar || view.bar.first!=view.row/score.notation.rows()*score.notation.rows())) {
			view.score=score;
			MEDScore::read(view.bar,score,p,view.row,tracks,MEDScore::base(m.header));
		}
#endif
		view.bpm=bpm;
		view.ticks=ticks;
		view.soundMode=m.header.med.channels ? m.header.med.channels : m.header.channum<4 ? 4 : m.header.channum;
		view.splitHQ=m.header.med.highQuality;
		view.spd=m.header.medSPD();
		if (isClassic() && view.spd) {
			view.bpm=m.header.med.rawSpeed;
			if (!view.bpm || m.header.medTempo(view.bpm)!=unsigned(bpm)) view.bpm=m.header.medSpeedFor(bpm);
		} else if (isClassic() && m.header.medRowsPerBeat) {
			view.ticks=m.header.medRowsPerBeat;
			view.bpm=m.header.medTempo(m.header.medBPM)==unsigned(bpm) ? m.header.medBPM : (bpm*4+view.ticks/2)/view.ticks;
		}
		view.playing=playing;
		view.patternPlay=player->isPlayingPattern();
		view.decimal=classic && m.header.med.decimalVolume;
		view.filter=player->getAmigaFilter();
		view.stSlides=!m.header.med.slideFirstTick;
		view.entry=entry;
		view.options=options;
		view.medKeys=prefs.medKeys;
		view.chord=chord;
		view.chordReset=chordReset;
		view.echoDistance=echoDistance;
		view.echoMinimum=echoMinimum;
		if (classic) for (int i=0;i<16;++i) view.selectedTracks[i]=selectedTracks[(firstTrack&~15)+i];
		view.instrumentEnabled=edit.isInstrumentEnabled();
		view.repeat=editor->getRepeatPos();
		view.octave=prefs.octave;
		view.step=prefs.step;
		memcpy(view.orders,m.header.ord,view.orderCount);
		view.instruments=m.header.insnum;
		view.cursor=edit.getCursor().channel;
		view.rowCount=edit.getNumRows();
		view.factor=factor;
		if (classic) {
			auto &e=view.editing;
			e=editState;
			e.program=program.current();
			e.spacing=prefs.step?prefs.step:savedStep;
			unsigned effects;
			if (auto *slot=program.key().singleCell(effects)) {
				cell(e.contents,slot,effects,true,(m.header.flags&XModule::MODULE_MEDTIMING)!=0,view.decimal);
				if (e.program>=10) memset(e.contents,'-',5);
			} else strcpy(e.contents,program.key().empty()?"--- 00000":"  Range  ");
			if (e.alpha) strcpy(e.contents," A - V  ");
			const auto &s=edit.getSelection();
			e.firstRow=std::min(s.start.row,s.end.row);
			e.lastRow=std::max(s.start.row,s.end.row);
			e.firstTrack=std::min(s.start.channel,s.end.channel);
			e.lastTrack=std::max(s.start.channel,s.end.channel);
		}
		if (classic) for (int i=0;i<ClassicGrid::Rows;++i) {
			int r=view.row+i-ClassicGrid::Center;
			view.highlighted[i]=r>=0 && r<p.rows && m.highlighted(view.block,r);
		}
		if (isClassic()) {
			for (int i=0;i<16;++i) view.muted[i]=muted[(firstTrack&~15)+i];
			if (playing && showEffect(Trace) && view.soundMode<=4)
				for (int c=0;c<ClassicMeters::Channels && firstTrack+c<view.tracks;++c)
					if (!player->getChannelLevel(firstTrack+c,view.trace[c]))
						memset(view.trace[c],0,sizeof(view.trace[c]));
		} else {
			// Direct DMA voices have no PCM mix buffer. Use short source peaks
			// for both sides, and only sample while the gauges are visible.
			if (!playing || !showPeaks()) view.peaks[0]=view.peaks[1]=0;
			else if (now-lastPeak>=60) {
				lastPeak=now;
				for (int &peak:view.peaks) peak=peak>64?peak-64:0;
				for (int c=0;c<view.tracks;++c) {
					int pan=128;
					int level=player->getChannelLevel(c,NULL,&pan);
					int left=level*(255-pan)/255,right=level*pan/255;
					if (left>view.peaks[0]) view.peaks[0]=left;
					if (right>view.peaks[1]) view.peaks[1]=right;
				}
			}
			int remaining=spread ? 2 : gridTracks();
			for (int i=0;i<gridTracks() && firstTrack+i<view.tracks;++i)
				view.muted[i]=muted[firstTrack+i];
			for (int j=0;!keepScopes && j<remaining;++j) {
				int i=spread ? nextScope : j;
				nextScope=(i+1)%gridTracks();
				if (firstTrack+i>=view.tracks || !playing || view.muted[i]) continue;
				memset(view.trace[i],0,sizeof(view.trace[i]));
				view.levels[i]=player->getChannelLevel(firstTrack+i,view.trace[i]);
			}
		}
		memset(view.title,0,sizeof(view.title));
		memset(view.instrument,0,sizeof(view.instrument));
		editor->getTitle(view.title,20);
		view.ins=editor->getCurrentInstrumentIndex()+1;
#ifdef MILKY_MUI_OCTAMED
		if (liveSynthActive()) liveSynth.refresh(*editor,view.live,edited);
		else liveSynth.leave();
#endif
		if (view.ins>0 && view.ins<=m.header.insnum)
			editor->getInstrumentName(view.ins-1,view.instrument,classic ? ModuleEditor::MAX_INSTEXT : 20);
		if (classic) view.details=instrumentDetails();
		for (char *name : {view.title,view.instrument})
			for (; *name; ++name) if ((unsigned char)*name<32) *name=' ';
		for (int i=retained;gridVisible && i<visibleRows;++i) {
			int r=view.row+i-(classic?ClassicGrid::Center:gridRows()/2);
			char *line=view.lines[i];
			if (!classic) memset(line,' ',80);
			if (r<0 || r>=p.rows || !p.patternData) continue;
			if (!classic) {
				char num[8];
				snprintf(num,sizeof(num),"%03d",r);
				memcpy(line,num,3);
			}
			for (int c=0;c<(classic?16:gridTracks()) && firstTrack+c<view.tracks && firstTrack+c<p.channum;++c) {
				const mp_ubyte *slot=p.patternData+(r*p.channum+firstTrack+c)*(2+p.effnum*2);
				char buf[10];
				cell(buf,slot,p.effnum,classic,classic && (m.header.flags&XModule::MODULE_MEDTIMING),view.decimal);
				if (classic && !options.noteB && buf[0]=='B') buf[0]='H';
				if (classic) memcpy(view.rows[i][c],buf,10);
				else memcpy(line+GridLeft+1+c*GridStride,buf,10);
			}
		}
		gridReady=gridVisible;
		draw(view);
	}

public:
	Session() : master(1),player(master.createPlayerController(false)),view() {}
	int loop(const char *file)
	{
		editState.vertical=1;
		if (initialMedKeys() || isClassic()) prefs.octave=1;
		if (isClassic()) ClassicPreferences::load(options,prefs,editState,savedStep,effects);
		if (initialMedKeys()) prefs.medKeys=true;
		bool classicLayout=false;
#ifdef MILKY_MUI_STANDARD
		if (!isClassic() && XMFile::exists(System::getConfigFileName())) {
			XMFile config(System::getConfigFileName());
			TrackerSettingsDatabase settings;
			if (settings.serialize(config)) classicLayout=settings.classicLayout();
		}
#endif
		if (!player || !openInterface(!file,classicLayout,options.depthTwo,effects)) return -1;
		TMixerSettings settings;
		settings.mixFreq=PlayerMaster::getPreferredSampleRate();
		settings.bufferSize=PlayerMaster::getPreferredBufferSize();
		settings.mixerVolume=256;
		settings.mixerShift=1;
		settings.resampler=4;
		settings.ramping=1;
		settings.numVirtualChannels=TrackerConfig::numVirtualChannels;
		settings.setAudioDriverName(PlayerMaster::getPreferredAudioDriverID());
		if (isClassic()) player->setNoteEvents(&notes);
		if (!master.applyNewMixerSettings(settings,false)) return -1;
		int index=-1;
		if (file && !selectMEDSong(MEDSongList(file),index)) file=NULL;
		auto song=file ? std::unique_ptr<ModuleEditor>(new ModuleEditor) : emptySong();
		if (file && !song->openSong(file,NULL,index)) {
			message("Could not load the requested module.");
			return -1;
		}
		attach(std::move(song));
		// Finish the initial gadget layout before starting the audio clock.
		update(PPGetTickCount(),true);
		if (!master.start()) {
			message("Could not start the audio driver.");
			return -1;
		}
		if (file && !player->followsExternalClock()) command(Play);
		for (;;) {
#ifdef MILKY_AMIGA_PPC
			waitFrame();
#else
			auto *driver=static_cast<AudioDriverInterface_Amiga *>(const_cast<AudioDriverInterface *>(master.getCurrentDriver()));
			if (!driver || !driver->serviceAudioFrame()) {
				waitFrame();
				if (driver) driver->bufferAudio();
			}
#endif
			if (recording && !player->isPlayingPattern()) recording=false;
			bool midiChanged=false;
#ifdef MILKY_LINK
			midiChanged=TrackerLink::service(*player);
#endif
#ifdef MILKY_CAMD
			midiChanged|=AmigaMIDI::service(*player,this,[](void *session,int note,int volume) {
				static_cast<Session *>(session)->midiInput(note,volume);
			});
#endif
			Action action=poll();
			if (action==Quit && !editor->hasChanged()) break;
			// ASL, disk I/O, confirmations and the length estimator can block
			// this thread. Stop both clocks before leaving the audio loop.
			const bool transform=(action>=TransposeUp && action<=DeleteInstrumentNotes) ||
				action==ReplaceInstrument || action==SwapInstruments || action==ReplaceNote || action==SwapNotes;
			const bool bankEdit=action>=WaveLength && action<=WaveReset;
			const bool blocking=bankEdit || transform || (action>=ListAddDir && action<=SavePathsSystem) || (action==SetAnnotation && editor->getModule()->message &&
				strlen(editor->getModule()->message)>70) || action==Open || action==Save || action==LoadInstrument ||
				action==SaveInstrument || action==LoadSample || action==SaveSample || action==MessageFile ||
				action==ClearAllConfirmed || action==ClearSequence || action==SaveClassicPrefs ||
				action==WorkbenchOpen || action==WorkbenchClose ||
				action==ClearSong || action==ClearInstrument || action==ClearSample ||
				action==RemoveInstrument || action==ApplyPatternEdit || action==EstimateTime ||
				(!player->isPlaying() && ((action>=AppendBlock && action<=JoinBlock) ||
				 (action>=Width4 && action<=Width16))) || action==About || action==Quit;
			if (blocking) {
				recording=false;
				chordEntry.cancel();
				player->stop();
				if (!master.stop(false) && bankEdit) {
					message("Cannot change wave buffers while audio is active.");
					action=None;
				}
				if (action==Quit && confirm("Discard unsaved changes and quit?")) break;
			}
			if (action!=None && action!=Quit) command(action);
			if (blocking && !master.start()) {
				message("Could not restart the audio driver.");
				return -1;
			}
			update(PPGetTickCount(),midiChanged || action!=None);
		}
		player->stop();
		master.stop(true);
		return 0;
	}
};
}

int run(const char *file)
{
	Session session;
	return session.loop(file);
}
}
