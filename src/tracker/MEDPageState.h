#ifndef TRACKER_MED_PAGE_STATE_H
#define TRACKER_MED_PAGE_STATE_H

#include "TrackerActions.h"
#include "BlockEditor.h"
#include "MEDRange.h"

class ModuleEditor;
class PlayerController;

// Page edits target the current document. Confirmations are returned before
// any destructive operation so either toolkit can display its own requester.
struct MEDPageState
{
	int firstTrack=0,volumeTrack=0,estimate=-1,factor=2;
	bool chord=false,chordReset=true;
	MEDTrackMask selectedTracks;
	int echoDistance=4,echoMinimum=1;
	BlockEditor::Clipboard blockBuffer;
	TrackerActions::TransposeView trans={};
	MEDPageState() { selectedTracks.set(); }
	struct Result { const char *question,*notice; };
	static TrackerActions::InstrumentView instrumentDetails(ModuleEditor *editor);
	static bool handles(TrackerActions::Action action,bool classic=true,bool shortcuts=false);
	Result execute(ModuleEditor &doc,PlayerController &player,TrackerActions::Action action,
	               int value,bool entry,const char *text=nullptr,bool approved=false);
};
#endif
