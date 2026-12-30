#include "CompactTracker.h"
#include "MEDTransposeOps.h"

using namespace TrackerActions;

MEDTransposeView CompactTracker::transposeView() const
{
	auto view=transpose;
	for (int i=0;i<2;++i) noteName(view.notes[i],view.note[i]-1);
	return view;
}

bool CompactTracker::pickTransposeNote(int note)
{
	if (note<0 || note>=24) return false;
	return MEDTransposeOps::pick(transpose,1+note+12*octave,36);
}

unsigned CompactTracker::playPeriod(unsigned period) const
{
	const int shift=transpose.amount;
	if (!period || !shift) return period;
	// Exact MOD table periods inside the three octaves. Preserve detuning
	// on non-table periods and allow the player to go beyond the editor.
	const int pitch=song.pitch(period);
	const unsigned target=song.period(pitch+shift);
	if (target && song.period(pitch)==period) return target;
	const unsigned ratio=song.period(12+shift);
	return std::max(1u,(period*ratio+214)/428);
}

const char *CompactTracker::editTranspose(Action a,int value,const char *text,bool (*confirmSong)())
{
	if (MEDTransposeOps::select(transpose,a,instrument,31)) return nullptr;
	// MOD has no song annotation or play-transpose field. Keep these out
	// of the title, sample names and pattern bytes.
	if (a>=PlayTransposeDown && a<=PlayTransposeUp) {
		transpose.amount=MEDTransposeOps::playback(a,transpose.amount,value,MEDTransposeView::MaxShift);
		return nullptr;
	}
	if (a==SetAnnotation) {
		if (!text || std::strlen(text)>MEDTransposeView::AnnotationLength) return "Text too long";
		std::strcpy(transpose.annotation,text);
		return nullptr;
	}
	if (playing) return "Stop playback to edit";
	MEDTransposeOps op;
	if (const char *error=op.configure(transpose,a,instrument)) return error;

	const auto scope=Action(AffectSong+transpose.scope);
	unsigned first=song.block(order),last=first;
	const MEDTrackMask mask(range.selected);
	switch (scope) {
	case AffectSong:
		if (confirmSong && !confirmSong()) return nullptr;
		// Traverse stored patterns once, including gaps and repeated orders.
		first=0;
		last=song.highest();
		break;
	case AffectTrack: op.firstTrack=op.lastTrack=channel; break;
	case AffectTracks: op.selected=&mask; break;
	case AffectRange:
		if (range.firstTrack<0) return "Shift-click to select a range";
		op.firstTrack=range.firstTrack;
		op.lastTrack=range.lastTrack;
		op.firstRow=range.firstRow;
		op.lastRow=range.lastRow;
		break;
	default: break;
	}
	for (unsigned pattern=first;pattern<=last;++pattern) {
		dirty|=op.visit(song.channels,64,[&](int track,int line) {
			auto cell=song.patternCell(pattern,line,track);
			const int pitch=song.pitch(cell.period())+1;
			int note=pitch,id=cell.instrument();
			if (!op.transform(note,id,36)) return false;
			// ID-only edits must preserve even non-table periods bit for bit.
			cell.note(note==pitch ? cell.period() : song.period(note-1),id);
			return true;
		});
	}
	return nullptr;
}
