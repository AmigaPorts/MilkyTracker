#ifndef TRACKER_MED_PAGE_STATE_H
#define TRACKER_MED_PAGE_STATE_H

#include "TrackerActions.h"
#include "MEDKeyEditor.h"
#include "MEDScore.h"
#include "MEDLibrary.h"
#include "MEDRange.h"
#include "MEDChordEntry.h"

namespace TrackerActions { struct MEDKeySettings; }
class ModuleEditor;
class PlayerController;
class PatternEditor;
struct MEDEditView;
struct MEDRangeView;
struct MEDBlockMenu;
struct MEDVolumeView;
struct MEDTransposeView;

// Page edits target the current document. Confirmations are returned before
// any destructive operation so either toolkit can display its own requester.
struct MEDPageState
{
	MEDLibrary library;
	MEDScore::Settings score={};
	ModuleEditor *scoreOwner=nullptr;
	bool bindScore(ModuleEditor &doc);
	void resetScore(const MEDNotation &n);
	const char *scoreCommand(ModuleEditor &editor,TrackerActions::Action action,int value,
	                         const MEDScore::Bar &bar,int tracks,bool playing,bool entry);
	int firstTrack=0,volumeTrack=0,estimate=-1,factor=2;
	bool chord=false,chordReset=true;
	bool afterLast=false;
	enum class SequenceResult { Unhandled, Ignored, Moved, Edited, Length, Repeat };
	SequenceResult sequenceCommand(ModuleEditor &doc,PlayerController &player,TrackerActions::Action action,int value,bool classic=true);
	MEDTrackMask selectedTracks;
	void changeVolume(ModuleEditor &doc,PlayerController &player,int bank,TrackerActions::Action action,int value);
	MEDVolumeView volumeView(const TXMHeader &header,int firstVisible) const;
	static MEDRangeView selectionView(PatternEditor &edit);
	MEDRangeView rangeView(PatternEditor &edit,int firstVisible,bool chordEnabled) const;
	// Hunk 6+$820 walks the selection up to the starting track. At
	// +$59c only the first participating release completes this row.
	int nextChordTrack(MEDChordEntry &keys,int source,int current,int tracks) const
	{
		return MEDRange::nextTrack(selectedTracks,tracks,current,keys.press(source,current));
	}
	int finishChordTrack(MEDChordEntry &keys,int source,int current,int tracks) const
	{
		const int first=keys.release(source);
		if (first<0 || first>=tracks) return -1;
		return chordReset ? first : current;
	}
	int echoDistance=4,echoMinimum=1;
	BlockEditor::Clipboard blockBuffer;
	MEDKeyEditor program;
	void describeProgram(MEDEditView &view,bool med,bool decimal) const;
	bool programCommand(PatternEditor &edit,TrackerActions::Action action);
	static bool resizePattern(PatternEditor &edit,TrackerActions::Action action);
	enum class CellEdit { Unhandled, Ignored, Stay, Advance };
	static CellEdit editCell(PatternEditor &edit,TrackerActions::Action action,int tracks,bool writable);
	static bool writeStandardField(PatternEditor &edit,int inner,int digit);
	bool writeModifiedNote(PatternEditor &edit,int tracks,int note,int instrument,int alt);
	bool writeField(ModuleEditor &doc,TrackerActions::Action action,int column,int tracks);
	bool writeEntry(ModuleEditor &doc,TrackerActions::Action action,int tracks,const MEDChordEntry &chordKeys);
	// A handled command with target -1 leaves the selection unchanged.
	static bool instrumentCommand(ModuleEditor &doc,TrackerActions::Action action,
	                              TrackerActions::MEDKeySettings *keys,int &target);
	static int octaveCommand(ModuleEditor &doc,TrackerActions::Action action,int current,bool classic);
	static void auditionRow(ModuleEditor &doc,PlayerController &player,int tracks,const bool *muted);
	static void cell(char *out,const mp_ubyte *slot,unsigned effects,bool classic,bool med,bool decimal);
	TrackerActions::TransposeView trans={};
	MEDTransposeView transposeView(const XModule &module,bool classic=true) const;
	bool pickTransposeNote(int note);
	MEDPageState() { selectedTracks.set(); }
	// A new document must not inherit the previous song's range or cursor
	// state. Keep session data such as the clipboard and programmed keys.
	void resetDocumentState()
	{
		scoreOwner=nullptr;
		afterLast=false;
		firstTrack=volumeTrack=0;
		estimate=-1;
		trans={};
		selectedTracks.set();
	}
	struct Result { const char *question,*notice; };
	static Result changeInstrumentCount(ModuleEditor &doc,TrackerActions::Action action,bool approved=false);
	MEDBlockMenu blockMenu(ModuleEditor &doc,bool range=false,bool chordEnabled=false) const;
	Result applyBlockMenu(ModuleEditor &doc,PlayerController &player,const MEDBlockMenu &menu,bool approved=false,bool entry=false);
	Result printScore(ModuleEditor &doc,const std::string &name,bool approved=false) const;
	static Result librarySave(ModuleEditor &doc,MEDPaths::Directory *dir,TrackerActions::Action action,bool approved);
	static const char *libraryLoad(ModuleEditor &doc,TrackerActions::Action action,const char *name,
	                               const char *entry,bool addPaths);
	static TrackerActions::InstrumentView instrumentDetails(ModuleEditor *editor);
	static bool handles(TrackerActions::Action action,bool classic=true,bool shortcuts=false);
	Result execute(ModuleEditor &doc,PlayerController &player,TrackerActions::Action action,
	               int value,bool entry,const char *text=nullptr,bool approved=false);
};
#endif
