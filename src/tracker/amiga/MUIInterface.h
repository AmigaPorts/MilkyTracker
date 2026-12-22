#ifndef MILKYTRACKER_MUI_INTERFACE_H
#define MILKYTRACKER_MUI_INTERFACE_H

#include "ClassicGrid.h"
#include "ClassicMeters.h"
#ifdef MILKY_MUI_OCTAMED
#include "MEDPaths.h"
#include "MEDScore.h"
#include "MEDTableEditor.h"
#include "MEDWaveEditor.h"
#endif

class ModuleEditor;
struct MEDSongList;
enum class MEDSaveScope;
class PlayerMaster;
enum class TrackerSection;

namespace MUIInterface
{
	enum Action {
		None, Play, Stop, PlayBlock, ContinueSong, ContinueBlock,
		FirstOrder, PrevOrder, NextOrder, LastOrder, InsertAdvance, PrevInstrument, NextInstrument, Slower, Faster,
		FewerTicks, MoreTicks, PrevTracks, NextTracks, InsertOrder, DeleteOrder,
		IncBlock, DecBlock, Channels4, Channels5, Channels6, Channels7, Channels8, SplitHQ,
		Width4, Width8, Width12, Width16, FileInfo, PaletteChanged, RedLevel, GreenLevel, BlueLevel,
		ResetColors, UndoColors, Color0, Color1, Color2, Color3, Color4, Color5, Color6, Color7, Mute0, Mute1, Mute2, Mute3, Mute4, Mute5, Mute6, Mute7,
		Mute8, Mute9, Mute10, Mute11, Mute12, Mute13, Mute14, Mute15,
		OrderAbove2, OrderAbove, OrderCenter, OrderBelow, OrderBelow2, SetOrder, SetBPM, SetTicks, SetInstrument, SetRow, GridSelect,
		Undo, Redo, CutTrack, CopyTrack, PasteTrack, CutBlock, CopyBlock, PasteBlock,
		InsertLine, DeleteLine, Expand, Shrink, PlayRow,
		PlayPage, FilePage, BlockPage, EditPage, InstrumentPage, MiscPage, VolumePage, TransposePage, RangePage,
		Hex, Decimal, Open, Save, Instruments, Settings, Samples, Transpose, Advanced,
		OpenSection, SectionApplied, ApplyPatternEdit, AddInstrument, RemoveInstrument, ToggleInstrument,
		SynthEditor, SynthApplied, MessageEditor, MessageFile, LoadMessage, SaveMessage, CancelMessage, Volume, Quick, SampleFilter, WriteFilter, ToggleSTSlides, ToggleTempoMode,
		Directory, SelectEntry, EnterEntry, AcceptFile, SelectVolume, ScrollFiles, ScrollRoots, Parent, Rescan,
		SampleWAV, SampleIFF, FormatMED, FormatXM, FormatTMM, FormatMOD,
		SetSample, SetTitle, EstimateTime, Longer, Shorter, IncRepeat, DecRepeat, MoreRows, FewerRows, PrevBlock, NextBlock,
		MoreChannels, FewerChannels, CloneOrder, SeqOrder, NextOctave, PrevOctave, MoreStep, LessStep,
		History, Meters, Trace, FromRow, Disk, SaveInstrument, LoadInstrument, Optimize, About, Editor,
		ClearSong, ClearInstrument, LoadSample, SaveSample, ClearSample, SwitchMode,
		PreviewNote, ReleaseNote, NoteOff, ToggleFollow, ToggleWrap, EnterHex, SoloVisible, InsertCell, DeleteCell, SetFirstTrack, MuteVisible, ToggleEntry, EnterNote, CursorUp, CursorDown, CursorLeft, CursorRight, EraseNote,
		Octave12, Octave23, Octave34, Octave45, Octave56, RowStart, RowQuarter, RowMiddle, RowThreeQuarters, RowLast,
		FirstBlock, LastBlock, ScreenLeft, ScreenRight, FirstInstrument, LastInstrument, InstrumentUp, InstrumentDown,
		InstrumentName, LoopStart, LoopLength, SamplePitch, SampleFine, SampleHold, SampleDecay,
		PitchDown, PitchUp, FineDown, FineUp, SampleLevel, LevelDown, LevelUp, LastUsedInstrument,
		MEDSynth, MEDHybrid,
		SwapTrack, SwapBlock, FreeBuffer, InsertTrack, DeleteTrack,
		SetBlockRows, FewerLines, MoreLines, TenFewerLines, TenMoreLines, SetFactor,
		GrowLine, RemoveLine, Mark1, Mark2, Mark3, Mark4, Mark8, Mark16, ClearMarks, MarkRow,
		AppendBlock, AppendDefault, InsertBlock, InsertDefault, RemoveLast, DeleteBlock, SplitBlock, JoinBlock,
		EditOctave1, EditOctave2, EditOctave3, EditOctave4, EditOctave5,
		EditOctave6, EditOctave7, EditOctave8, EditOctave9,
		TracksOn, TracksOff, PadTracks, PadInstrument, PadMap2, SpaceDelete, SetSpacing,
		AuditionRow, AdvanceUp, AdvanceDown, AdvanceTrackRight, AdvanceTrackLeft,
		AdvanceFieldRight, AdvanceFieldLeft,
		ClearProgram, PrevProgram, NextProgram, NumberProgram, LeftProgram, RightProgram,
		PickNote, PickRange, PickBuffer, SelectRange, PadBank, PadAlpha, NearestInstrument,
		PadInstrument0, PadInstrument15=PadInstrument0+15,
		PickKey0, PickKey9=PickKey0+9, WriteKey0, WriteKey9=WriteKey0+9,
		LeftAltNote, RightAltNote=LeftAltNote+32, LastAltNote=RightAltNote+31,
		FieldDigit0, FieldDigit31=FieldDigit0+31, FieldLeft, FieldRight, ToggleAdvance, EraseNoteInstrument, HoldNote,
		ArmAll, ArmSong, ArmQuit, ConfirmMisc, ClearAllConfirmed, ClearSequence,
		AddPaths, RemovePaths, NoteB, PTKeys, EightColumns, MouseCursor, DepthTwo,
		SaveClassicPrefs, WorkbenchOpen, WorkbenchClose, RecordBlock,
		VolumeTrack0, VolumeTrack15=VolumeTrack0+15,
		TrackDown10, TrackDown1, SetTrackVolume, TrackUp1, TrackUp10,
		MasterDown10, MasterDown1, SetMasterVolume, MasterUp1, MasterUp10,
		AffectSong, AffectBlock, AffectTrack, AffectTracks, AffectRange, AffectAll, AffectCurrent,
		TransposeUp, TransposeDown, OctaveUp, OctaveDown, DeleteInstrumentNotes,
		PlayTransposeDown, SetPlayTranspose, PlayTransposeUp, ReplaceInstrument, SourceInstrument,
		SourceNote, TargetNote, ReplaceNote, SwapNotes, SetAnnotation, SwapInstruments, TargetInstrument, CancelNotePick,
		RangeTrack0, RangeTrack15=RangeTrack0+15, RangeSet, RangeClearTracks,
		RangeSelectTrack, RangeSelectBlock, RangeCancel, RangeCopy, RangeCut, RangePaste,
		RangePasteSelected, RangeClear, RangeSpread2, RangeSpread3, RangeSpread4,
		RangeSlide1, RangeSlide2, RangeSlideVolume, RangeEcho, EchoDistance, EchoMinimum,
		ChordMode, ChordReset, ChordReleased,
		NotationPage, StaffClick, ScoreInsert, ScoreDelete, ScoreHide, ScoreNumbers, ScoreSave,
		ScoreTranspose, ScoreClear, FewerSigns, MoreSigns, Sharps, Flats, ThreeFour, FourFour,
		ScorePreset, ScorePresetLast=ScorePreset+4,
		ScoreValue, ScoreValueLast=ScoreValue+9,
		ScoreShow, ScoreGhost=ScoreShow+16, ScoreSelect=ScoreGhost+16, ScoreLast=ScoreSelect+15,
		LiveSynthPage, SynthRow, SynthColumn, SynthInsert, SynthDelete, SynthTransition,
		SynthVolSpeed, SynthWaveSpeed, SynthFaster, SynthSlower, SynthUp, SynthDown,
		SynthLeft, SynthRight, SynthDigit, SynthDigitLast=SynthDigit+15,
		WaveIndex, WavePrev, WaveNext, WaveCopyRight, WaveCopyLeft, WaveExchange, WaveMix, WaveAdd,
		WaveEditLeft, WaveEditRight, WaveUndo, WaveAll, WavePixel, WaveLine, WaveBlend,
		WaveCut, WaveCopy, WavePaste, WaveClear, WaveDouble, WaveReverse, WaveRotateLeft, WaveRotateRight,
		WaveSine, WaveDown, WaveTriangle, WaveUp, WaveSquare, WaveNoise, WaveZero,
		WaveStartDown, WaveStartUp, WaveEndDown, WaveEndUp,
		WaveFirst, WaveMiddle, WaveLast, WaveStretch, WaveVolume, WaveMark,
		WaveLength, WaveShorter, WaveLonger, WaveInsert, WaveAppend, WaveDelete, WaveDropLast,
		WaveTransform, WaveReset, WaveDraw, WaveDrawRight,
		PatternPage, SampleList, ScrollNames, ScrollDirs, SelectName, SelectDir,
		ForgetName, ForgetDir, ArmDelete, ListAddName, ListAddDir,
		ListSaveInstrument, ListSaveAll, ListDeleteFile, SavePathsHere, SavePathsSystem,
		EraseCell, AutoSpace, CycleOctave, ToggleChord, Quit, Run
	};
	// Standard grid columns use 11 cells per channel after the row number.
	enum { GridTracks=7, GridRows=35, GridLeft=3, GridStride=11 };
	struct InstrumentView {
		unsigned length, start, repeat;
		int pitch, fine, level, hold, decay;
		enum Kind { Sample, Synth, Hybrid } kind;
	};
	struct EditView {
		bool instrumentPad, map2, spaceDelete, audition, alpha;
		int vertical, track, field, spacing, program, column;
		int firstRow, lastRow, firstTrack, lastTrack;
		char contents[10];
	};
	struct ClassicOptions {
		bool addPaths=false, removePaths=false, noteB=true, ptKeys=false;
		bool eightColumns=false, mouseCursor=true, depthTwo=false;
	};
	struct TransposeView {
		int scope, note[2], instrument[2], picking;
		bool current;
	};
#ifdef MILKY_MUI_OCTAMED
	struct SynthView {
		MEDProgram::Table tables[2];
		int row, column, speedTable, index, count, start, end;
		MEDWave waves[2];
		bool right, line, blend, hybrid;
	};
#endif
	struct View {
#ifdef MILKY_MUI_OCTAMED
		SynthView live;
		MEDScore::Settings score;
		MEDScore::Bar bar;
#endif
		TransposeView trans;
		bool selectedTracks[16], chordReset;
		int echoDistance, echoMinimum;
		int playTranspose;
		char annotation[71], transposeNotes[2][4];
		ClassicOptions options;
		int volumeTrack, masterVolume;
		unsigned char trackVolumes[16];
		EditView editing;
		InstrumentView details;
		char title[24], instrument[24], rows[ClassicGrid::Rows][16][10];
		bool highlighted[ClassicGrid::Rows];
		int factor;
		ClassicMeters meters;
		int soundMode, firstTrack, tracks, block, row, levels[16], rowCount, instruments, cursor;
		unsigned char orders[256];
		int order, orderCount, blockCount, bpm, ticks, ins, seconds;
		bool medKeys, chord, filter, stSlides, splitHQ, spd, playing, patternPlay, decimal, entry, follow, wrap, instrumentEnabled, muted[16];
		char lines[GridRows][80];
		int repeat,octave,step,mainVolume,estimate,peaks[2];
		signed char trace[16][48];
	};

	void loadColors(const unsigned short *rgb);
	void readColors(unsigned short *rgb);
	bool saveInfo();
	void configure(bool standard, bool octamed, bool inWindow=false,bool medKeys=false);
	bool initialMedKeys();
	void setWindowed(bool inWindow);
	void setSmall(bool small);
	bool isSmall();
	inline int gridTracks() { return isSmall()?5:GridTracks; }
	inline int gridRows() { return isSmall()?11:GridRows; }
	bool enabled();
	bool setup(char **screens, const char **drivers, const char **mixers,
	           unsigned &screen, unsigned &driver, unsigned &mixer);
	int run(const char *file);
	bool openInterface(bool welcome,bool classicLayout,bool depthTwo,const bool *effects);
	void readEffects(bool *effects);
	void workbench(bool open);
	bool isClassic();
	bool selectMEDSong(const MEDSongList &songs,int &index);
	MEDSaveScope chooseMEDSaveScope(bool all);
	bool confirm(const char *message);
	void message(const char *message);
	const char *fileName(Action action);
	const char *songTitle();
	Action saveFormat();
	bool saveSampleAsIFF();
	void refreshFiles();
#ifdef MILKY_MUI_OCTAMED
	MEDPaths::Directory *listDirectory();
	void refreshSampleList();
	void sampleListDiskCommand(Action action);
	const char *sampleListEntry();
	bool liveSynthActive();
	bool notationActive();
	bool patternVisible();
#endif
	void selectPage(Action page);
	struct Preferences {
		int octave=4,step=1;
		bool follow=true,wrap=true,medKeys=false;
	};
	struct PatternEdit {
		enum Scope { Track, Pattern, Song } scope;
		TrackerSection operation;
		int from, to, semitones, firstNote, lastNote;
	};
	const PatternEdit &patternEdit();
	void openSection(TrackerSection section,ModuleEditor &module,Preferences &prefs,const char *driver);
	void transferMessage();
	void editSynth(ModuleEditor &module,PlayerMaster &master,Action action=SynthEditor);
	const char *instrumentName();
	void refreshLists(ModuleEditor &module);
	void waitFrame();
	Action poll();
	bool acceptsNotes();
	int inputValue();
	const char *annotationText();
	bool needsUpdate(unsigned now,bool playing,bool edited);
	bool showScopes();
	bool showPeaks();
	bool showEffect(Action effect);
	void draw(const View &view);
	void dispose();
}
#endif
