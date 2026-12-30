#ifndef MILKYTRACKER_MUI_INTERFACE_H
#define MILKYTRACKER_MUI_INTERFACE_H

#include "../MEDPlayLayout.h"
#include "../MEDEditView.h"
#include "../ClassicGrid.h"
#include "../ClassicMeters.h"
#include "../MEDLibrary.h"
#ifdef MILKY_MUI_OCTAMED
#include "MEDStaff.h"
#include "MEDLiveSynth.h"
#include "MEDSampleEditor.h"
#endif

class ModuleEditor;
struct MEDPageState;
class PlayerController;
struct MEDSongList;
enum class MEDSaveScope;
class PlayerMaster;
enum class TrackerSection;

namespace MUIInterface
{
	using namespace TrackerActions;
	using TrackerActions::Open; // also an AmigaDOS function
	// Standard grid columns use 11 cells per channel after the row number.
	enum { GridTracks=TrackerGrid::Tracks, GridRows=TrackerGrid::Rows, GridLeft=TrackerGrid::Left, GridStride=TrackerGrid::Stride };
	using TrackerActions::InstrumentView;
	using EditView=MEDEditView;
	using TrackerActions::ClassicOptions;
	struct View : MEDStatusView {
#ifdef MILKY_MUI_OCTAMED
		SynthView live;
		MEDSampleView pcm;
		MEDScore::Settings score;
		MEDScore::Bar bar;
#endif
		MEDTransposeView trans;
		MEDRangeView range;
		ClassicOptions options;
		MEDVolumeView volume;
		EditView editing;
		InstrumentView details;
		char title[24], rows[ClassicGrid::Rows][16][10];
		bool highlighted[GridRows];
		unsigned char selected[GridRows];
		int factor;
		ClassicMeters meters;
		int firstTrack, tracks, row, levels[16], rowCount, instruments, cursor;
		int seconds;
		bool medKeys, follow, wrap, instrumentEnabled, muted[16], armed[16];
		char lines[GridRows][80];
		int repeat,mainVolume,estimate,peaks[2];
		signed char trace[16][48];
	};

	void loadColors(const unsigned short *rgb);
	void storeColors(ModuleEditor &module);
	void configure(bool standard, bool octamed, bool inWindow=false,bool medKeys=false);
	bool initialMedKeys();
	void setWindowed(bool inWindow);
	void setScreenHeight(int height);
	bool isSmall();
	inline int gridTracks() { return isSmall()?5:GridTracks; }
	int gridRows();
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
	const char *fileName(Action action,const char *suffix=nullptr);
	const char *songTitle();
	const MEDFileView *fileSelection();
	void refreshFiles();
	MEDPaths::Directory *listDirectory();
	void refreshSampleList();
	void sampleListDiskCommand(Action action);
	const char *sampleListEntry();
#ifdef MILKY_MUI_OCTAMED
	bool liveSynthActive();
	const MEDSampleStroke &sampleStroke();
	bool sampleActive();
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
	void openScore(ModuleEditor &module,Preferences &prefs,MEDPageState &state,bool entry);
	void openEdit(ModuleEditor &module,Preferences &prefs,const EditView &view);
	void openMisc(ModuleEditor &module,Preferences &prefs,ClassicOptions &options);
	void openTables(ModuleEditor &module,Preferences &prefs);
	void applyWaveBank(Action action);
	void openSampleTools(ModuleEditor &module,Preferences &prefs,PlayerController &player);
	bool sampleToolsChangeAudio(Action action);
	void applySampleTools(Action action);
	void openFiles(ModuleEditor &module,Preferences &prefs,MEDFileDialog &files,ClassicOptions &options);
	void openPlay(ModuleEditor &module,Preferences &prefs,PlayerController &player);
	bool editActive();
	void refreshEdit(const EditView &view);
	void openTranspose(ModuleEditor &module,Preferences &prefs,MEDPageState &state);
	void openVolume(ModuleEditor &module,Preferences &prefs,MEDPageState &state,PlayerController &player);
	void openBlockMenu(ModuleEditor &module,Preferences &prefs,const MEDBlockMenu &menu);
	const MEDBlockMenu &blockSelection();
	void openInstrumentFields(ModuleEditor &module,Preferences &prefs,MEDPageState &state,PlayerController &player,Action key);
	void openSection(TrackerSection section,ModuleEditor &module,Preferences &prefs,const char *driver);
	void transferMessage();
	void editSynth(ModuleEditor &module,PlayerMaster &master,Action action=SynthEditor);
	const char *instrumentName();
	void refreshLists(ModuleEditor &module);
	void waitFrame();
	Action poll();
	bool acceptsNotes();
	int inputValue();
	int patternColumn();
	const char *annotationText();
	bool needsUpdate(unsigned now,bool playing,bool edited);
	bool showScopes();
	bool showPeaks();
	bool showEffect(Action effect);
	void draw(const View &view);
	void dispose();
}
#endif
