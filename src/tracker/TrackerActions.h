#ifndef TRACKER_ACTIONS_H
#define TRACKER_ACTIONS_H

// Application commands and view IDs. Their values are independent of
// toolkit event codes. Consecutive groups are used for indexed controls.
namespace TrackerActions
{
	inline char instrumentDigit(unsigned value)
	{
		return "0123456789ABCDEFGHIJKLMNOPQRSTUV"[value&31];
	}
	struct InstrumentView {
		unsigned length, start, repeat;
		int pitch, fine, level, hold, decay;
		enum Kind { Sample, Synth, Hybrid } kind;
	};
	struct TransposeView {
		int scope, note[2], instrument[2], picking;
		bool current;
	};
	enum Action {
		None, Play, Stop, PlayBlock, ContinueSong, ContinueBlock,
		FirstOrder, PrevOrder, NextOrder, LastOrder, InsertAdvance, PrevInstrument, NextInstrument, Slower, Faster,
		FewerTicks, MoreTicks, PrevTracks, NextTracks, InsertOrder, DeleteOrder,
		IncBlock, DecBlock, DuplicateOrder, Channels4, Channels5, Channels6, Channels7, Channels8, SplitHQ,
		Width4, Width8, Width12, Width16, FileInfo, PaletteChanged, RedLevel, GreenLevel, BlueLevel,
		ResetColors, UndoColors, Color0, Color1, Color2, Color3, Color4, Color5, Color6, Color7, Mute0, Mute1, Mute2, Mute3, Mute4, Mute5, Mute6, Mute7,
		Mute8, Mute9, Mute10, Mute11, Mute12, Mute13, Mute14, Mute15,
		OrderAbove2, OrderAbove, OrderCenter, OrderBelow, OrderBelow2, SetOrder, SetBPM, SetTicks, SetInstrument, SetRow, GridSelect,
		Undo, Redo, CutTrack, CopyTrack, PasteTrack, CutBlock, CopyBlock, PasteBlock,
		InsertLine, DeleteLine, Expand, Shrink, PlayRow,
		PlayPage, FilePage, BlockPage, EditPage, InstrumentPage, MiscPage, VolumePage, TransposePage, RangePage,
		Hex, Decimal, Open, Save, Instruments, Settings, Samples, Transpose, Advanced,
		OpenSection, SectionApplied, ApplyPatternEdit, AddInstrument, RemoveInstrument, ToggleInstrument,
		SynthEditor, SynthApplied, MessageEditor, MessageFile, LoadMessage, SaveMessage, CancelMessage, Quick, SampleFilter, WriteFilter, ToggleSTSlides, ToggleTempoMode,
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
		FieldDigit0, FieldDigit31=FieldDigit0+31, FieldDigit63=FieldDigit0+63,
		FieldAlt0, FieldAlt15=FieldAlt0+15, FieldLeft, FieldRight, ToggleAdvance, EraseNoteInstrument, HoldChord, HoldNote,
		ArmAll, ArmSong, ArmQuit, ConfirmMisc, ClearAllConfirmed, ClearSequence,
		AddPaths, RemovePaths, NoteB, PTKeys, EightColumns, MouseCursor, DepthTwo,
		SaveClassicPrefs, WorkbenchOpen, WorkbenchClose, RecordBlock, RecordSong,
		VolumeTrack0, VolumeTrack15=VolumeTrack0+15,
		TrackDown10, TrackDown1, SetTrackVolume, TrackUp1, TrackUp10,
		MasterDown10, MasterDown1, SetMasterVolume, MasterUp1, MasterUp10,
		AffectSong, AffectBlock, AffectTrack, AffectTracks, AffectRange, AffectAll, AffectCurrent,
		TransposeUp, TransposeDown, OctaveUp, OctaveDown, DeleteInstrumentNotes,
		PlayTransposeDown, SetPlayTranspose, PlayTransposeUp, ReplaceInstrument, SourceInstrument,
		SourceNote, TargetNote, ReplaceNote, SwapNotes, SetAnnotation, SwapInstruments, TargetInstrument,
		PrevSourceInstrument, NextSourceInstrument, PrevTargetInstrument, NextTargetInstrument, CancelNotePick,
		RangeTrack0, RangeTrack15=RangeTrack0+15, RangeSet, RangeClearTracks,
		RangeSelectTrack, RangeSelectBlock, RangeCancel, RangeCopy, RangeCut, RangePaste,
		RangePasteSelected, RangeClear, RangeSpread2, RangeSpread3, RangeSpread4,
		RangeSlide1, RangeSlide2, RangeSlideVolume, RangeEcho, EchoDistance, EchoMinimum,
		ChordMode, ChordReset, ChordReleased,
		NotationPage, StaffClick, ScoreInsert, ScoreDelete, ScoreHide, ScoreNumbers, ScoreSave,
		ScoreTranspose, ScoreFirst, ScoreEnd, ScorePrint, ScoreHeader, ScoreNotesOut, ScoreTextOut,
		ScoreToFile, ScoreFeed, ScoreAll, ScoreClear, FewerSigns, MoreSigns, Sharps, Flats, ThreeFour, FourFour,
		ScorePreset, ScorePresetLast=ScorePreset+4,
		ScoreValue, ScoreValueLast=ScoreValue+9,
		ScoreShow, ScoreGhost=ScoreShow+16, ScoreSelect=ScoreGhost+16, ScoreLast=ScoreSelect+15,
		LiveSynthPage, SynthRow, SynthColumn, SynthInsert, SynthDelete, SynthTransition,
		SynthVolSpeed, SynthWaveSpeed, SynthFaster, SynthSlower, SynthUp, SynthDown,
		SynthLeft, SynthRight, SynthDigit, SynthDigitLast=SynthDigit+15,
		SynthCommand, SynthHigh, SynthLow, SynthNumeric, SynthOpcode, SynthOpcodeLast=SynthOpcode+15,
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
		EraseCell, AutoSpace, CycleOctave, ToggleChord, MidiSettings, InstrumentMidi,
		SamplePage, PCMGraph, PCMLength, PCMStart, PCMEnd, PCMGain, PCMGainEnd, PCMDelay, PCMDecay, PCMEchoCount,
		PCMPitch, PCMDestination, PCMNoiseLevel, PCMDepth, PCMPhase, PCMPickPitch, PCMPickDestination,
		PCMPlayDisplay, PCMPlayRange, PCMRangeAll, PCMShowRange, PCMShowAll, PCMZoomIn, PCMZoomOut,
		PCMDots, PCMFreehand, PCMUndo, PCMRedo, PCMMonitor, PCMRecord, PCMLoad, PCMSave,
		PCMDiscard, PCMToSynth, PCMChangeRate, PCMOctaveUp, PCMOctaveDown,
		PCMClear, PCMDelete, PCMCut, PCMCopy, PCMPaste, PCMReverse, PCMMix, PCMEcho, PCMVolume, PCMFilter, PCMBoost, PCMNoise,
		PCMLoop, PCMLoopStart, PCMLoopEnd, PCMLoopDec, PCMLoopInc, PCMPrevZero, PCMNextZero, PCMLoopRange, PCMFromLoop,
		PCMRetain, PCMBlank, PCMStartTake, PCMCancel, PCMFinish, PCMInputError, ArmTrack,
		FocusInstrumentName, ClearInstrumentName, FocusLoopStart, ResetMidiEffects, Quit, Run,
		PlayPanel, SequencePanel, TempoPanel, TempoValue, LengthValue, EditorPanel, EditorTitle, EditorTempo, InstrumentValue,
		OrderValue, BlockValue, EditorHelp, SongTitleValue,
		TrackBank, MasterArrow, SelectedTrack, VolumeDivider, VolumeLogo,
		RangeEndpoint0, RangeEndpoint1, RangeEndpoint2, RangeEndpoint3, ProgramContents,
		TransposeValue, InstrumentNumber, PitchGroup, FineGroup, InstrumentLength, LevelValue,
		Component0, Component1, Component2, SaveFormatGroup, FileToolGroup, PagePanel, BrowserPanel, DiskName,
		ScoreNote, ScoreLength, ScoreSigns, ScoreNotes, ScoreRests, ScoreBank0, ScoreBank1, ScoreBank2,
		ScoreControls, LibraryStatus, WelcomePanel, WelcomeTitle, SynthEditorPanel, WaveHex, WaveCount, WaveStart, WaveEnd,
		SynthCell, SynthCellLast=SynthCell+23,
		StatusPanel, PositionFrame, BlockFrame, InstrumentFrame, NameFrame, SongFrame,
		OrderCountValue, BlockCountValue, InstrumentNameValue, SongNumberValue, ToolbarPanel, ChordPanel, MessageTools, MapTools,
		BlockRowsValue, BlockFactorValue, ApplyBlockEdit, SetRangeOptions,
		ScoreBack, ScoreForward, ScoreEdit, ScorePosition, ScoreStatus, PaletteStatus, SampleTools, PCMStatus, PCMResize, PCMWavePage, SynthTableStatus,
		SynthWavePage, SynthBankPage, SynthWaveNumber, SynthWaveGraph, SynthBankInfo,
		SynthSelectWave, SynthSetLength, SynthSetStretch, SynthSetVolume, ToggleRotation, TimerTitle, TimerValue, MemoryValue, StatusText, ModeText, Spectrum,
		EditorTools, EditorToolsPanel, ActionCount
	};

	// Standard editor controls, including the small editor pages.
	Action editorAction(int control);
	Action standardCommand(int control,bool shift,int &input);
	inline int channelCount(int count,Action action,int limit)
	{
		if (action==MoreChannels) return count+2>limit ? limit : count+2;
		if (action==FewerChannels && count>2) return count<=4 ? 2 : count-2;
		return count;
	}
	// The panel displays octaves 0..7. The pattern editor stores them as 1..8.
	inline int adjustOctave(int octave,Action action)
	{
		if (action==NextOctave && octave<7) return octave+1;
		if (action==PrevOctave && octave>0) return octave-1;
		return octave;
	}
	inline int adjustStep(int step,Action action)
	{
		if (action==MoreStep) return step<16 ? step+1 : 0;
		if (action==LessStep) return step>0 ? step-1 : 16;
		return step;
	}
	Action playButtonAction(int control,bool shift);
	Action typingAction(int control,bool med,bool shift,bool caps,int octave,int &input);

	// Hunk 16+$270. A range keeps both coordinates even in click-to-mute mode.
	inline Action patternClick(bool extend,bool mouseCursor)
	{
		return extend ? SelectRange : mouseCursor ? GridSelect : MuteVisible;
	}

	struct ClassicOptions {
		bool includeInfo=true,addPaths=false,removePaths=false,noteB=true,ptKeys=false;
		bool eightColumns=false,mouseCursor=true,depthTwo=false;
		bool toggle(Action a)
		{
			switch (a) {
			case FileInfo: includeInfo=!includeInfo; break;
			case AddPaths: addPaths=!addPaths; break;
			case RemovePaths: removePaths=!removePaths; break;
			case NoteB: noteB=!noteB; break;
			case PTKeys: ptKeys=!ptKeys; break;
			case EightColumns: eightColumns=!eightColumns; break;
			case MouseCursor: mouseCursor=!mouseCursor; break;
			case DepthTwo: depthTwo=!depthTwo; break;
			default: return false;
			}
			return true;
		}
	};

	// Modified clicks are MilkyTracker extensions. Leave the v4 grid
	// gestures (including Shift for range selection) alone.
	inline Action recordTransport(Action action,bool shift)
	{
		if (shift && action==Play) return RecordSong;
		if (shift && action==PlayBlock) return RecordBlock;
		return action;
	}
	inline Action recordingAction(Action action,bool shift,int &input)
	{
		if (!shift) return action;
		if (action>=Mute0 && action<=Mute15) {
			input=action-Mute0;
			return ArmTrack;
		}
		if (action==MuteVisible || action==SoloVisible) return ArmTrack;
		return recordTransport(action,shift);
	}

	// Only the next confirmation can execute an armed MISC command.
	inline Action miscCommand(Action &armed,Action action)
	{
		const Action previous=armed;
		armed=None;
		if (action==ConfirmMisc) {
			if (previous==ArmAll) return ClearAllConfirmed;
			if (previous==ArmSong) return ClearSequence;
			if (previous==ArmQuit) return Quit;
		} else if (action>=ArmAll && action<=ArmQuit && action!=previous) armed=action;
		return None;
	}
}

#endif
