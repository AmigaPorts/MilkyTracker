// TRANS commands operate on 1-based pitches and instrument IDs. The full
// tracker stores pitches directly, while the compact MOD editor stores periods.
#ifndef MILKYTRACKER_MED_TRANSPOSE_OPS_H
#define MILKYTRACKER_MED_TRANSPOSE_OPS_H

#include "MEDTrackMask.h"
#include "TrackerActions.h"
#include <algorithm>

struct MEDTransposeOps {
	using Action=TrackerActions::Action;
	using View=TrackerActions::TransposeView;
	enum Operation { Shift, ReplacePitch, ExchangePitch, ReplaceID, ExchangeID, DeleteID };
	Operation operation=Shift;
	const MEDTrackMask *selected=nullptr;
	int amount=0, from=0, to=0, instrument=0;
	int firstTrack=0, lastTrack=65535, firstRow=0, lastRow=65535;

	static bool select(View &v,Action action,int current,int count)
	{
		using namespace TrackerActions;
		if (action>=AffectSong && action<=AffectRange) v.scope=action-AffectSong;
		else if (action==AffectAll || action==AffectCurrent) v.current=action==AffectCurrent;
		else if (action==CancelNotePick) v.picking=0;
		else if (action==SourceNote || action==TargetNote) {
			int index=action==SourceNote ? 1 : 2;
			v.picking=v.picking==index ? 0 : index;
		} else if (action>=PrevSourceInstrument && action<=NextTargetInstrument) {
			int &id=v.instrument[action>=PrevTargetInstrument];
			const int step=action==PrevSourceInstrument || action==PrevTargetInstrument ? -1 : 1;
			if (count) id=std::max(1,std::min(count,(id?id:current)+step));
		} else if (action==SourceInstrument || action==TargetInstrument)
			v.instrument[action==TargetInstrument]=current;
		else return false;
		return true;
	}

	static bool pick(View &v,int pitch,int last)
	{
		if (!v.picking || pitch<1 || pitch>last) return false;
		v.note[v.picking-1]=pitch;
		v.picking=0;
		return true;
	}

	static int playback(Action action,int current,int input,int limit)
	{
		using namespace TrackerActions;
		const int n=action==SetPlayTranspose ? input : current+(action==PlayTransposeUp?1:-1);
		return std::max(-limit,std::min(limit,n));
	}

	const char *configure(const View &v,Action action,int current)
	{
		using namespace TrackerActions;
		instrument=v.current ? current : 0;
		if (action>=TransposeUp && action<=OctaveDown) {
			static const int shifts[]={1,-1,12,-12};
			operation=Shift;
			amount=shifts[action-TransposeUp];
		} else if (action==ReplaceNote || action==SwapNotes) {
			operation=action==SwapNotes ? ExchangePitch : ReplacePitch;
			from=v.note[0];
			to=v.note[1];
			if (!from || !to) return "Click each note field and play a note.";
		} else if (action==DeleteInstrumentNotes || action==SwapInstruments || action==ReplaceInstrument) {
			operation=action==DeleteInstrumentNotes ? DeleteID : action==SwapInstruments ? ExchangeID : ReplaceID;
			from=v.instrument[0];
			to=v.instrument[1];
			if (!from || (!to && operation!=DeleteID)) return "Select an instrument and click its number field.";
		} else return "Unknown transpose command";
		return nullptr;
	}

	// v4 hunk 22+$14dc. DEL also clears instrument-only events. Exchange
	// and replace IDs only on notes. The CURR filter applies to pitch edits.
	bool transform(int &note,int &id,int last) const
	{
		const int pitch=note,source=id;
		if (operation==DeleteID) {
			if (id==from) note=id=0;
		} else if (note>0 && note<=last) {
			if (operation==ReplaceID || operation==ExchangeID) {
				if (id==from) id=to;
				else if (operation==ExchangeID && id==to) id=from;
			} else if (!instrument || id==instrument) {
				if (operation==Shift) {
					note+=amount;
					if (note<1) note+=12;
					if (note>last) note-=12;
				} else if (note==from) note=to;
				else if (operation==ExchangePitch && note==to) note=from;
			}
		}
		return note!=pitch || id!=source;
	}

	template<class Edit>
	bool visit(int tracks,int rows,Edit edit) const
	{
		if (firstRow<0 || firstTrack<0) return false;
		bool changed=false;
		for (int row=firstRow;row<rows && row<=lastRow;++row)
		for (int track=firstTrack;track<tracks && track<=lastTrack;++track) {
			if (selected && (unsigned(track)>=selected->size() || !(*selected)[track])) continue;
			changed|=edit(track,row);
		}
		return changed;
	}
};
#endif
