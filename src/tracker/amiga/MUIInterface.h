#ifndef MILKYTRACKER_MUI_INTERFACE_H
#define MILKYTRACKER_MUI_INTERFACE_H

#include "../MEDPlayLayout.h"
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
	using namespace TrackerActions;
	using TrackerActions::Open; // also an AmigaDOS function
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
	struct View : MEDPlayView {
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
		int firstTrack, tracks, block, row, levels[16], rowCount, instruments, cursor;
		int blockCount, ins, seconds;
		bool medKeys, chord, entry, follow, wrap, instrumentEnabled, muted[16];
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
		int octave=4,step=1,playback=0;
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
