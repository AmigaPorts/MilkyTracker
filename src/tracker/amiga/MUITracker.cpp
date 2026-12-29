// Application-thread controller for the native backend. The document, pattern
// editor and audio engine are shared with the desktop tracker.
#include "MUIInterface.h"
#include "MEDShortcuts.h"
#include "MEDPlayCommands.h"
#include "MEDSampleEditor.h"
#include "MEDPageState.h"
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
#include "RecPosProvider.h"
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


namespace MUIInterface {
namespace {
struct SongFormat {
	Action action;
	const char *extension;
	ModuleEditor::ModSaveTypes type;
};

static const SongFormat &songFormatFor(const char *name,Action selected)
{
	static const SongFormat formats[]={
		{FormatXM,".xm",ModuleEditor::ModSaveTypeXM},
		{FormatMED,".med",ModuleEditor::ModSaveTypeMED},
		{FormatMOD,".mod",ModuleEditor::ModSaveTypeMOD},
		{FormatTMM,".tmm",ModuleEditor::ModSaveTypeTMM}
	};
	const char *ext=strrchr(name,'.');
	for (const auto &format:formats) {
		if (selected==format.action || (selected==None && ext && !strcasecmp(ext,format.extension)))
			return format;
	}
	return formats[0];
}

class Session : private MEDPageState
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

	// Raw keyboard offsets occupy 0..23. The pointer has one independent
	// held key, even if the octave or selected instrument changes.
	enum { PianoSource=MEDChordEntry::MidiBase-1 };
	struct PianoVoice {
		int channel=-1,instrument=0,row=-1,order=-1;
		void hold(int track,int ins,int r=-1,int o=-1)
		{
			channel=track; instrument=ins; row=r; order=o;
		}
	} preview;

	void playLocal(int source,int track,int note,int ins,int volume,int row=-1,int order=-1)
	{
		if (source==PianoSource) preview.hold(track,ins,row,order);
		else if (preview.channel==track) preview.channel=-1;
		player->playNote(track,note,ins,volume);
	}

	bool mappedInput(int key,int pitch,int volume,int source)
	{
		const auto *binding=editor->inputMap.lookup(key);
		if (!binding) return false;
		if (binding->function!=MEDInputMap::Note) {
			mapFunction(binding->function);
			return true;
		}
		auto &edit=*editor->getPatternEditor();
		const auto &header=editor->getModule()->header;
		const int track=edit.getCursor().channel,row=edit.getCursor().row;
		if (track<0 || track>=int(editor->getNumChannels())) return true;
		int note=MEDMappedCell::pitch(header,*binding,key,pitch);
		int ins=editor->getCurrentInstrumentIndex()+1;
		if (binding->keep[1]!=63) ins=binding->merge(1,ins)&63;
		if (liveRecording()) {
			recordNote(source,track,note,ins,volume,binding);
			return true;
		}
		if (note && ins>0 && ins<=editor->getNumInstruments()) {
#ifdef MILKY_CAMD
			if (source>=MEDChordEntry::MidiBase) auditionMidi(key,track,note,ins,volume);
			else
#endif
			playLocal(source,track,note,ins,volume);
		}
		if (entry && !player->isPlaying() && edit.getNumRows()) {
			bool written=edit.editPattern([&](TXMPattern &p) {
				return MEDMappedCell::write(header,p,track,row,*binding,note,ins);
			});
			if (written) advanceNote(source);
		}
		return true;
	}
	bool recordKeyOff=true,recordDelay=false,roundRows=false;
	bool liveRecording() const
	{
		if (!recording || !player->isPlaying() || player->isPlayingRowOnly()) return false;
		if (recording==RecordSong) return !player->isPlayingPattern();
		return player->isPlayingPattern(editor->getCurrentPatternIndex());
	}

	// The player may have crossed an order boundary since the last GUI
	// refresh. Both local keys and CAMD must target the sounding block.
	void recordNote(int source,int track,int pitch,int ins,int volume,const MEDInputMap::Entry *binding,int alt=-1)
	{
		RecPosProvider take(*player,roundRows && !recordDelay);
		const auto pos=take.position();
		const int channel=player->getNextRecordingChannel(track,take.tracks(pos.order));
		if (channel<0 || pos.row<0) return;
		const bool sounds=pitch && ins>0 && ins<=editor->getNumInstruments();
		if (!take.writeNote(pos,channel,pitch,ins,sounds ? volume : -1,binding,recordDelay)) return;
		if (alt>=0) program.apply(*take.patternAt(pos.order),alt,channel,pos.row,take.tracks(pos.order));
		if (sounds) {
#ifdef MILKY_CAMD
			if (source>=MEDChordEntry::MidiBase)
				auditionMidi(source-MEDChordEntry::MidiBase,channel,pitch,ins,volume,pos.row,pos.order);
			else
#endif
			playLocal(source,channel,pitch,ins,volume,pos.row,pos.order);
		}
		editor->getPatternEditor()->getCursor().channel=channel;
		showTrack(channel);
		editor->setChanged();
	}
	void recordRelease(int channel,int order,int row)
	{
		if (row<0 || !liveRecording() || !recordKeyOff) return;
		RecPosProvider take(*player,roundRows && !recordDelay);
		if (take.writeRelease(take.position(),channel,order,row,recordDelay))
			editor->setChanged();
	}
#ifdef MILKY_CAMD
	void auditionMidi(int key,int track,int pitch,int ins,int volume,int recordRow=-1,int recordOrder=-1)
	{
		const int channel=player->auditionMidi(key,track,pitch,ins,volume,recordRow,recordOrder);
		if (preview.channel==channel) preview.channel=-1;
	}
	void midiInput(int key,int volume)
	{
		if (unsigned(key)>=MEDInputMap::Keys) return;
		int source=MEDChordEntry::MidiBase+key;
		auto &edit=*editor->getPatternEditor();
		if (!volume) {
			const auto voice=player->releaseMidi(key);
			if (voice.instrument) recordRelease(voice.channel,voice.order,voice.row);
			finishChord(source);
			return;
		}
		// Still deliver key releases when a dialog has taken focus.
		if (!acceptsNotes()) return;
		int pitch=key-11;
		if (mappedInput(key,pitch,volume,source) || pitch<1 || pitch>96) return;
		int track=edit.getCursor().channel,ins=editor->getCurrentInstrumentIndex()+1;
		if (track<0 || track>=int(editor->getNumChannels()) || ins<1 || ins>editor->getNumInstruments()) return;
		if (liveRecording()) {
			recordNote(source,track,pitch,ins,volume,nullptr);
			return;
		}
		auditionMidi(key,track,pitch,ins,volume);
		if (!entry || player->isPlaying() || !edit.getNumRows()) return;
		edit.setCurrentInstrument(ins);
		if (edit.writeNote(pitch,true)) advanceNote(source);
	}
#endif
	unsigned lastDecay=0;
	PlayerMaster master;
	PlayerController *player;
	bool muted[TrackerConfig::MAXCHANNELS]={};
#ifdef MILKY_MUI_OCTAMED
	LiveSynthController liveSynth;
	MEDSampleEditor pcm;
	bool sampleVisible=false;
	bool notationReady=false;
#endif
	Preferences prefs;
	ClassicOptions options;
	MEDFileDialog standardFiles;
	bool effects[4]={true,true,true,false};
	int savedStep=1;
	MEDChordEntry chordEntry;
	int nextScope=0;
	unsigned start=0, elapsed=0;
	unsigned lastPeak=0;
	EditView editState={};
	MEDPreferences::Layout editorLayout() const
	{
		return isClassic() ? MEDPreferences::Layout::Classic : MEDPreferences::Layout::Standard;
	}
	int editBank() const
	{
		return (isClassic() ? firstTrack : editor->getPatternEditor()->getCursor().channel)&~15;
	}
	EditView editView() const
	{
		auto e=editState;
		const auto &header=editor->getModule()->header;
		e.octave=prefs.octave+(isClassic()?0:1);
		e.entry=entry;
		e.automatic=prefs.step!=0;
		e.spacing=prefs.step ? prefs.step : savedStep;
		e.readTracks(muted,editBank(),view.tracks);
		describeProgram(e,header.flags&XModule::MODULE_MEDTIMING,header.med.decimalVolume);
		return e;
	}
	bool wasPlaying=false;
	int formattedRows=0;
	bool entry=false;
	Action recording=None;
	View view;

	static std::unique_ptr<ModuleEditor> emptySong()
	{
		return std::unique_ptr<ModuleEditor>(isClassic() ?
			new ModuleEditor(4,ModuleEditor::ModSaveTypeMED) : new ModuleEditor);
	}

	void applyPlaybackMode()
	{
		using P=PlayerController;
		const auto &h=editor->getModule()->header;
		const auto automatic=(h.flags & XModule::MODULE_MEDTIMING) && h.med.channels ?
			P::PlayMode_OctaMED4 : P::PlayMode_FastTracker2;
		const P::PlayModes modes[]={automatic,P::PlayMode_FastTracker2,P::PlayMode_ProTracker2,
		                            P::PlayMode_ProTracker3,P::PlayMode_OctaMED4};
		player->switchPlayMode(modes[prefs.playback]);
	}

	void attach(std::unique_ptr<ModuleEditor> song)
	{
		// Keep the previous document alive until the player has switched.
		editor.swap(song);
		resetPlayback();
	}

	void resetPlayback()
	{
#ifdef MILKY_MUI_OCTAMED
		pcm.reset();
		sampleVisible=false;
#endif
		memset(muted,0,sizeof(muted));
		editor->setCurrentOrderIndex(0);
		editor->setCurrentPatternIndex(editor->getOrderPosition(0));
		editor->reloadCurrentPattern();
		editor->setCurrentInstrumentIndex(0);
		editor->setCurrentSampleIndex(0);
		if (editor->getNumInstruments()) editor->reloadSample(0,0);
		editor->setPlayerController(player);
		applyPlaybackMode();
		player->attachModuleEditor(editor.get());
		player->resetMainVolume();
		for (int i=0;i<TrackerConfig::numPlayerChannels;++i) player->muteChannel(i,false);
		editor->attachPlayerCriticalSection(player->getCriticalSection());
		resetDocumentState();
		auto &med=editor->getModule()->header.med;
		loadColors(med.hasPalette ? med.colors : NULL);
		if (isClassic()) {
			notes.discard();
			view.meters=ClassicMeters();
			lastDecay=PPGetTickCount();
#ifdef MILKY_MUI_OCTAMED
			if (!med.notation.initialized) med.notation.reset();
			resetScore(med.notation);
			liveSynth.leave();
			view.live={};
#endif
		}
		editState.column=0;
		editState.alpha=false;
		entry=false;
		recording=None;
		chordEntry.cancel();
		preview.channel=-1;
		elapsed=0;
		wasPlaying=false;
		refreshLists(*editor);
	}

	void selectBlock(int index)
	{
		if (index<0 || index>=ModuleEditor::MAX_PATTERNS) return;
		if (index!=editor->getCurrentPatternIndex()) {
			chordEntry.cancel();
			editor->getPatternEditor()->resetSelection();
		}
		editor->setCurrentPatternIndex(index);
		editor->reloadCurrentPattern();
		PatternEditor &edit=*editor->getPatternEditor();
		if (edit.getCursor().row>=edit.getNumRows()) edit.getCursor().row=0;
	}

	void loadOrSave(Action action,const MEDFileView *selection)
	{
		const bool save=action==Save || action==SaveInstrument || action==SaveSample;
		const bool instrument=action==LoadInstrument || action==SaveInstrument;
		const bool sample=action==LoadSample || action==SaveSample;
		const int i=editor->getCurrentInstrumentIndex(), s=editor->getCurrentSampleIndex();
		if ((sample || instrument) && (i<0 || i>=editor->getNumInstruments())) return;
		if (!save && (sample || instrument) && sampleListEntry()) {
			const char *error=libraryLoad(*editor,action,fileName(action),sampleListEntry(),options.addPaths);
			if (error) message(error);
			else refreshLists(*editor);
			return;
		}
		if (sample && (s<0 || s>=editor->getNumSamples(i))) return;
		if (action==SaveSample && !editor->getSampleEditor()->isEditableSample()) {
			message("Select a non-empty sample.");
			return;
		}
		MEDFileView request=selection ? *selection : MEDFileView();
		request.command=action;
		const char *suffix=selection && save ? request.extension() : nullptr;
		PPSystemString path(fileName(action,suffix));
		const char *name=path.getStrBuffer();
		if (!name || !*name) {
			if (isClassic()) message("Select a file or enter a filename.");
			return;
		}
		const SongFormat &songFormat=songFormatFor(name,selection ? request.format : None);
		if (suffix) {
			const char *ext=strrchr(name,'.');
			const bool sampleExtension=sample && request.sample==SampleIFF && ext && !strcasecmp(ext,".8svx");
			if (!sampleExtension && (!ext || strcasecmp(ext,suffix))) {
				path.append(suffix);
				name=path.getStrBuffer();
			}
		}
		if (save && XMFile::exists(name)) {
			if (MEDSongList(name).multiple()) {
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
				int channels=editor->getNumSampleChannels(name);
				ok=channels>0 && editor->loadSample(name,i,s,channels>1 ? -1 : 0);
			}
			if (ok && !save) {
				if (instrument) editor->setCurrentSampleIndex(0);
				if (options.addPaths && strlen(name)<=ModuleEditor::MAX_INSTEXT)
					editor->setInstrumentName(i,name,MP_MAXTEXT);
				editor->reloadSample(i,editor->getCurrentSampleIndex());
				refreshLists(*editor);
			}
		} else {
			MEDSaveScope scope=MEDSaveScope::CurrentSong;
			if (songFormat.type==ModuleEditor::ModSaveTypeMED && editor->hasMEDCollection()) {
				scope=chooseMEDSaveScope(editor->canSaveAllMEDSongs());
				if (scope==MEDSaveScope::Cancel) return;
			}
			ok=editor->saveSong(name,songFormat.type,options.includeInfo,options.removePaths,scope);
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

	void selectInstrument(int i)
	{
		if (i<0 || i>=editor->getNumInstruments() || i==editor->getCurrentInstrumentIndex()) return;
		editor->setCurrentInstrumentIndex(i);
		editor->setCurrentSampleIndex(0);
		editor->reloadSample(i,0);
		refreshLists(*editor);
	}

	void moveField(Action action)
	{
		auto &pos=editor->getPatternEditor()->getCursor();
		const int width=ClassicGrid(view.tracks,options.eightColumns).columns;
		MEDFields(editor->getNumInstruments()).move(action,pos.channel,editState.column,view.tracks,width);
		showTrack(pos.channel);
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
		c=nextChordTrack(chordEntry,source,c,view.tracks);
		showTrack(c);
	}

	void finishChord(int source)
	{
		auto &c=editor->getPatternEditor()->getCursor().channel;
		const int next=finishChordTrack(chordEntry,source,c,view.tracks);
		if (next<0 || !entry || player->isPlaying() || !acceptsNotes()) return;
		c=next;
		advanceEdit();
		if (!isClassic()) showTrack(editor->getPatternEditor()->getCursor().channel);
	}

	void advanceEdit()
	{
		auto &edit=*editor->getPatternEditor();
		auto &pos=edit.getCursor();
		const auto &e=editState;
		if (!isClassic() && !editState.useEditAdvance) { moveRow(edit,prefs.step); return; }
		if (view.tracks<1) return;
		const int fields=isClassic() ? MEDFields(editor->getNumInstruments()).count : MEDStandardFields::Count;
		e.step(pos,editState.column,fields,view.tracks,edit.getNumRows(),prefs.step,prefs.wrap);
		showTrack(pos.channel);
	}

	void editCommand(Action action)
	{
		auto &edit=*editor->getPatternEditor();
		auto &e=editState;
		auto &pos=edit.getCursor();
		const int track=pos.channel, row=pos.row;
		auto &p=*edit.getPattern();
		if (e.toggle(action)) {
			if (action!=AuditionRow) editState.useEditAdvance=true;
			return;
		}
		switch (action) {
		case TracksOn: case TracksOff:
			for (int i=editBank(),end=i+16;i<view.tracks && i<end;++i) {
				muted[i]=action==TracksOff;
				player->muteChannel(i,muted[i]);
			}
			return;
		case FieldLeft: case FieldRight: moveField(action); return;
		case SpaceDelete: e.spaceDelete=!e.spaceDelete; return;
		case SetSpacing:
			if (inputValue()>=1 && inputValue()<=16) {
				editState.useEditAdvance=true;
				savedStep=inputValue();
				if (prefs.step) prefs.step=savedStep;
			}
			return;
		default: break;
		}
		if (programCommand(edit,action)) return;
		if (!entry || player->isPlaying() || !p.patternData || track<0 || track>=view.tracks ||
		    track>=p.channum || row<0 || row>=p.rows) return;
		if (action>=FieldDigit0 && action<=FieldAlt15) {
			const bool written=isClassic() ? writeField(*editor,action,e.column,view.tracks) :
				writeStandardField(edit,MEDStandardFields::inner(e.column),action-FieldDigit0);
			if (written) advanceEdit();
		} else if (writeEntry(*editor,action,view.tracks,chordEntry)) advanceEdit();
		estimate=-1;
	}

#ifdef MILKY_MUI_OCTAMED
	void scoreCommand(Action action)
	{
		if (action==ScorePrint) {
			const std::string name=score.print.toFile ? fileName(action) : "";
			auto result=printScore(*editor,name);
			if (result.question && confirm(result.question)) result=printScore(*editor,name,true);
			if (result.notice) message(result.notice);
			return;
		}
		auto &cursor=editor->getPatternEditor()->getCursor();
		const int before=cursor.channel;
		if (const char *error=MEDPageState::scoreCommand(*editor,action,inputValue(),view.bar,
		                                                view.tracks,player->isPlaying(),entry))
			message(error);
		if (before!=cursor.channel)
			firstTrack=ClassicGrid(view.tracks,options.eightColumns).bank(cursor.channel);
	}

#endif
	void sampleListCommand(Action action)
	{
		if (action==ListAddDir || action>=ListDeleteFile) {
			sampleListDiskCommand(action);
			return;
		}
		auto result=librarySave(*editor,listDirectory(),action,false);
		if (result.question && confirm(result.question))
			result=librarySave(*editor,listDirectory(),action,true);
		if (result.notice) message(result.notice);
		refreshSampleList();
	}

	void command(Action action)
	{
		// MIDI mappings and native gadgets must invalidate the same queued
		// audio and recording state when changing transport.
		if (action==Stop || action==Play || action==PlayBlock || action==RecordBlock || action==RecordSong ||
		    action==ContinueSong || action==ContinueBlock) {
			recording=None;
			preview.channel=-1;
			chordEntry.cancel();
#ifndef MILKY_AMIGA_PPC
			auto *driver=static_cast<AudioDriverInterface_Amiga *>(const_cast<AudioDriverInterface *>(master.getCurrentDriver()));
			if (driver) driver->discardQueuedAudio();
#endif
		}
		if (action==ToggleEntry || action==PlayRow) recording=None;
		ModuleEditor &doc=*editor;
		PatternEditor &edit=*doc.getPatternEditor();
		const int order=doc.getCurrentOrderIndex(), block=doc.getCurrentPatternIndex();
		const int row=edit.getCursor().row, ins=doc.getCurrentInstrumentIndex();
		int target;
		if (instrumentCommand(doc,action,&editState,target)) {
			if (target>=0) selectInstrument(target);
			return;
		}
		if (int selected=octaveCommand(doc,action,prefs.octave,isClassic())) {
			// The standard octave buttons are numbered 0 through 7.
			prefs.octave=selected-(!isClassic() && action>=EditOctave1 && action<=EditOctave8 ? 1 : 0);
			return;
		}
		if (!isClassic() && MEDTableDialog::changesBank(action)) {
			applyWaveBank(action);
			return;
		}
		if (!isClassic() && action==LiveSynthPage) {
			openTables(doc,prefs);
			return;
		}
		if (!isClassic() && action==SampleTools) {
			openSampleTools(doc,prefs,*player);
			return;
		}
		if (!isClassic() && (MEDSampleDialog::includes(action) || MEDSampleDialog::inputCommand(action))) {
			applySampleTools(action);
			return;
		}
#ifdef MILKY_MUI_OCTAMED
		if (action>=PCMGraph && action<=PCMInputError) {
			if (const char *error=pcm.command(doc,*player,action,inputValue(),
			                                  action==PCMGraph ? &sampleStroke() : nullptr)) message(error);
			return;
		}
		if (action==EnterNote && sampleActive() && pcm.pickingNote()) {
			pcm.pickNote(MEDKeys::notePitch(prefs.octave,inputValue(),false));
			return;
		}
		if (action>=SynthRow && action<=WaveDrawRight) {
			auto result=liveSynth.command(doc,view.live,entry,action,inputValue());
			if (result.question && confirm(result.question))
				result=liveSynth.command(doc,view.live,entry,action,inputValue(),true);
			if (result.notice) message(result.notice);
			return;
		}
		if (action==SynthApplied) liveSynth.leave();
		if (action>=StaffClick && action<=ScoreLast) { scoreCommand(action); return; }
#endif
		if (action>=ListAddName && action<=SavePathsSystem) { sampleListCommand(action); return; }
		if (action==ChordReleased) { finishChord(inputValue()); return; }
		if (action==ChordMode || action==ToggleChord) chordEntry.cancel();
		if (!isClassic() && action==OpenSection && TrackerSection(inputValue())==TrackerSection::Score) {
			if (!edit.getPattern()) return;
			if (player->isPlaying()) player->stop();
			openScore(doc,prefs,*this,entry);
			return;
		}
		if (!isClassic() && action==EditPage) {
			openEdit(doc,prefs,editView());
			return;
		}
		if (!isClassic() && action==FilePage) {
			openFiles(doc,prefs,standardFiles,options);
			return;
		}
		if (!isClassic() && action==PlayPage) {
			estimate=-1;
			openPlay(doc,prefs,*player);
			return;
		}
		if (!isClassic() && action==MiscPage) {
			openMisc(doc,prefs,options);
			return;
		}
		if (!isClassic() && action==TransposePage) {
			openTranspose(doc,prefs,*this);
			return;
		}
		if (!isClassic() && action==VolumePage) {
			openVolume(doc,prefs,*this,*player);
			return;
		}
		if (!isClassic() && (action==BlockPage || action==RangePage ||
		    (action==OpenSection && TrackerSection(inputValue())==TrackerSection::Block))) {
			openBlockMenu(doc,prefs,blockMenu(doc,action==RangePage,chord));
			return;
		}
		if (action==ApplyBlockEdit) {
			const auto &menu=blockSelection();
			auto reply=applyBlockMenu(doc,*player,menu,false,entry);
			if (menu.rangeMode && !reply.notice) chordEntry.cancel();
			if (reply.question && confirm(reply.question)) reply=applyBlockMenu(doc,*player,menu,true);
			if (reply.notice) message(reply.notice);
			refreshLists(doc);
			return;
		}
		if (!isClassic() && (action==FocusInstrumentName || action==ClearInstrumentName)) {
			const int index=doc.getCurrentInstrumentIndex();
			if (index>=0 && index<doc.getNumInstruments()) {
				openInstrumentFields(doc,prefs,*this,*player,action);
				if (action==ClearInstrumentName) refreshLists(doc);
			}
			return;
		}
		if (handles(action,isClassic(),prefs.medKeys || options.ptKeys)) {
			const char *text=action==SetAnnotation ? annotationText() :
				action==InstrumentName ? instrumentName() : nullptr;
			auto reply=execute(doc,*player,action,inputValue(),entry,text);
			if (reply.question && confirm(reply.question))
				reply=execute(doc,*player,action,inputValue(),entry,text,true);
			if (reply.notice) message(reply.notice);
			return;
		}
		if (action>=EditOctave1 && action<=HoldNote && action!=SelectRange &&
		    !(action>=LeftAltNote && action<=LastAltNote)) {
			editCommand(action);
			return;
		}
		// Keep the standard keyboard's note-only Delete and ungated shifts.
		if (prefs.medKeys || action!=EraseNote) {
			const bool shift=!prefs.medKeys && (action==InsertCell || action==DeleteCell);
			const auto result=editCell(edit,action,view.tracks,shift || (entry && !player->isPlaying()));
			if (result!=CellEdit::Unhandled) {
				if (result==CellEdit::Advance) advanceEdit();
				if (result!=CellEdit::Ignored) estimate=-1;
				return;
			}
		}
		int alt=-1, noteKey=inputValue();
		if (action>=LeftAltNote && action<=LastAltNote) {
			alt=action>=RightAltNote ? 11 : 10;
			noteKey=action-(alt==10?LeftAltNote:RightAltNote);
			action=EnterNote;
		}
		if (options.toggle(action)) {
			if (action==EightColumns)
				firstTrack=ClassicGrid(view.tracks,options.eightColumns).bank(edit.getCursor().channel);
			return;
		}
		auto sequence=sequenceCommand(doc,action,inputValue(),player->isPlaying(),isClassic());
		if (sequence!=SequenceResult::Unhandled) {
			if (!isClassic() && sequence!=SequenceResult::Ignored)
				selectBlock(doc.getOrderPosition(doc.getCurrentOrderIndex()));
			return;
		}
		int index=order+int(afterLast);
		switch (action) {
		case MessageFile:
			transferMessage();
			return;
		case Open: case Save: case SaveInstrument: case LoadInstrument: case LoadSample: case SaveSample:
			loadOrSave(action,fileSelection());
			return;
		case AcceptFile:
			if (!isClassic()) loadOrSave(standardFiles.command,&standardFiles);
			return;
		case PaletteChanged:
			storeColors(doc);
			return;

		case WorkbenchOpen: case WorkbenchClose: workbench(action==WorkbenchOpen); return;
		case SaveClassicPrefs:
			readEffects(effects);
			if (!ClassicPreferences::save(options,prefs,editState,savedStep,effects,editorLayout()))
				message("Could not save editor preferences to ENVARC:.");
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
		case RecordSong: case RecordBlock:
			entry=true;
			recording=action;
			player->initRecording();
			editState.alpha=false;
			editState.column=0;
			edit.getCursor().inner=0;
			if (action==RecordBlock) {
				player->playPatternFromUI(block,order,0,muted);
				return;
			}
			// Fall through to the normal song transport, including sync.
		case Play: elapsed=0; wasPlaying=false; player->playSongFromUI(0,0,muted); return;
		case ContinueSong: player->playSongFromUI(order,row,muted); return;
		case PlayRow: player->playPattern(block,order,row,muted,true); return;
		case PlayBlock: case ContinueBlock:
			player->playPatternFromUI(block,order,action==PlayBlock ? 0 : row,muted);
			return;
		case Stop: player->stopFromUI(); return;
		case SetTitle: doc.setTitle(songTitle(),20); return;
		case EstimateTime:
			estimate=SongLengthEstimator(doc.getModule()).estimateSongLengthInSeconds();
			if (estimate<0) message("Could not estimate length.");
			return;
		case SetFirstTrack:
			if (inputValue()>=0 && inputValue()<int(doc.getNumChannels())) firstTrack=inputValue();
			return;
		case AutoSpace:
			if (editActive()) editState.useEditAdvance=true;
			if (prefs.step) { savedStep=prefs.step; prefs.step=0; }
			else prefs.step=savedStep;
			return;
		case FirstBlock: case LastBlock:
			if (!player->isPlaying()) selectBlock(action==FirstBlock?0:doc.getModule()->header.patnum-1);
			return;
		case RowStart: case RowQuarter: case RowMiddle: case RowThreeQuarters: case RowLast:
			if (!player->isPlaying() && edit.getNumRows())
				edit.getCursor().row=MEDKeys::destination(action,edit.getNumRows());
			return;
		case ToggleEntry: chordEntry.cancel(); entry=!entry; editState.alpha=false; return;
		case ToggleInstrument: edit.enableInstrument(!edit.isInstrumentEnabled()); return;
		case ToggleFollow: prefs.follow=!prefs.follow; return;
		case ToggleWrap: prefs.wrap=!prefs.wrap; return;
		case ReleaseNote:
			if (preview.channel>=0 && preview.channel<int(doc.getNumChannels())) {
				player->playNote(preview.channel,PatternTools::getNoteOffNote(),preview.instrument);
				recordRelease(preview.channel,preview.order,preview.row);
			}
			preview.channel=-1;
			finishChord(PianoSource);
			return;
		case ScreenLeft: case ScreenRight: case CursorLeft: case CursorRight: {
			if (isClassic()) { moveField(action); return; }
			auto &cursor=edit.getCursor();
			const int width=gridTracks();
			int c=cursor.channel+(action==ScreenRight?width:action==ScreenLeft?-width:action==CursorRight?1:-1);
			editState.column=0;
			if (action==ScreenRight && c>=view.tracks) c=view.tracks-1;
			if (action==ScreenLeft && c<0) c=0;
			if (c<0 || c>=int(doc.getNumChannels())) return;
			cursor.channel=c;
			showTrack(c);
			return;
		}
		case CursorUp: case CursorDown:
			if (!player->isPlaying() && edit.getNumRows()) {
				if (editState.audition) auditionRow(doc,*player,view.tracks,muted);
				moveRow(edit,action==CursorDown?1:-1);
			}
			return;
		case EnterHex: {
			if (!entry || player->isPlaying()) return;
			if (!isClassic() && editState.column) {
				if (writeStandardField(edit,MEDStandardFields::inner(editState.column),inputValue())) advanceEdit();
				return;
			}
			bool high=edit.getCursor().inner!=2;
			if (edit.writeInstrument(high?PatternEditor::NibbleTypeHigh:PatternEditor::NibbleTypeLow,inputValue(),true)) {
				edit.getCursor().inner=high?2:0;
				if (!high) moveRow(edit,prefs.step);
			}
			return;
		}
		case PreviewNote: case NoteOff: case EraseNote: case EnterNote: {
			const bool med=isClassic() && (doc.getModule()->header.flags&XModule::MODULE_MEDTIMING);
			// The on-screen piano supplies an absolute, one-based pitch.
			const int source=action==PreviewNote ? PianoSource : noteKey;
			const int pitch=action==PreviewNote ? noteKey : MEDKeys::notePitch(prefs.octave,noteKey,med);
			if (trans.picking && (action==EnterNote || action==PreviewNote)) {
				pickTransposeNote(pitch);
				return;
			}
			if (alt<0 && (action==PreviewNote || action==EnterNote) &&
			    mappedInput(MEDMappedCell::keyboardKey(doc.getModule()->header,pitch),pitch,-1,source))
				return;
			if ((action==EnterNote || action==PreviewNote) && liveRecording()) {
				if (pitch>0 && pitch<PatternTools::getNoteOffNote())
					recordNote(source,edit.getCursor().channel,pitch,ins+1,-1,nullptr,alt);
				return;
			}
			if (action==EnterNote && player->isPlaying()) return;
			if (action==PreviewNote || action==NoteOff || (prefs.medKeys && action==EnterNote)) {
				int key=action==NoteOff ? PatternTools::getNoteOffNote() : pitch;
				if ((action!=NoteOff && key>=PatternTools::getNoteOffNote()) || edit.getCursor().channel>=int(doc.getNumChannels())) return;
				playLocal(action==NoteOff ? -1 : source,edit.getCursor().channel,key,ins+1,-1);
				if (!entry) return;
			}
			if (!entry || player->isPlaying() || !edit.getNumRows()) return;
			if (edit.getCursor().channel>=int(doc.getNumChannels())) return;
			int note=pitch;
			if (action==EraseNote) note=0xff;
			else if (action==NoteOff) note=PatternTools::getNoteOffNote();
			else if (note>=PatternTools::getNoteOffNote()) return;
			edit.setCurrentInstrument(ins+1);
			bool written;
			if (alt>=0) written=writeModifiedNote(edit,view.tracks,note,ins+1,alt);
			else written=edit.writeNote(note,true);
			if (written) {
				if ((action==EnterNote || action==PreviewNote) && alt<0) advanceNote(source);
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
				editState.column=!isClassic() && prefs.medKeys ? patternColumn() : 0;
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
		case SetInstrument: selectInstrument(inputValue()-1); return;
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
		case ToggleTempoMode:
		case SetBPM: case SetTicks: case Slower: case Faster: case FewerTicks: case MoreTicks:
		case Channels4: case Channels5: case Channels6: case Channels7: case Channels8:
		case SplitHQ: case Hex: case Decimal: case ToggleSTSlides:
			estimate=-1;
			if (!applyMEDPlayAction(doc,player,view,action,inputValue(),isClassic()))
				message("SPD needs a tempo from 1 to 240.");
			return;
		case MoreChannels: case FewerChannels: {
			int n=int(doc.getNumChannels())+(action==MoreChannels?1:-1);
			if (!player->isPlaying() && n>=1 && n<=TrackerConfig::numPlayerChannels) {
				doc.setNumChannels(n);
				if (edit.getCursor().channel>=n) edit.getCursor().channel=n-1;
			}
			return;
		}
		case MoreRows: case FewerRows: case Expand: case Shrink:
			if (resizePattern(edit,action)) estimate=-1;
			return;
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
		case ApplyPatternEdit: applyPatternEdit(patternEdit()); return;
		case Advanced: case Transpose: case Optimize:
		case OpenSection: case Instruments: case Samples: case Settings: case Quick: {
			TrackerSection request=action==OpenSection ? TrackerSection(inputValue()) :
				action==Advanced ? TrackerSection::Advanced : action==Transpose ? TrackerSection::Transpose :
				action==Optimize ? TrackerSection::Optimize :
				action==Samples ? TrackerSection::Sample : action==Instruments ?
				TrackerSection::Instrument : TrackerSection::Configuration;
			// Keep the target pattern and track fixed until Apply or Cancel.
			if (request==TrackerSection::Advanced || request==TrackerSection::Transpose ||
			    request==TrackerSection::Optimize) player->stop();
			openSection(request,doc,prefs,master.getCurrentDriverName());
			return;
		}
		case MidiSettings: case InstrumentMidi:
			openSection(action==MidiSettings?TrackerSection::Midi:TrackerSection::InstrumentMidi,
			            doc,prefs,master.getCurrentDriverName());
			return;
		case MessageEditor: case SynthEditor: case MEDSynth: case MEDHybrid:
			if (ins>=0 && ins<doc.getNumInstruments()) editSynth(doc,master,action);
			return;
		case SectionApplied: case SynthApplied:
			if (action==SectionApplied) applyPlaybackMode();
			if (!prefs.medKeys) { editState.column=0; editState.alpha=false; }
			refreshLists(doc);
			return;
		case ArmTrack: {
			int track=(isClassic() ? firstTrack&~15 : firstTrack)+inputValue();
			if (track>=0 && track<view.tracks) player->toggleRecordingChannel(track);
			return;
		}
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
				int c=action==MuteVisible ? firstTrack+inputValue() : editBank()+action-Mute0;
				if (c>=0 && c<(isClassic() ? view.tracks : int(doc.getNumChannels()))) {
					muted[c]=!muted[c];
					player->muteChannel(c,muted[c]);
				}
			}
			return;
		}
		if (action==Longer || action==Shorter || action==SeqOrder || action==CloneOrder) estimate=-1;
		afterLast=isClassic() && index>=doc.getNumOrders();
		if (index<0) index=0;
		if (index>=doc.getNumOrders()) index=doc.getNumOrders()-1;
		doc.setCurrentOrderIndex(index);
		if (!isClassic()) selectBlock(doc.getOrderPosition(index));
	}

	unsigned lastExternalBPM=0;

	void update(unsigned now,bool edited)
	{
		const XModule &m=*editor->getModule();
		const bool playing=player->isPlaying();
		PatternEditor &edit=*editor->getPatternEditor();
		mp_sint32 order=editor->getCurrentOrderIndex(),row=edit.getCursor().row,bpm,ticks;
		if (playing && (isClassic() || prefs.follow || recording)) {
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
		const int tracks=classic ? BlockEditor::trackCount(p,m.header.channum) : m.header.channum;
		if (firstTrack>=tracks) firstTrack=0;
		if (classic) {
			const bool history=showEffect(History), bars=showEffect(Meters);
			int offset=(m.header.flags&XModule::MODULE_MEDTIMING) ? m.header.med.noteOffset : 36;
			bool changed=view.meters.advance(notes,now,lastDecay,offset+m.header.med.playTranspose,
			                                 firstTrack,firstTrack!=view.firstTrack,history,bars);
			if (!playing && changed) edited=true;
		}
		const unsigned externalBPM=player->externalBPM();
		const auto readout=player->linkTempo();
		if (externalBPM!=lastExternalBPM || readout!=view.link) edited=true;
		lastExternalBPM=externalBPM;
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
		const bool reuse=gridVisible && formattedRows==visibleRows && !edited && playing && view.playing && advance>=0 && advance<visibleRows &&
			view.options.noteB==options.noteB && view.block==editor->getCurrentPatternIndex() && view.firstTrack==firstTrack &&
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
			if (edited) view.trans=transposeView(m);
			view.volume=volumeView(m.header,firstTrack);
		}
		view.follow=prefs.follow;
		view.wrap=prefs.wrap;
		view.order=order+int(afterLast);
		view.orderCount=m.header.ordnum;
		view.blockCount=m.header.patnum;
		view.songNumber=editor->getMEDCollection().songNumber();
		view.songCount=editor->getMEDCollection().songCount();
		view.row=edit.getCursor().row;
#ifdef MILKY_MUI_OCTAMED
		if (notation && (!sameBar || view.bar.first!=view.row/score.notation.rows()*score.notation.rows())) {
			view.score=score;
			MEDScore::read(view.bar,score,p,view.row,tracks,m);
		}
#endif
		view.link=readout;
		readMEDTempo(view,m,bpm,ticks,isClassic(),externalBPM);
		view.playing=playing;
		view.patternPlay=player->isPlayingPattern();
		view.decimal=classic && m.header.med.decimalVolume;
		view.filter=player->getAmigaFilter();
		view.stSlides=!m.header.med.slideFirstTick;
		view.entry=entry;
		view.options=options;
		view.medKeys=prefs.medKeys;
		view.chord=chord;
		view.range=classic ? rangeView(edit,firstTrack,chord) : selectionView(edit);
		view.instrumentEnabled=edit.isInstrumentEnabled();
		view.repeat=editor->getRepeatPos();
		view.octave=prefs.octave;
		view.step=prefs.step;
		memcpy(view.orders,m.header.ord,view.orderCount);
		view.instruments=m.header.insnum;
		view.cursor=edit.getCursor().channel;
		view.rowCount=edit.getNumRows();
		view.factor=factor;
		if (classic) view.editing=editView();
		else view.editing=editState;
		if (isClassic()) {
			for (int i=0;i<16;++i) {
				const int c=(firstTrack&~15)+i;
				view.muted[i]=muted[c];
				view.armed[i]=player->isChannelRecording(c);
			}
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
			for (int i=0;i<gridTracks() && firstTrack+i<view.tracks;++i) {
				view.muted[i]=muted[firstTrack+i];
				view.armed[i]=player->isChannelRecording(firstTrack+i);
			}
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
		if (sampleActive() && (!sampleVisible || edited)) pcm.refresh(*editor,view.pcm);
		sampleVisible=sampleActive();
		if (!sampleVisible) pcm.leave();
		if (liveSynthActive()) liveSynth.refresh(*editor,view.live,edited);
		else liveSynth.leave();
#endif
		if (view.ins>0 && view.ins<=m.header.insnum)
			editor->getInstrumentName(view.ins-1,view.instrument,classic ? ModuleEditor::MAX_INSTEXT : 20);
		if (classic) view.details=instrumentDetails(editor.get());
		for (char *name : {view.title,view.instrument})
			for (; *name; ++name) if ((unsigned char)*name<32) *name=' ';
		const int firstRow=view.row-(classic ? ClassicGrid::Center : visibleRows/2);
		// Marks can change independently of the cached note strings.
		if (gridVisible) for (int i=0;i<visibleRows;++i) {
			const int r=firstRow+i;
			view.highlighted[i]=r>=0 && r<p.rows && m.highlighted(view.block,r);
			if (!classic) view.selected[i]=view.range.firstTrack<0 ? 0 :
				view.range.visibleMask(firstTrack,gridTracks(),r);
		}
		for (int i=retained;gridVisible && i<visibleRows;++i) {
			int r=firstRow+i;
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
				if (!options.noteB && buf[0]=='B') buf[0]='H';
				if (classic) memcpy(view.rows[i][c],buf,10);
				else memcpy(line+GridLeft+1+c*GridStride,buf,10);
			}
		}
		formattedRows=gridVisible ? visibleRows : 0;
		draw(view);
	}

public:
	Session() : master(1),player(master.createPlayerController(false)),view() {}
	int loop(const char *file)
	{
		editState.vertical=1;
		editState.map2=!isClassic();
		if (initialMedKeys() || isClassic()) prefs.octave=1;
		ClassicPreferences::load(options,prefs,editState,savedStep,effects,editorLayout());
		if (initialMedKeys()) prefs.medKeys=true;
		bool classicLayout=false;
#if defined(MILKY_MUI_STANDARD) || defined(MILKY_CAMD)
		if (XMFile::exists(System::getConfigFileName())) {
			XMFile config(System::getConfigFileName());
			TrackerSettingsDatabase settings;
			if (settings.serialize(config)) {
				if (!isClassic()) classicLayout=settings.classicLayout();
				if (auto *v=settings.restore("MULTICHN_RECORD")) master.setMultiChannelRecord(v->getIntValue()!=0);
				if (auto *v=settings.restore("MULTICHN_RECORDKEYOFF")) recordKeyOff=v->getIntValue()!=0;
				if (auto *v=settings.restore("MULTICHN_RECORDNOTEDELAY")) recordDelay=v->getIntValue()!=0;
				if (auto *v=settings.restore("BUGFIX_ROUNDTOCLOSESTROW")) roundRows=v->getIntValue()!=0;
			}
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
			if (recording && !liveRecording()) recording=None;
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
#ifdef MILKY_MUI_OCTAMED
			if (action==None && pcm.live()) action=pcm.poll(PPGetTickCount());
#endif
			if (action==PCMMonitor || action==PCMRecord) player->stop();
			if (action==Quit && !editor->hasChanged()) break;
			// ASL, disk I/O, confirmations and the length estimator can block
			// this thread. Stop both clocks before leaving the audio loop.
			const bool transform=MEDTransposeDialog::editsPattern(action);
			bool bankEdit=MEDTableDialog::changesBank(action) || MEDSampleEditor::editsSample(action);
			if (action==PCMGraph) bankEdit=sampleToolsChangeAudio(action);
#ifdef MILKY_MUI_OCTAMED
			bankEdit|=action==PCMGraph && pcm.changesAudio(action);
#endif
			const Action blockAction=action==ApplyBlockEdit ? blockSelection().action : action;
			const bool blocking=bankEdit || transform || (action>=ListAddDir && action<=SavePathsSystem) || (action==SetAnnotation && editor->getModule()->message &&
				strlen(editor->getModule()->message)>70) || action==Open || action==Save || action==LoadInstrument ||
				action==SaveInstrument || action==LoadSample || action==SaveSample || action==MessageFile || action==AcceptFile ||
				action==ClearAllConfirmed || action==ClearSequence || action==SaveClassicPrefs ||
				action==WorkbenchOpen || action==WorkbenchClose || action==ScorePrint ||
				action==ClearSong || action==ClearInstrument || action==ClearSample ||
				action==RemoveInstrument || action==ApplyPatternEdit || action==EstimateTime ||
				(!player->isPlaying() && ((blockAction>=AppendBlock && blockAction<=JoinBlock) ||
				 (blockAction>=Width4 && blockAction<=Width16))) || action==About || action==Quit;
			if (blocking) {
				recording=None;
				chordEntry.cancel();
				player->stop();
				if (!master.stop(false) && bankEdit) {
					message("Cannot change wave buffers while audio is active.");
					action=None;
				}
				if (action==Quit && confirm("Discard unsaved changes and quit?")) break;
			}
			if (action!=None && action!=Quit) {
				command(action);
				if (action!=EditPage && editActive()) refreshEdit(editView());
			}
			if (blocking && !master.start()) {
				message("Could not restart the audio driver.");
				return -1;
			}
#ifdef MILKY_MUI_OCTAMED
			midiChanged|=pcm.live();
#endif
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
