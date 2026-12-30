#include "MEDPageState.h"
#include "MEDEditView.h"
#include "MEDScoreEditor.h"
#include "MEDInstrumentFields.h"
#include "MEDVolumeEditor.h"
#include "MEDPlayLayout.h"
#include "MEDShortcuts.h"
#include "MEDMappedCell.h"
#include "MEDPatternEffect.h"
#include "MEDPreferences.h"
#include "PatternTools.h"
#include "MEDEffect.h"
#include <cstdio>
#include "ModuleEditor.h"
#include "PatternEditor.h"
#include "SampleEditor.h"
#include "SampleLoaderGeneric.h"
#include "XMFile.h"
#include "PlayerController.h"
#include "MidiStream.h"
#include "MEDTranspose.h"
#include <algorithm>
#include <cstring>

using namespace TrackerActions;

bool MEDMiscView::store(ModuleEditor &doc) const
{
	auto &med=doc.getModule()->header.med;
	if (med.hasPalette==attached && (!attached || !std::memcmp(med.colors,colors,sizeof(colors))))
		return false;
	med.hasPalette=attached;
	if (attached) std::memcpy(med.colors,colors,sizeof(colors));
	doc.setChanged();
	return true;
}

MEDTransposeView MEDPageState::transposeView(const XModule &m,bool classic) const
{
	MEDTransposeView v={};
	static_cast<TransposeView &>(v)=trans;
	v.amount=m.header.med.playTranspose;
	std::snprintf(v.annotation,sizeof(v.annotation),"%.*s",int(MEDTransposeView::AnnotationLength),m.message?m.message:"");
	for (int i=0;i<2;++i) {
		int n=trans.note[i];
		if (classic && n>24 && (m.header.flags&XModule::MODULE_MEDTIMING)) n-=24;
		if (n) PatternTools::getNoteName(v.notes[i],n);
		else std::strcpy(v.notes[i],"---");
	}
	return v;
}

bool MEDPageState::pickTransposeNote(int note)
{
	if (!trans.picking || note<1 || note>=PatternTools::getNoteOffNote()) return false;
	trans.note[trans.picking-1]=note;
	trans.picking=0;
	return true;
}

MEDVolumeView MEDPageState::volumeView(const TXMHeader &h,int firstVisible) const
{
	MEDVolumeView v={};
	v.bank=std::max(0,firstVisible)&~15;
	v.selected=volumeTrack;
	v.master=XModule::vol255to64(h.mainvol);
	for (int i=0;i<16;++i) v.levels[i]=h.trackVolume(v.bank+i);
	return v;
}

void MEDPageState::changeVolume(ModuleEditor &doc,PlayerController &player,int bank,Action action,int input)
{
	if (action<VolumeTrack0 || action>MasterUp10) return;
	auto &h=doc.getModule()->header;
	const bool master=action>=MasterDown10;
	if (!master && (bank<0 || bank>48)) return;
	if (action<=VolumeTrack15) {
		volumeTrack=action-VolumeTrack0;
		return;
	}
	const int track=bank+volumeTrack;
	const int current=master ? XModule::vol255to64(h.mainvol) : h.trackVolume(track);
	const int delta=MEDVolumeView::step(action);
	const int level=MEDVolumeView::clamp(delta ? current+delta : input);
	if (level==current) return;
	if (master) {
		h.mainvol=XModule::vol64to255(level);
		player.queueVolumeUpdate();
	} else {
		h.trackGain[track]=level+1;
		player.queueVolumeUpdate(track);
	}
	doc.setChanged();
}

MEDVolumeEditor::MEDVolumeEditor(MEDPageState &state,ModuleEditor &doc,PlayerController &player)
	:state(state),doc(doc),player(player),
	 view(state.volumeView(doc.getModule()->header,doc.getPatternEditor()->getCursor().channel))
{
}

void MEDVolumeEditor::handle(TrackerUIUpdates &ui,Action action,const char *text)
{
	if (action<VolumeTrack0 || action>MasterUp10) return;
	const bool entry=action==SetTrackVolume || action==SetMasterVolume;
	int value=0;
	if (entry) {
		if (!text) return;
		for (const char *p=text;*p;++p) {
			if (*p<'0' || *p>'9' || p-text>=2) {
				ui.setValue(action,action==SetTrackVolume ? view.levels[view.selected] : view.master,64);
				return;
			}
			value=value*10+(*p-'0');
		}
	}
	state.changeVolume(doc,player,view.bank,action,value);
	const auto next=state.volumeView(doc.getModule()->header,view.bank);
	next.update(ui,&view);
	// A clamped edit can leave the model unchanged. Restore the field
	// even when there was no level change for update() to report.
	if (entry) {
		const int before=action==SetTrackVolume ? view.levels[view.selected] : view.master;
		if (before==MEDVolumeView::clamp(value)) ui.setValue(action,before,64);
	}
	if (action==VolumeTrack0+view.selected) ui.select(action,true);
	view=next;
}

MEDRangeView MEDPageState::selectionView(PatternEditor &edit)
{
	auto &s=edit.getSelection();
	MEDRangeView v={};
	v.firstTrack=v.lastTrack=v.firstRow=v.lastRow=-1;
	if (s.isValid()) {
		v.firstTrack=std::min(s.start.channel,s.end.channel);
		v.lastTrack=std::max(s.start.channel,s.end.channel);
		v.firstRow=std::min(s.start.row,s.end.row);
		v.lastRow=std::max(s.start.row,s.end.row);
	}
	return v;
}

MEDRangeView MEDPageState::rangeView(PatternEditor &edit,int firstVisible,bool chordEnabled) const
{
	auto v=selectionView(edit);
	v.bank=std::max(0,std::min(firstVisible,int(selectedTracks.size())-1))&~15;
	for (int i=0;i<16;++i)
		if (selectedTracks[v.bank+i]) v.selected|=1u<<i;
	v.chord=chordEnabled;
	v.reset=chordReset;
	v.distance=echoDistance;
	v.minimum=echoMinimum;
	return v;
}

MEDPageState::Result MEDPageState::changeInstrumentCount(ModuleEditor &doc,Action action,bool approved)
{
	if (action==AddInstrument) {
		if (doc.allocateInstrument()<0) return {nullptr,"Instrument limit reached."};
	} else if (action==RemoveInstrument) {
		if (doc.getNumInstruments()<=1) return {nullptr,"Keep at least one instrument."};
		if (!approved) return {"Remove the last instrument?",nullptr};
		doc.freeInstrument();
	}
	if (doc.getCurrentInstrumentIndex()<0 || doc.getCurrentInstrumentIndex()>=doc.getNumInstruments()) {
		const int index=doc.getNumInstruments()-1;
		doc.setCurrentInstrumentIndex(index);
		doc.getPatternEditor()->setCurrentInstrument(index+1);
		doc.setCurrentSampleIndex(0);
		doc.reloadSample(index,0);
	}
	return {};
}

bool MEDPageState::instrumentCommand(ModuleEditor &doc,Action action,MEDKeySettings *keys,int &target)
{
	const int current=doc.getCurrentInstrumentIndex(), count=doc.getNumInstruments();
	target=-1;
	switch (action) {
	case FirstInstrument: target=0; break;
	case LastInstrument: target=count-1; break;
	case PrevInstrument: target=current-1; break;
	case NextInstrument: target=current+1; break;
	case InstrumentUp: target=std::max(0,current-16); break;
	case InstrumentDown: target=std::min(count-1,current+16); break;
	case LastUsedInstrument: {
		const auto &module=*doc.getModule();
		for (target=count-1;target>0;--target) {
			if (target<63 && module.header.med.midi[target].channel) break;
			int slot=0;
			while (slot<doc.getNumSamples(target) && !doc.getSampleInfo(target,slot)->samplen) ++slot;
			if (slot<doc.getNumSamples(target)) break;
		}
		break;
	}
	case NearestInstrument: {
		auto &edit=*doc.getPatternEditor();
		const auto &pos=edit.getCursor();
		if (const auto *p=edit.getPattern())
			target=MEDKeyEditor::nearestInstrument(*p,pos.channel,pos.row)-1;
		break;
	}
	default:
		if (!keys || !keys->padCommand(action,current,target)) return false;
	}
	if (target<0 || target>=count) target=-1;
	return true;
}

int MEDPageState::octaveCommand(ModuleEditor &doc,Action action,int current,bool classic)
{
	const int ins=doc.getCurrentInstrumentIndex();
	const bool midi=classic && ins>=0 && ins<63 && doc.getModule()->header.med.midi[ins].channel;
	return MEDKeys::selectOctave(action,current,midi);
}

// Keep the mixer off the order array while it moves. Do not stop or
// restart the transport when the user edits a playing song.
namespace {
struct OrderEditPause {
	PlayerController &player;
	const bool pause;
	explicit OrderEditPause(PlayerController &p) : player(p),pause(p.isPlaying() && !p.isSuspended())
	{
		if (pause) player.suspendPlayer(false,false);
	}
	~OrderEditPause() { if (pause) player.resumePlayer(false); }
};
}

// The v4 sequence cursor can sit on the blank line past the last order.
// Keep that state out of the player and independent of the block being edited.
MEDPageState::SequenceResult MEDPageState::sequenceCommand(ModuleEditor &doc,PlayerController &player,Action action,int value,bool classic)
{
	const int order=doc.getCurrentOrderIndex();
	if (!classic) afterLast=false;
	SequenceResult result=SequenceResult::Moved;
	int index=order+int(afterLast);
	switch (action) {
	case SetOrder:
		if (value<0) return SequenceResult::Ignored;
		index=value;
		break;
	case PrevOrder: --index; break;
	case NextOrder: ++index; break;
	case FirstOrder: index=0; break;
	case LastOrder: index=doc.getNumOrders()-1; break;
	case IncRepeat: case DecRepeat:
		if (action==IncRepeat) doc.increaseRepeatPos();
		else doc.decreaseRepeatPos();
		estimate=-1;
		return SequenceResult::Repeat;
	case Longer: case Shorter: case SeqOrder: case CloneOrder:
	case InsertOrder: case InsertAdvance: case DuplicateOrder: case DeleteOrder: case IncBlock: case DecBlock: {
		if ((classic && player.isPlaying()) || order<0 || order>=doc.getNumOrders()) return SequenceResult::Ignored;
		OrderEditPause pause(player);
		result=SequenceResult::Edited;
		if (action==Longer || action==Shorter) {
			const auto length=doc.getNumOrders();
			if (action==Longer) doc.increaseSongLength();
			else doc.decreaseSongLength();
			if (length==doc.getNumOrders()) return SequenceResult::Ignored;
			if (index<doc.getNumOrders()) result=SequenceResult::Length;
		} else if (action==SeqOrder || action==CloneOrder) {
			if (!doc.seqCurrentOrderPosition(order,action==CloneOrder)) return SequenceResult::Ignored;
			++index;
		} else if (action==DeleteOrder) {
			if (afterLast || doc.getNumOrders()==1) return SequenceResult::Ignored;
			doc.deleteOrderPosition(order);
		} else if (action==InsertOrder || action==InsertAdvance || action==DuplicateOrder || (afterLast && action==IncBlock)) {
			// Standard Insert keeps both copies. MED INS and INS-down
			// select the new position and assign zero or the open block.
			if (!doc.insertNewOrderPosition(order)) return SequenceResult::Ignored;
			if (action!=DuplicateOrder)
				doc.getModule()->header.ord[index]=action==InsertAdvance ? doc.getCurrentPatternIndex() : 0;
		} else if (action==IncBlock) {
			if (!classic || doc.getOrderPosition(order)+1<doc.getModule()->header.patnum)
				doc.increaseOrderPosition(order);
		} else if (afterLast) {
			doc.decreaseSongLength();
			index=doc.getNumOrders();
		} else doc.decreaseOrderPosition(order);
		estimate=-1;
		break;
	}
	default: return SequenceResult::Unhandled;
	}
	afterLast=classic && index>=doc.getNumOrders();
	doc.setCurrentOrderIndex(std::max(0,std::min(index,int(doc.getNumOrders())-1)));
	return result;
}

// A SoundStudio cell may have several command pages. Always write to
// the last populated one that the grid shows. An empty XM cell starts
// in the effect column, leaving the volume column available.
static int effectOffset(const mp_ubyte *slot,unsigned effects)
{
	for (unsigned j=effects;j>0;--j)
		if (slot[j*2] || slot[j*2+1]) return j*2;
	return effects>1 ? 4 : 2;
}

static void displayEffect(const mp_ubyte *fx,bool classic,bool med,bool decimal,int &command,int &param)
{
	int e=fx[0], v=fx[1];
	mp_ubyte raw[2];
	// A break at row zero is the MED F00 command. Preserve that
	// spelling while the user is still typing its tempo operand.
	if (classic && med && e==13 && !v) { command=15; param=0; }
	else if (classic && med && MEDPatternEffect::encode(raw,e,v)) {
		command=raw[0];
		param=raw[1];
	} else if (e==XModule::MEDSynthJump) { command=classic?14:32; param=v; }
	else if (classic && e==MEDEffect::Dump) { command=0x10; param=v; }
	else if (classic && e==0x30 && v<=1) { command=15; param=0xf9-v; }
	else if (e==0x1c) { command=9; param=v; }
	else if (e==0x0c) { command=12; param=(v*64+127)/255; }
	else {
		PatternTools::convertEffectsToFT2(e,v);
		command=e;
		param=v;
	}
	if (decimal && command==12) param=(param/10)*16+param%10;
}

void MEDPageState::cell(char *out, const mp_ubyte *slot, unsigned effects, bool classic, bool med, bool decimal)
{
	char note[4]="---";
	if (slot[0] && slot[0]<PatternTools::getNoteOffNote())
		PatternTools::getNoteName(note,med && slot[0]>24 ? slot[0]-24 : slot[0]);
	else if (slot[0]) strcpy(note,"OFF");
	int command=0, param=0;
	if (effects) displayEffect(slot+effectOffset(slot,effects),classic,med,decimal,command,param);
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

	if (!slot[0] && number) note[1]='|';
	snprintf(out,10,"%.3s%c%c%02X%02X",note,number<32?' ':instrumentDigit(number>>5),
	         instrumentDigit(number),command&255,param&255);
}

bool MEDPageState::resizePattern(PatternEditor &edit,Action action)
{
	switch (action) {
	case Expand: return edit.expandPattern();
	case Shrink: return edit.shrinkPattern();
	case MoreRows: return edit.resizePattern(edit.getNumRows()+1);
	case FewerRows: return edit.resizePattern(edit.getNumRows()-1);
	default: return false;
	}
}

MEDPageState::CellEdit MEDPageState::editCell(PatternEditor &edit,Action action,int tracks,bool writable)
{
	if (action!=EraseNote && action!=EraseCell && action!=InsertCell && action!=DeleteCell)
		return CellEdit::Unhandled;
	const auto pos=edit.getCursor();
	auto *pattern=edit.getPattern();
	if (!writable || !pattern || pos.channel>=tracks ||
	    !MEDMappedCell::slotAt(*pattern,pos.channel,pos.row)) return CellEdit::Ignored;

	// Backspace shifts this track under the cursor (v4 hunk 6+$2ba6).
	if (action==InsertCell) edit.insertNote(pos.channel,pos.row);
	else if (action==DeleteCell) edit.deleteNote(pos.channel,pos.row);
	else {
		const bool written=edit.editPattern([&](TXMPattern &p) {
			return action==EraseCell ? MEDMappedCell::clearCell(p,pos.channel,pos.row) :
			                           MEDMappedCell::clearNote(p,pos.channel,pos.row,0);
		});
		return written ? CellEdit::Advance : CellEdit::Ignored;
	}
	return CellEdit::Stay;
}

// Standard grid columns use the regular tracker nibble editors. MUI omits
// the two volume digits and maps its displayed columns to these same IDs.
bool MEDPageState::writeStandardField(PatternEditor &edit,int inner,int digit)
{
	if (digit<0 || digit>(inner==5 ? 35 : 15)) return false;
	using E=PatternEditor;
	switch (inner) {
	case 1: case 2: return edit.writeInstrument(inner==1 ? E::NibbleTypeHigh : E::NibbleTypeLow,digit,true);
	case 3: case 4: return edit.writeFT2Volume(inner==3 ? E::NibbleTypeHigh : E::NibbleTypeLow,digit,true);
	case 5: return edit.writeEffectNumber(digit,true);
	case 6: case 7: return edit.writeEffectOperand(inner==6 ? E::NibbleTypeHigh : E::NibbleTypeLow,digit,true);
	default: return false;
	}
}

// A modified note and the programmed effect rectangle are one undo step.
bool MEDPageState::writeModifiedNote(PatternEditor &edit,int tracks,int note,int instrument,int alt)
{
	const auto pos=edit.getCursor();
	if (pos.channel<0 || pos.channel>=tracks || pos.row<0 || note<1 ||
	    note>=PatternTools::getNoteOffNote() || (alt!=10 && alt!=11)) return false;
	return edit.editPattern([&](TXMPattern &p) {
		auto *slot=MEDMappedCell::slotAt(p,pos.channel,pos.row);
		if (!slot) return false;
		slot[0]=note;
		slot[1]=instrument;
		program.apply(p,alt,pos.channel,pos.row,tracks);
		return true;
	});
}

bool MEDPageState::writeField(ModuleEditor &doc,Action action,int column,int tracks)
{
	if (action<FieldDigit0 || action>FieldAlt15) return false;
	const int field=MEDFields(doc.getNumInstruments()).offset(column);
	const bool alt=action>=FieldAlt0;
	const int digit=action-(alt ? FieldAlt0 : FieldDigit0);
	if (!field || (field!=MEDFields::Instrument && digit>15)) return false;
	auto &edit=*doc.getPatternEditor();
	const auto pos=edit.getCursor();
	if (pos.channel<0 || pos.channel>=tracks || pos.row<0) return false;
	return edit.editPattern([&](TXMPattern &p) {
		if (!p.patternData || pos.channel>=p.channum || pos.row>=p.rows) return false;
		auto *slot=p.patternData+pos.row*BlockEditor::stride(p)+pos.channel*BlockEditor::slotSize(p);
		if (field<=MEDFields::Instrument) {
			int index=digit;
			if (field==MEDFields::Prefix) index=digit*32+(slot[1]&31);
			else if (doc.getNumInstruments()>63 && digit<32) index+=slot[1]&224;
			if (index>255 || index>doc.getNumInstruments()) return false;
			slot[1]=index;
			return true;
		}
		if (!p.effnum) return false;
		const auto &h=doc.getModule()->header;
		const bool med=h.flags&XModule::MODULE_MEDTIMING;
		auto *fx=slot+effectOffset(slot,p.effnum);
		int cmd,arg;
		displayEffect(fx,true,med,h.med.decimalVolume,cmd,arg);
		int &byte=field<MEDFields::ParamHigh ? cmd : arg;
		byte=(field&1) ? (byte&15)+digit*16 : (byte&240)+digit;
		if (alt && field==MEDFields::CommandLow) cmd=0x10+digit;
		if (cmd==12) {
			if (h.med.decimalVolume) {
				if ((arg&15)>9 || arg>0x64) return false;
			} else if (arg>64) return false;
		}
		if (med) {
			// Keep dual sample/MIDI commands intact while editing their
			// digits. The player expands them for the current instrument.
			mp_ubyte note=slot[0], out[2]={};
			MEDPatternEffect::decode(&note,out,cmd,arg,h,true,false,arg);
			if (!out[0] && !out[1] && (cmd || arg) && !(cmd==15 && arg==255)) return false;
			slot[0]=note;
			fx[0]=out[0];
			fx[1]=out[1];
		} else {
			if (cmd==12 && h.med.decimalVolume) arg=(arg>>4)*10+(arg&15);
			PatternTools tools;
			tools.setPosition(&p,pos.channel,pos.row);
			const bool clear=!cmd && !arg;
			tools.encodeEffect(doc.getModule(),fx[0],cmd,arg,true);
			if (!clear && !cmd && !arg) return false;
			fx[0]=cmd;
			fx[1]=arg;
		}
		return true;
	});
}

// One pattern edit per key, including a hold across multiple tracks.
// Both backends advance the cursor once after a successful operation.
bool MEDPageState::writeEntry(ModuleEditor &doc,Action action,int tracks,const MEDChordEntry &chordKeys)
{
	auto &edit=*doc.getPatternEditor();
	const auto pos=edit.getCursor();
	const int instrument=doc.getCurrentInstrumentIndex()+1;
	if (pos.channel<0 || pos.channel>=tracks || (action==HoldChord && chordKeys.heldTracks().none())) return false;
	return edit.editPattern([&](TXMPattern &p) {
		if (action==HoldChord)
			return MEDMappedCell::holdChord(p,pos.row,instrument,tracks,chordKeys.heldTracks());
		if (action==HoldNote || action==EraseNoteInstrument)
			return MEDMappedCell::clearNote(p,pos.channel,pos.row,action==HoldNote ? instrument : 0);
		return action>=WriteKey0 && action<=WriteKey9 &&
		       program.apply(p,action-WriteKey0,pos.channel,pos.row,tracks);
	});
}

void MEDPageState::describeProgram(MEDEditView &v,bool med,bool decimal) const
{
	v.program=program.current();
	unsigned effects;
	const auto &key=program.key();
	if (v.alpha) std::strcpy(v.contents," A - V  ");
	else if (auto *slot=key.singleCell(effects)) {
		cell(v.contents,slot,effects,true,med,decimal);
		if (v.program>=10) std::memset(v.contents,'-',5);
	} else std::strcpy(v.contents,key.empty() ? "--- 00000" : "  Range  ");
}

bool MEDPageState::programCommand(PatternEditor &edit,Action action)
{
	if (!edit.getPattern()) return false;
	const auto &p=*edit.getPattern();
	const auto &pos=edit.getCursor();
	const int track=pos.channel,row=pos.row;
	if (action>=PickKey0 && action<=PickKey9) {
		program.select(action-PickKey0);
		action=PickNote;
	}
	switch (action) {
	case PrevProgram: case NextProgram: program.cycle(action==NextProgram?1:-1); break;
	case NumberProgram: program.cycle(0); break;
	case LeftProgram: case RightProgram: program.select(action==LeftProgram?10:11); break;
	case ClearProgram: program.clear(); break;
	case PickBuffer: program.pickBuffer(blockBuffer); break;
	case PickRange: {
		auto &s=edit.getSelection();
		if (s.isValid()) program.pick(p,s.start.channel,s.start.row,s.end.channel,s.end.row);
		break;
	}
	case PickNote: program.pick(p,track,row,track,row); break;
	default: return false;
	}
	return true;
}

InstrumentView MEDPageState::instrumentDetails(ModuleEditor *editor)
{
	static_assert(int(ModuleEditor::MAX_INSTEXT)==int(MEDInstrumentView::NameLength),"Instrument name field size");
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

MEDInstrumentFields::MEDInstrumentFields(MEDPageState &state,ModuleEditor &doc,PlayerController &player,Action key)
	:state(state),doc(doc),player(player),instrument(doc.getCurrentInstrumentIndex()),sample(doc.getCurrentSampleIndex())
{
	// As on the INSTR page, Shift-I clears the name immediately.
	if (key==ClearInstrumentName) clearName();
	doc.getInstrumentName(instrument,name,ModuleEditor::MAX_INSTEXT);
	view={instrument+1,name,MEDPageState::instrumentDetails(&doc)};
	layout=view.fieldLayout();
	auto set=[&](Action id,int value) {
		auto &s=numbers[MEDInstrumentView::fieldIndex(id)-1];
		std::snprintf(s,sizeof(s),"%d",value);
	};
	const auto &s=view.details;
	set(LoopStart,s.start);
	set(LoopLength,s.repeat);
	set(SamplePitch,s.pitch);
	set(SampleFine,s.fine);
	set(SampleHold,s.hold);
	set(SampleDecay,s.decay);
	set(SampleLevel,s.level);
}

void MEDInstrumentFields::clearName()
{
	if (doc.getCurrentInstrumentIndex()==instrument)
		state.execute(doc,player,ClearInstrumentName,0,false);
}

const char *MEDInstrumentFields::initial(int id) const
{
	return id==InstrumentName ? name : numbers[MEDInstrumentView::fieldIndex(id)-1];
}

const char *MEDInstrumentFields::apply(const MEDInstrumentView::Fields &fields)
{
	if (doc.getCurrentInstrumentIndex()!=instrument || doc.getCurrentSampleIndex()!=sample)
		return "Instrument or sample changed.";
	InstrumentView next;
	if (const char *error=view.validate(fields,next)) return error;
	const auto current=MEDPageState::instrumentDetails(&doc);
	if (current.length!=next.length || current.kind!=next.kind) return "Sample changed.";
	const auto &old=view.details;
	// A custom envelope can reject a gate edit. Commit the pair in one
	// operation before changing anything else in the instrument.
	if (next.hold!=old.hold || next.decay!=old.decay) {
		const MEDHoldDecay gate={mp_ubyte(next.hold),mp_ubyte(next.decay)};
		if (!doc.setMEDHoldDecay(instrument,*doc.getSampleEditor()->getSample(),gate))
			return "Hold and decay need a MED-compatible envelope.";
	}
	if (next.start!=old.start || next.repeat!=old.repeat) {
		state.execute(doc,player,LoopStart,next.start,false);
		state.execute(doc,player,LoopLength,next.repeat,false);
	}
	// The displayed finetune is coarser than XM's stored value.
	if (next.pitch!=old.pitch) state.execute(doc,player,SamplePitch,next.pitch,false);
	if (next.fine!=old.fine) state.execute(doc,player,SampleFine,next.fine,false);
	if (next.level!=old.level) state.execute(doc,player,SampleLevel,next.level,false);
	state.execute(doc,player,InstrumentName,0,false,fields[InstrumentName]);
	return nullptr;
}

namespace {
struct Command
{
	MEDPageState &state;
	ModuleEditor *editor;
	PlayerController *player;
	int input;
	bool entry;
	const char *text;
	bool approved;
	MEDPageState::Result result;

	bool confirm(const char *question) {
		if (!approved) result.question=question;
		return approved;
	}
	void message(const char *notice) { result.notice=notice; }

	// Hunk 16+$1ad4 reads the song flag. FF8/FF9 during playback
	// can change the audible filter independently of that saved flag.
	void filterCommand(Action action)
	{
		const auto &h=editor->getModule()->header;
		if (action==SampleFilter) {
			player->setAmigaFilter(!h.med.filterOn);
			editor->setChanged();
			return;
		}
		if (!entry || player->isPlaying()) return;
		auto &edit=*editor->getPatternEditor();
		const auto pos=edit.getCursor();
		edit.editPattern([&](TXMPattern &p) {
			auto *slot=MEDMappedCell::slotAt(p,pos.channel,pos.row);
			if (!slot || !p.effnum || unsigned(pos.channel)>=BlockEditor::trackCount(p,h.channum)) return false;
			// Write the displayed command page, preserving a separate volume.
			int offset=effectOffset(slot,p.effnum);
			if (offset==2 && p.effnum>1 && slot[2]==12) offset=4;
			MEDPatternEffect::decode(slot,slot+offset,15,h.med.filterOn ? 0xf9 : 0xf8,h,true,false,0);
			return true;
		});
	}

	void editInstrument(Action action)
	{
		const int index=editor->getCurrentInstrumentIndex();
		if (index<0 || index>=editor->getNumInstruments()) return;
		if (action==InstrumentName) {
			char original[ModuleEditor::MAX_INSTEXT+1]={};
			editor->getInstrumentName(index,original,ModuleEditor::MAX_INSTEXT);
			if (text && strcmp(text,original))
				editor->setInstrumentName(index,text,ModuleEditor::MAX_INSTEXT);
			return;
		}
		auto &s=*editor->getSampleEditor();
		if (!s.isEditableSample()) return;
		const auto current=MEDPageState::instrumentDetails(editor);
		int n=input;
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

	void blockCommand(Action action)
	{
		using BlockEditor::Clipboard;
		using BlockEditor::Structure;
		auto &edit=*editor->getPatternEditor();
		auto &m=*editor->getModule();
		const unsigned index=editor->getCurrentPatternIndex();
		if (index>=m.header.patnum) return;
		auto &p=m.phead[index];
		const unsigned width=BlockEditor::trackCount(p,m.header.channum);
		const unsigned channel=edit.getCursor().channel, row=edit.getCursor().row;
		if (action==FreeBuffer) { state.blockBuffer.clear(); return; }
		if (action==SetFactor) {
			if (input>=2 && input<=99) state.factor=input;
			return;
		}
		if (action>=Mark1 && action<=MarkRow) {
			static const unsigned steps[]={1,2,3,4,8,16,0};
			if (action==MarkRow) BlockEditor::highlight(m,index,row,p.rows);
			else BlockEditor::highlight(m,index,0,steps[action-Mark1]);
			editor->setChanged();
			return;
		}
		// Copy only reads the pattern, just like RANGE copy. All writes
		// below still require stopped transport.
		if (action==CopyTrack || action==CopyBlock) {
			const bool track=action==CopyTrack;
			if (!track || channel<width)
				state.blockBuffer.transfer(p,track?channel:0,track?1:width,Clipboard::Copy);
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
			state.firstTrack=0;
		} else if (action==InsertTrack || action==DeleteTrack) {
			if (!edit.editPattern([&](TXMPattern &pat) {
				return BlockEditor::shiftTrack(pat,channel,width,action==InsertTrack);
			})) return;
		} else if ((action>=CutTrack && action<=PasteBlock) || action==SwapTrack || action==SwapBlock) {
			bool track=action==SwapTrack || (action>=CutTrack && action<=PasteTrack);
			unsigned first=track?channel:0, count=track?1:width;
			if (track && first>=width) return;
			auto mode=action==CutTrack || action==CutBlock ? Clipboard::Cut :
			          action==SwapTrack || action==SwapBlock ? Clipboard::Swap : Clipboard::Paste;
			if (!edit.editPattern([&](TXMPattern &pat) { return state.blockBuffer.transfer(pat,first,count,mode); })) return;
		} else {
			BlockEditor::RowEdit op=BlockEditor::Resize;
			int n=state.factor;
			switch (action) {
			case Expand: op=BlockEditor::ExpandRows; break;
			case Shrink: op=BlockEditor::ShrinkRows; break;
			case GrowLine: op=BlockEditor::InsertRow; break;
			case RemoveLine: op=BlockEditor::RemoveRow; break;
			case SetBlockRows: n=input; break;
			case FewerLines: n=p.rows-1; break;
			case MoreLines: n=p.rows+1; break;
			case TenFewerLines: n=p.rows-10; break;
			case TenMoreLines: n=p.rows+10; break;
			default: return;
			}
			if ((op==BlockEditor::Resize && (n<1 || n>BlockEditor::MaxRows)) ||
			    (op==BlockEditor::InsertRow && p.rows>=BlockEditor::MaxRows) ||
			    (op==BlockEditor::RemoveRow && p.rows<=1)) {
				message("Use a length of 1 to 256 lines.");
				return;
			}
			if (!edit.editPattern([&](TXMPattern &pat) {
				return BlockEditor::changeRows(pat,op,row,n);
			})) return;
			m.clearHighlights(index);
		}
		editor->setChanged();
		state.estimate=-1;
	}

	void rangeCommand(Action action)
	{
		auto &edit=*editor->getPatternEditor();
		auto &module=*editor->getModule();
		auto &cursor=edit.getCursor();
		const int bank=state.firstTrack&~15;
		if (action<=RangeTrack15) {
			int track=bank+action-RangeTrack0;
			if (unsigned(track)<state.selectedTracks.size()) state.selectedTracks.flip(track);
			return;
		}
		switch (action) {
		case RangeSet: case RangeClearTracks:
			for (int i=0;i<16;++i) state.selectedTracks[bank+i]=action==RangeSet;
			return;
		case EchoDistance: state.echoDistance=MEDRangeView::echoValue(action,input); return;
		case EchoMinimum: state.echoMinimum=MEDRangeView::echoValue(action,input); return;
		case ChordMode: state.chord=!state.chord; return;
		case ChordReset: state.chordReset=!state.chordReset; return;
		case RangeCancel: edit.resetSelection(); return;
		default: break;
		}
		auto *p=edit.getPattern();
		if (!p || !p->patternData || !p->rows) return;
		const int tracks=BlockEditor::trackCount(*p,editor->getNumChannels());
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
			if (!state.blockBuffer.capture(*p,s.left,s.top,s.right-s.left+1,s.bottom-s.top+1)) return;
			if (action==RangeCopy) { edit.resetSelection(); return; }
		}
		if ((slide || action==RangeEcho) && !entry) return;
		if (paste && state.blockBuffer.empty()) return;
		bool changed=edit.editPattern([&](TXMPattern &pat) {
			if (paste) return state.blockBuffer.place(pat,cursor.channel,cursor.row,tracks,false,
				action==RangePasteSelected ? &state.selectedTracks : nullptr);
			if (action==RangeClear || action==RangeCut) return MEDRange::clear(pat,s);
			if (action>=RangeSpread2 && action<=RangeSpread4)
				return MEDRange::spread(pat,s,tracks,2+action-RangeSpread2);
			if (slide) return MEDRange::slide(module,pat,cursor.channel,cursor.row,
				editor->getCurrentInstrumentIndex()+1,MEDRange::Slide(action-RangeSlide1));
			if (action==RangeEcho) return MEDRange::echo(module,pat,s,state.echoDistance,state.echoMinimum);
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
		if (action<=AffectRange) { state.trans.scope=action-AffectSong; return; }
		if (action<=AffectCurrent) { state.trans.current=action==AffectCurrent; return; }
		if (action==CancelNotePick) { state.trans.picking=0; return; }
		if (action==SourceNote || action==TargetNote) {
			int index=action==SourceNote ? 1 : 2;
			state.trans.picking=state.trans.picking==index ? 0 : index;
			return;
		}
		// In the modal standard editor the main instrument list is unavailable.
		if (action>=PrevSourceInstrument && action<=NextTargetInstrument) {
			int &id=state.trans.instrument[action>=PrevTargetInstrument];
			const int step=action==PrevSourceInstrument || action==PrevTargetInstrument ? -1 : 1;
			const int count=doc.getNumInstruments();
			if (count) id=std::max(1,std::min(count,(id?id:current)+step));
			return;
		}
		if (action==SourceInstrument || action==TargetInstrument) {
			state.trans.instrument[action==TargetInstrument]=current;
			return;
		}
		if (action>=PlayTransposeDown && action<=PlayTransposeUp) {
			auto &amount=module.header.med.playTranspose;
			int n=action==SetPlayTranspose ? input : amount+(action==PlayTransposeUp?1:-1);
			n=std::max(-MEDTransposeView::MaxShift,std::min(int(MEDTransposeView::MaxShift),n));
			if (amount!=n) { amount=n; doc.setChanged(); }
			return;
		}
		if (action==SetAnnotation) {
			if (!text || !strcmp(module.message ? module.message : "",text)) return;
			if (module.message && strlen(module.message)>MEDTransposeView::AnnotationLength &&
			    !confirm("Replace the entire song message?")) return;
			const unsigned size=strlen(text)+1;
			if (module.messageBytesAlloc<size) module.allocateSongMessage(size);
			if (!module.message) { message("Cannot allocate the song message."); return; }
			memcpy(module.message,text,size);
			doc.setChanged();
			return;
		}

		MEDTranspose op;
		if (state.trans.current) op.instrument=current;
		if (action>=TransposeUp && action<=OctaveDown) {
			static const int shifts[]={1,-1,12,-12};
			op.amount=shifts[action-TransposeUp];
		} else if (action==ReplaceNote || action==SwapNotes) {
			op.operation=action==SwapNotes ? MEDTranspose::ExchangePitch : MEDTranspose::ReplacePitch;
			op.from=state.trans.note[0];
			op.to=state.trans.note[1];
			if (!op.from || !op.to) { message("Click each note field and play a note."); return; }
		} else {
			op.operation=action==DeleteInstrumentNotes ? MEDTranspose::DeleteID :
				action==SwapInstruments ? MEDTranspose::ExchangeID : MEDTranspose::ReplaceID;
			op.from=state.trans.instrument[0];
			op.to=state.trans.instrument[1];
			if (!op.from || (!op.to && op.operation!=MEDTranspose::DeleteID)) {
				message("Select an instrument and click its number field."); return;
			}
		}

		Action scope=Action(AffectSong+state.trans.scope);
		if (scope==AffectSong) {
			if (!confirm("Change the entire song?\nThis clears pattern undo.")) return;
			if (doc.transformSong(op)) edit.reset();
			return;
		}
		if (scope==AffectTrack) op.firstTrack=op.lastTrack=edit.getCursor().channel;
		if (scope==AffectTracks) op.selected=&state.selectedTracks;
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

	void widthCommand(Action action) {
		auto &doc=*editor;
		auto &edit=*doc.getPatternEditor();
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
		state.firstTrack=0;
		doc.setChanged();
		state.estimate=-1;
	}
};
}

MEDBlockMenu MEDPageState::blockMenu(ModuleEditor &doc,bool range,bool chordEnabled) const
{
	auto &edit=*doc.getPatternEditor();
	const auto *p=edit.getPattern();
	if (!p) return {};
	MEDBlockMenu menu(doc.getCurrentPatternIndex(),p->rows,BlockEditor::trackCount(*p,doc.getNumChannels()),factor);
	menu.rangeMode=range;
	if (range) menu.range=rangeView(edit,edit.getCursor().channel,chordEnabled);
	return menu;
}

MEDPageState::Result MEDPageState::applyBlockMenu(ModuleEditor &doc,PlayerController &player,
                                                  const MEDBlockMenu &menu,bool approved,bool entry)
{
	const Action a=menu.action;
	const auto *p=doc.getPatternEditor()->getPattern();
	if (!p || menu.block!=doc.getCurrentPatternIndex() || menu.rows!=p->rows ||
	    menu.tracks!=int(BlockEditor::trackCount(*p,doc.getNumChannels())))
		return {nullptr,"The current block changed."};
	if (menu.rangeMode) {
		const auto &range=menu.range;
		if (a>=RangeCut && a<=RangeEcho && player.isPlaying())
			return {nullptr,"Stop playback before editing."};
		if ((a==RangeEcho || (a>=RangeSlide1 && a<=RangeSlideVolume)) && !entry)
			return {nullptr,"Enable editing first."};
		if ((a==RangePaste || a==RangePasteSelected) && blockBuffer.empty())
			return {nullptr,"The block buffer is empty."};
		if ((a==RangeCopy || a==RangeCut || (a>=RangeClear && a<=RangeSpread4) || a==RangeEcho) &&
		    !doc.getPatternEditor()->getSelection().isValid())
			return {nullptr,"Select a track, block or rectangle."};
		for (int i=0;i<16;++i) selectedTracks[range.bank+i]=(range.selected&(1u<<i))!=0;
		echoDistance=range.distance;
		echoMinimum=range.minimum;
		chord=range.chord;
		chordReset=range.reset;
		if (a==SetRangeOptions) return {};
		return execute(doc,player,a,0,entry);
	}
	if (a>=Width4 && a<=Width16 && 4*(1+a-Width4)>p->channum)
		return {nullptr,"Block width exceeds available tracks."};
	if (player.isPlaying() && !(a==CopyTrack || a==CopyBlock || a==FreeBuffer ||
	    a==SetFactor || (a>=Mark1 && a<=ClearMarks))) return {nullptr,"Stop playback before editing."};
	const auto count=doc.getModule()->header.patnum;
	if (a==SplitBlock && !doc.getPatternEditor()->getCursor().row) return {nullptr,"Split after the first row."};
	if ((a==RemoveLast || a==JoinBlock) && menu.block+1>=count) return {nullptr,"No following block."};
	if (a==DeleteBlock && count<2) return {nullptr,"Keep at least one block."};
	if ((a==PasteTrack || a==PasteBlock || a==SwapTrack || a==SwapBlock) && blockBuffer.empty())
		return {nullptr,"The block buffer is empty."};
	if (a==Expand || a==Shrink) factor=menu.value;
	return execute(doc,player,a,menu.value,false,nullptr,approved);
}

bool MEDPageState::handles(Action a,bool classic,bool shortcuts)
{
	return a==ResetMidiEffects || a==SampleFilter || a==WriteFilter || (a>=RangeTrack0 && a<=ChordReset) || a==ToggleChord ||
		(a>=AffectSong && a<=CancelNotePick) || (a>=VolumeTrack0 && a<=MasterUp10) ||
		a==ClearInstrumentName || (a>=InstrumentName && a<=LevelUp) || (a>=SwapTrack && a<=JoinBlock) ||
		(a>=Width4 && a<=Width16) || ((classic || shortcuts) && a>=CutTrack && a<=PasteBlock) ||
		(classic && (a==Expand || a==Shrink));
}

MEDPageState::Result MEDPageState::execute(ModuleEditor &doc,PlayerController &player,Action a,
                                          int value,bool entry,const char *text,bool approved)
{
	if (a==ResetMidiEffects) {
		if (auto *stream=player.midiStream()) stream->requestEffectReset();
		return {};
	}
	if (a==ClearInstrumentName) {
		trans.picking=0;
		a=InstrumentName;
		text="";
	}
	Command cmd={*this,&doc,&player,value,entry,text,approved,{}};
	if (a==ToggleChord) a=ChordMode;
	if (a==SampleFilter || a==WriteFilter) cmd.filterCommand(a);
	else if (a>=RangeTrack0 && a<=ChordReset) cmd.rangeCommand(a);
	else if (a>=AffectSong && a<=CancelNotePick) cmd.transposeCommand(a);
	else if (a>=VolumeTrack0 && a<=MasterUp10) changeVolume(doc,player,firstTrack&~15,a,value);
	else if (a>=InstrumentName && a<=LevelUp) cmd.editInstrument(a);
	else if (a>=Width4 && a<=Width16) cmd.widthCommand(a);
	else if (handles(a)) cmd.blockCommand(a);
	return cmd.result;
}

bool MEDPageState::bindScore(ModuleEditor &doc)
{
	if (scoreOwner==&doc) return false;
	resetScore(doc.getModule()->header.med.notation);
	scoreOwner=&doc;
	return true;
}

MEDScoreEditor::MEDScoreEditor(MEDPageState &s,ModuleEditor &d,bool small,bool entry)
	:state(s),doc(d),compact(small),editing(entry)
{
	state.bindScore(doc);
	refresh();
}

void MEDScoreEditor::refresh()
{
	auto &edit=*doc.getPatternEditor();
	const auto &pattern=*edit.getPattern();
	tracks=BlockEditor::trackCount(pattern,doc.getNumChannels());
	row=edit.getCursor().row;
	MEDScore::read(bar,settings(),pattern,row,tracks,*doc.getModule());
}

void MEDScoreEditor::update(TrackerUIUpdates &ui,const char *error) const
{
	MEDScore::update(ui,settings(),bar,doc.getCurrentInstrumentIndex()+1,row,true,true);
	ui.select(ScoreEdit,editing);
	char position[20];
	std::snprintf(position,sizeof(position),"Row %03d",row);
	ui.setLabel(ScorePosition,position);
	const int track=settings().notation.selected(settings().preset);
	ui.setLabel(ScoreStatus,error ? error : !editing ? "Click the staff to move the cursor." :
	            track<0 ? "Select a track before editing." : track>=tracks ? "Selected track does not exist." :
	            "Shift-click to combine lengths.");
}

const char *MEDScoreEditor::command(Action a,int value)
{
	if (a==ScoreEdit) editing=!editing;
	else if (a==ScoreBack || a==ScoreForward) {
		auto &edit=*doc.getPatternEditor();
		const int step=window().columns();
		const int next=(row/step+(a==ScoreBack ? -1 : 1))*step;
		if (next>=0 && next<edit.getNumRows()) edit.getCursor().row=next;
	} else if (a>=StaffClick && a<=ScoreLast) {
		if (a==StaffClick && value<0) return nullptr;
		if (auto *error=state.scoreCommand(doc,a,value,bar,tracks,false,editing)) return error;
	}
	refresh();
	return nullptr;
}

const char *MEDScoreEditor::fields(const char *transpose,const char *first,const char *end)
{
	const char *text[]={transpose,first,end};
	int values[3]={};
	for (int i=0;i<3;++i) {
		const char *s=text[i];
		const bool negative=i==0 && *s=='-';
		if (negative) ++s;
		if (!*s) return "Enter a number.";
		for (;*s;++s) {
			if (*s<'0' || *s>'9' || values[i]>99) return "Invalid score value.";
			values[i]=10*values[i]+*s-'0';
		}
		if (negative) values[i]=-values[i];
	}
	if (values[0]<-24 || values[0]>24) return "Transpose range is -24 to 24.";
	if (values[1]>255 || values[2]>255) return "Block range is 0 to 255.";
	const auto &s=settings();
	const int before[]={s.notation.transpose(doc.getCurrentInstrumentIndex()+1),s.print.first,s.print.last};
	for (int i=0;i<3;++i) if (values[i]!=before[i]) {
		if (auto *error=command(Action(ScoreTranspose+i),values[i])) return error;
	}
	return nullptr;
}

void MEDPageState::resetScore(const MEDNotation &n)
{
	score={};
	score.notation=n;
	if (!score.notation.initialized) score.notation.reset();
	score.duration=2;
	// Hunk 9+$de8. Default to file output even on machines with a printer.
	score.print={true,true,false,true,true,true,0,0};
}

const char *MEDPageState::scoreCommand(ModuleEditor &editor,Action action,int value,
                                       const MEDScore::Bar &bar,int tracks,bool playing,bool entry)
{
	auto &m=*editor.getModule();
	auto &n=score.notation;
	int instrument=editor.getCurrentInstrumentIndex()+1;
	if (action==StaffClick) {
		auto &edit=*editor.getPatternEditor();
		const int x=value&1023,y=value>>10;
		int column=MEDScore::column(n.rows(),x);
		if (column<0 || column>=bar.count || playing) return nullptr;
		const int row=bar.first+column;
		int ch=n.selected(score.preset);
		if (!entry) {
			edit.getCursor().row=row;
			return nullptr;
		}
		if (ch<0 || ch>=tracks) {
			return ch<0 ? "No track selected." : "Selected track does not exist.";
		}
		const int note=MEDScore::pitch(y)-n.transpose(instrument);
		const int key=score.rest ? int(XModule::NOTE_CUT) : note+MEDScore::base(m.header);
		if (score.tool!=MEDScore::Delete && !score.rest &&
		    (!MEDScore::pitch(y) || note<1 || note>63 || key>=XModule::NOTE_OFF ||
		     instrument<1 || instrument>m.header.insnum)) return nullptr;
		if (edit.editPattern([&](TXMPattern &p) {
			return MEDScore::write(p,row,ch,key,instrument,score.duration,score.tool);
		})) {
			edit.getCursor().channel=ch;
			edit.getCursor().row=std::min(int(edit.getNumRows())-1,row+(score.tool==MEDScore::Delete?0:score.duration));
			editor.setChanged();
		}
		return nullptr;
	}
	if (action>=ScoreValue && action<=ScoreValueLast) {
		int index=action-ScoreValue;
		score.rest=index>=5;
		int length=16>>(index%5);
		score.duration=value ? score.duration^length : length;
		if (!score.duration) score.duration=length;
		if (score.tool==MEDScore::Delete) score.tool=MEDScore::Replace;
		return nullptr;
	}
	if (action>=ScorePreset && action<=ScorePresetLast) {
		score.preset=action-ScorePreset;
		return nullptr;
	}
	if (action>=ScoreShow && action<=ScoreLast) {
		int ch=(action-ScoreShow)%16;
		if (action>=ScoreSelect) {
			n.select(score.preset,ch);
			if (ch<tracks) {
				editor.getPatternEditor()->getCursor().channel=ch;
			}
		} else {
			auto state=action>=ScoreGhost ? MEDNotation::Ghost : MEDNotation::Shown;
			n.setVisibility(score.preset,ch,n.visibility(score.preset,ch)==state ? MEDNotation::Hidden : state);
		}
	} else switch (action) {
	// Hunk 36+$2272 and +$2282 turn off the other block format.
	// These are session settings. Printing must never dirty the module.
	case ScoreNotesOut: score.print.notes=!score.print.notes; score.print.text=false; return nullptr;
	case ScoreTextOut: score.print.text=!score.print.text; score.print.notes=false; return nullptr;
	case ScoreHeader: score.print.header=!score.print.header; return nullptr;
	case ScoreFeed: score.print.feed=!score.print.feed; return nullptr;
	case ScoreAll: score.print.all=!score.print.all; return nullptr;
	case ScoreFirst: score.print.first=value; return nullptr;
	case ScoreEnd: score.print.last=value; return nullptr;
	case ScoreToFile:
#if defined(AMIGA_ARCH) || defined(MILKY_AMIGA_PPC)
		score.print.toFile=!score.print.toFile;
		return nullptr;
#else
		return "Print the exported file from your browser or text editor.";
#endif
	case ScoreInsert: score.tool=score.tool==MEDScore::Insert?MEDScore::Replace:MEDScore::Insert; return nullptr;
	case ScoreDelete: score.tool=score.tool==MEDScore::Delete?MEDScore::Replace:MEDScore::Delete; return nullptr;
	case ScoreNumbers: score.numbers=!score.numbers; return nullptr;
	case ScoreClear: n.clear(score.preset); break;
	case ScoreSave: n.save=!n.save; break;
	case ScoreHide: n.setInstrument(instrument,n.transpose(instrument),!n.hidden(instrument)); break;
	case ScoreTranspose: n.setInstrument(instrument,value,n.hidden(instrument)); break;
	case Sharps: case Flats: n.setFlag(MEDNotation::Flats,action==Flats); break;
	case ThreeFour: case FourFour: n.setFlag(MEDNotation::ThreeFour,action==ThreeFour); break;
	case FewerSigns: case MoreSigns: n.setSignature(n.signature()+(action==MoreSigns?1:-1)); break;
	default: return nullptr;
	}
	m.header.med.notation=n;
	if (n.save || action==ScoreSave) editor.setChanged();
	return nullptr;
}

MEDPageState::Result MEDPageState::librarySave(ModuleEditor &doc,MEDPaths::Directory *dir,Action action,bool approved)
{
	if (!dir) return {nullptr,"Add a directory first."};
	const bool all=action==ListSaveAll;
	const int index=doc.getCurrentInstrumentIndex();
	const int count=doc.getNumInstruments();
	if (!all && (index<0 || index>=count)) return {};
	if (all && !approved) return {"Save all as XI? Skip existing.",nullptr};
	bool skipped=false, saved=false;
	for (int i=all?0:index;i<(all?count:index+1);++i) {
		char name[ModuleEditor::MAX_INSTEXT+1]={};
		doc.getInstrumentName(i,name,ModuleEditor::MAX_INSTEXT);
		std::string base=name;
		base.erase(0,base.find_last_of(":/")+1);
		if (action==ListAddName) {
			if (!MEDPaths::validName(base)) return {nullptr,"Set an instrument name first."};
			// v4 hunk 26+$998 gives the MIDI route priority over a loop.
			const auto route=i<63 ? doc.getModule()->header.med.midi[i] : MidiRoute{};
			char suffix[32]={};
			if (route.channel) {
				snprintf(suffix,sizeof(suffix),"::M%u/%u",unsigned(route.channel),unsigned(route.preset));
			} else {
				const auto details=instrumentDetails(&doc);
				if (details.repeat && details.repeat<=131071 && details.start<=131071)
					snprintf(suffix,sizeof(suffix),"::%u/%u",details.start,details.repeat);
			}
			if (!dir->add(base+suffix)) return {nullptr,"Name already in list or invalid."};
			return {};
		}
		int slot=0;
		while (slot<doc.getNumSamples(i) && !doc.getSampleInfo(i,slot)->samplen) ++slot;
		if (slot==doc.getNumSamples(i)) continue;
		if (!MEDPaths::validName(base)) base="Instrument";
		if (base.size()>3 && !strcasecmp(base.c_str()+base.size()-3,".xi")) base.resize(base.size()-3);
		char prefix[12]={};
		if (all || base=="Instrument") snprintf(prefix,sizeof(prefix),"%03d-",i+1);
		const std::string entry=prefix+base.substr(0,23)+".xi";
		const std::string path=dir->file(entry);
		if (path.empty()) { skipped=true; continue; }
		if (XMFile::exists(PPSystemString(path.c_str()))) {
			if (all) { skipped=true; continue; }
			if (!approved) return {"Replace the existing XI instrument?",nullptr};
		}
		if (!doc.saveInstrument(PPSystemString(path.c_str()),i)) { skipped=true; break; }
		dir->add(entry);
		saved=true;
	}
	if (skipped) return {nullptr,"Some files were skipped."};
	if (!saved) return {nullptr,"No sample data to export."};
	return {};
}

const char *MEDPageState::libraryLoad(ModuleEditor &doc,Action action,const char *name,
                                      const char *entry,bool addPaths)
{
	const int i=doc.getCurrentInstrumentIndex(),s=doc.getCurrentSampleIndex();
	if (i<0 || i>=doc.getNumInstruments()) return "Select an instrument first.";
	// Hunk 13+$18c returns before file I/O for a MIDI instrument. Keep
	// any PCM or live synth in this slot for hybrid playback.
	if (!entry || !*entry) return "Select a library entry first.";
	if (MEDPaths::isMidi(entry)) {
		unsigned channel,preset;
		if (i>=63) return "Select an instrument between 1 and 63 for MIDI.";
		if (!MEDPaths::midi(entry,channel,preset)) return "Invalid MIDI channel or preset in MED_paths.";
		auto route=doc.getModule()->header.med.midi[i];
		route.channel=channel;
		route.preset=preset;
		if (!doc.setMidiRoute(i,route)) return "Could not set the MIDI route.";
		doc.setInstrumentName(i,MEDPaths::leaf(entry).substr(0,ModuleEditor::MAX_INSTEXT).c_str(),
		                      ModuleEditor::MAX_INSTEXT);
		return nullptr;
	}
	PPSystemString path(name);
	if (action==LoadInstrument) {
		if (!doc.loadInstrument(path,i)) return "Could not load the XI instrument.";
		doc.setCurrentSampleIndex(0);
	} else {
		if (s<0 || s>=doc.getNumSamples(i)) return "Select a sample first.";
		// Indexed directories also contain songs and unrelated files.
		if (!SampleLoaderGeneric(path,*doc.getModule(),false).identifySample())
			return "Unrecognised sample. Use FILES to import raw data.";
		int channels=doc.getNumSampleChannels(path);
		if (channels<1 || !doc.loadSample(path,i,s,channels>1 ? -1 : 0)) return "Could not load this sample.";
	}
	if (addPaths && strlen(name)<=ModuleEditor::MAX_INSTEXT)
		doc.setInstrumentName(i,name,MP_MAXTEXT);
	else if (action==LoadSample)
		doc.setInstrumentName(i,MEDPaths::leaf(entry).substr(0,ModuleEditor::MAX_INSTEXT).c_str(),ModuleEditor::MAX_INSTEXT);
	doc.reloadSample(i,doc.getCurrentSampleIndex());
	if (action==LoadSample) {
		auto &loaded=*doc.getSampleEditor();
		unsigned start,length;
		if (loaded.isEditableSample() && MEDPaths::loop(entry,loaded.getSample()->samplen,start,length)) {
			loaded.setRepeatStart(start);
			loaded.setRepeatLength(length);
			loaded.setLoopType(1);
		}
	}
	return nullptr;
}

void MEDPageState::auditionRow(ModuleEditor &doc,PlayerController &player,int tracks,const bool *muted)
{
	auto &edit=*doc.getPatternEditor();
	const auto *pattern=edit.getPattern();
	const int row=edit.getCursor().row;
	if (!pattern || !pattern->patternData || row<0 || row>=pattern->rows || player.isPlaying()) return;
	const auto *slot=pattern->patternData+row*BlockEditor::stride(*pattern);
	for (int c=0;c<tracks && c<pattern->channum;++c,slot+=BlockEditor::slotSize(*pattern)) {
		if (!muted[c] && slot[0] && slot[0]<PatternTools::getNoteOffNote())
			player.playNote(c,slot[0],slot[1] ? slot[1] : doc.getCurrentInstrumentIndex()+1);
	}
}
