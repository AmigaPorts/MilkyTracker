#include "MEDPlayLayout.h"
#include "MEDEditView.h"
#include "MEDScoreSymbols.h"
#include "ClassicGlyphs.h"
#include "TrackerUI.h"
#include "MEDWelcome.h"
#include "MEDPalette.h"
#include <cstdio>
#include <climits>
#include <cstring>

namespace MEDWelcome {
#include "ClassicLogo.inc"

unsigned pixel(int x,int y)
{
	return (logo[y][x/4]>>(6-2*(x%4)))&3;
}
}

void buildMEDWelcomeLayout(TrackerUI &ui)
{
	using namespace TrackerActions;
	using U=TrackerUI;
	ui.create({U::Panel,WelcomePanel,8,17,452,47,"",U::InsetFrame});
	ui.create({U::Label,WelcomeTitle,138,20,192,9,"MilkyTracker",0});
	ui.create({U::Label,None,154,32,160,9,"The MilkyTracker team",0});
	ui.create({U::Button,PlayPage,12,44,444,17,"CLICK TO CONTINUE",0});
	ui.endPanel();
}

using namespace TrackerActions;

static const char *const songFormats[]={"MED","XM","TMM","MOD"};
static const Action fileCommands[]={Open,Save,LoadInstrument,SaveInstrument,LoadSample,SaveSample};

bool MEDFileView::operation(Action a)
{
	for (auto command:fileCommands) if (a==command) return true;
	return false;
}

bool MEDFileView::choose(Action a)
{
	if (operation(a)) command=a;
	else if (a>=FormatMED && a<=FormatMOD) format=a;
	else if (a==SampleWAV || a==SampleIFF) sample=a;
	else return false;
	return true;
}

bool MEDFileView::saving() const
{
	return command==Save || command==SaveInstrument || command==SaveSample;
}

const char *MEDFileView::extension() const
{
	if (command==SaveInstrument) return ".xi";
	if (command==SaveSample) return sample==SampleIFF ? ".iff" : ".wav";
	static const char *const song[]={".med",".xm",".tmm",".mod"};
	return song[format-FormatMED];
}

void MEDFileView::update(TrackerUIUpdates &ui) const
{
	const bool picking=command==LoadMessage || command==SaveMessage;
	for (auto a:fileCommands) {
		if (picking && (a==LoadSample || a==SaveSample)) continue;
		ui.select(a,command==a);
		ui.setEnabled(a,!picking);
	}
	ui.setEnabled(FileInfo,!picking);
	for (int i=FormatMED;i<=FormatMOD;++i) ui.setEnabled(i,!picking);
	if (picking) {
		ui.setEnabled(LoadMessage,command==LoadMessage);
		ui.setEnabled(SaveMessage,command==SaveMessage);
		return;
	}
	updateFormats(ui);
}

void MEDFileView::updateFormats(TrackerUIUpdates &ui) const
{
	for (int i=FormatMED;i<=FormatMOD;++i) ui.select(i,format==i);
	ui.select(SampleWAV,sample==SampleWAV);
	ui.select(SampleIFF,sample==SampleIFF);
}

void MEDFileDialog::build(TrackerUI &ui)
{
	using U=TrackerUI;
	int y=19;
	auto row=[&]() { ui.create({U::Panel,None,8,y,292,16,"",0}); };
	auto end=[&]() { ui.endPanel(); y+=18; };
	auto key=[&](Action a,int x,int w,const char *label) {
		ui.create({U::Button,a,x,y,w,16,label,0});
	};
	auto pair=[&](Action load,const char *open,Action save,const char *write) {
		row();
		key(load,8,145,open);
		key(save,154,146,write);
		end();
	};
	row();
	for (int i=FormatMED;i<=FormatMOD;++i)
		key(Action(i),8+54*(i-FormatMED),53,songFormats[i-FormatMED]);
	key(FileInfo,224,76,"MED info");
	end();
	pair(Open,"Load song",Save,"Save song");
	pair(LoadInstrument,"Load instrument",SaveInstrument,"Save XI");
	pair(LoadSample,"Load sample",SaveSample,"Save sample");
	row();
	key(SampleWAV,8,72,"WAV");
	key(SampleIFF,81,72,"IFF");
#ifdef SYNTH
	key(MessageEditor,154,72,"Message");
	key(SampleTools,227,73,"SMPED");
#else
	key(SampleTools,154,146,"SMPED");
#endif
	end();
}

void MEDFileDialog::refresh(TrackerUIUpdates &ui,const ClassicOptions &options) const
{
	updateFormats(ui);
	ui.select(FileInfo,options.includeInfo);
}

Action MEDFileDialog::handle(Action key,ClassicOptions &options)
{
	if (key==MessageEditor || key==SampleTools) return key;
	if (key==FileInfo) options.toggle(key);
	else if (choose(key) && operation(key)) return AcceptFile;
	return None;
}

void MEDMiscView::begin(const unsigned short *rgb,bool hasPalette)
{
	armed=None;
	embedded=attached=hasPalette;
	if (rgb!=colors) std::memcpy(colors,rgb,sizeof(colors));
	std::memcpy(original,colors,sizeof(original));
}

bool MEDMiscView::change(Action action,int value)
{
	if (action>=Color0 && action<=Color7) {
		selected=action-Color0;
		return false;
	}
	if (action==UndoColors || action==ResetColors)
		std::memcpy(colors,action==UndoColors ? original : MEDPalette::defaults,sizeof(colors));
	else if (action>=RedLevel && action<=BlueLevel && value>=0 && value<=15)
		MEDPalette::setComponent(colors[selected],action-RedLevel,value);
	else return false;
	attached=action!=UndoColors || embedded;
	return true;
}

// Standard layout counterpart of v4 MISC (11+$1994..1a84). Each visit
// has one eight-pen snapshot. INFO controls the MED expansion on export.
void MEDMiscDialog::build(TrackerUI &ui) const
{
	using U=TrackerUI;
	int y=19;
	auto row=[&]() { ui.create({U::Panel,None,8,y,292,16,"",0}); };
	auto end=[&]() { ui.endPanel(); y+=18; };
	auto key=[&](int id,int x,int w,const char *label) { ui.create({U::Button,id,x,y,w,16,label,0}); };
	row();
	ui.create({U::Label,PaletteStatus,8,y,292,16,"",0});
	end();
	row();
	for (int i=0;i<8;++i) key(Color0+i,8+36*i,35,"");
	end();
	static const char *const names[]={"Red","Green","Blue"};
	static const U::Range level={0,15,0};
	for (int i=0;i<3;++i) {
		row();
		ui.create({U::Label,None,8,y,47,16,names[i],0});
		ui.create({U::Slider,RedLevel+i,56,y,224,16,names[i],0,&level});
		ui.create({U::Label,Component0+i,287,y,13,16,"0",0});
		end();
	}
	row();
	key(ResetColors,8,145,"Reset colors");
	key(UndoColors,154,146,"Undo colors");
	end();
	row();
	key(FileInfo,8,80,"Info");
	key(AddPaths,89,102,"Add paths");
	key(RemovePaths,192,108,"Strip paths");
	end();
	row();
	key(PTKeys,8,62,"PTKEY");
	key(NoteB,71,46,"H>B");
	key(Optimize,118,81,"Optimize");
	key(SaveClassicPrefs,200,100,"Save prefs");
	end();
	row();
	key(MouseCursor,8,72,"MOUSE2");
	// Standard MUI already fits fewer than eight tracks in either resolution.
	if (target==NativeScreen) {
		key(DepthTwo,81,53,"DEP2");
		key(WorkbenchOpen,135,80,"WB Open");
		key(WorkbenchClose,216,84,"WB Close");
	} else key(EightColumns,81,219,"NO16 (max 8 tracks)");
	end();
	row();
	key(ArmAll,8,82,"Clear all");
	key(ArmSong,91,82,"Song only");
	key(ArmQuit,174,49,"Quit");
	key(ConfirmMisc,224,76,"Confirm");
	end();
}

void MEDMiscDialog::update(TrackerUIUpdates &ui,const ClassicOptions &options) const
{
	static const char *const roles[]={"Background","Text","Shadow","Face","Record","Accent","Highlight","Light"};
	char status[40];
	std::snprintf(status,sizeof(status),"%d %s #%03X  %s",selected,roles[selected],unsigned(colors[selected]),
	              !options.includeInfo ? "Info off" : attached ? "Song" : "Theme");
	const char *prompt=armed==ArmAll ? "Clear song and instruments?" :
	                   armed==ArmSong ? "Clear song, keep sounds?" :
	                   armed==ArmQuit ? "Quit MilkyTracker?" : status;
	ui.setLabel(PaletteStatus,prompt);
	updateChoices(ui);
	ui.setEnabled(ConfirmMisc,armed!=None);
	updateColors(ui);
	ui.select(FileInfo,options.includeInfo);
	ui.select(AddPaths,options.addPaths);
	ui.select(RemovePaths,options.removePaths);
	ui.select(PTKeys,options.ptKeys);
	ui.select(NoteB,options.noteB);
	ui.select(MouseCursor,options.mouseCursor);
	if (target==NativeScreen) ui.select(DepthTwo,options.depthTwo);
	else ui.select(EightColumns,options.eightColumns);
}

Action MEDMiscDialog::handle(Action action,int value,ClassicOptions &options)
{
	// Hunk 16+$2742..2844. Only Confirm may return a destructive command.
	if (action>=ArmAll && action<=ConfirmMisc) return miscCommand(armed,action);
	if (action==SaveClassicPrefs || action==Optimize) return action;
	if (action==WorkbenchOpen || action==WorkbenchClose) return target==NativeScreen ? action : None;
	if (action==(target==NativeScreen ? EightColumns : DepthTwo)) return None;
	if (options.toggle(action)) return None;
	return change(action,value) ? PaletteChanged : None;
}

void MEDMiscView::updateColors(TrackerUIUpdates &ui) const
{
	for (int i=0;i<8;++i) ui.setSwatch(Color0+i,colors[i]);
	for (int i=0;i<3;++i) {
		int level=(colors[selected]>>(8-4*i))&15;
		const char digit[]={"0123456789ABCDEF"[level],0};
		ui.setLabel(Component0+i,digit);
		ui.setValue(RedLevel+i,level,15);
	}
}

void MEDMiscView::updateChoices(TrackerUIUpdates &ui) const
{
	for (int id=ArmAll;id<=ArmQuit;++id) ui.select(id,armed==id);
}

void MEDMiscView::updateOptions(TrackerUIUpdates &ui,const ClassicOptions &v,const ClassicOptions *old)
{
	auto option=[&](Action id,bool ClassicOptions::*flag) {
		if (!old || v.*flag!=old->*flag) ui.select(id,v.*flag);
	};
	option(AddPaths,&ClassicOptions::addPaths);
	option(RemovePaths,&ClassicOptions::removePaths);
	option(NoteB,&ClassicOptions::noteB);
	option(PTKeys,&ClassicOptions::ptKeys);
	option(EightColumns,&ClassicOptions::eightColumns);
	option(MouseCursor,&ClassicOptions::mouseCursor);
	option(DepthTwo,&ClassicOptions::depthTwo);
}

int MEDBlockMenu::switchIndex(int id)
{
	if (id>=RangeTrack0 && id<=RangeTrack15) return id-RangeTrack0;
	return id==ChordMode ? 16 : id==ChordReset ? 17 : -1;
}

bool MEDBlockMenu::selected(int id) const
{
	if (id==ChordMode) return range.chord;
	if (id==ChordReset) return range.reset;
	return id>=RangeTrack0 && id<=RangeTrack15 && (range.selected&(1u<<(id-RangeTrack0)));
}

void MEDBlockMenu::build(TrackerUI &ui)
{
	using U=TrackerUI;
	// Each row is a native horizontal group in MUI. PPUI uses these
	// same control bounds inside its 320-pixel editor.
	int y=19;
	auto row=[&]() { ui.create({U::Panel,None,8,y,292,15,"",0}); };
	auto end=[&]() { ui.endPanel(); y+=17; };
	auto label=[&](const char *name) { ui.create({U::Label,None,8,y,48,15,name,0}); };
	auto key=[&](Action a,int x,int w,const char *name,unsigned flags=0) {
		ui.create({U::Button,a,x,y,w,15,name,flags});
	};
	auto field=[&](Action a,int n,char (&text)[12]) {
		std::snprintf(text,sizeof(text),"%d",n);
		ui.create({U::Entry,a,a==EchoMinimum?145:56,y,44,15,text,0});
	};
	if (rangeMode) {
		row();
		if (range.firstTrack<0) std::snprintf(summary,sizeof(summary),"No range. Select track or block.");
		else std::snprintf(summary,sizeof(summary),"Tracks %02X-%02X  Rows %03d-%03d",
			range.firstTrack,range.lastTrack,range.firstRow,range.lastRow);
		ui.create({U::Label,None,8,y,292,15,summary,0});
		end();
		for (int b=0;b<2;++b) {
			row();
			for (int i=0;i<8;++i) {
				const int t=b*8+i;
				const Action a=Action(RangeTrack0+t);
				std::snprintf(trackNumbers[t],sizeof(trackNumbers[t]),"%X",range.bank+t);
				key(a,8+36*i,35,trackNumbers[t],selected(a)?U::Selected:0);
			}
			end();
		}
		row();
		key(RangeSet,8,72,"Set all");
		key(RangeClearTracks,81,75,"Clr all");
		key(ChordMode,157,72,"Chord",range.chord?U::Selected:0);
		key(ChordReset,230,70,"Reset",range.reset?U::Selected:0);
		end();
		row();
		key(RangeSelectTrack,8,96,"Sel. track");
		key(RangeSelectBlock,105,96,"Sel. block");
		key(RangeCancel,202,98,"Deselect");
		end();
		row();
		key(RangeCut,8,50,"Cut");
		key(RangeCopy,59,50,"Copy");
		key(RangeClear,110,52,"Clear");
		key(RangePaste,163,52,"Paste");
		key(RangePasteSelected,216,84,"Paste sel");
		end();
		row();
		label("Spread");
		key(RangeSpread2,58,32,"2");
		key(RangeSpread3,91,32,"3");
		key(RangeSpread4,124,32,"4");
		key(RangeSlide1,157,43,"Sld 1");
		key(RangeSlide2,201,43,"Sld 2");
		key(RangeSlideVolume,245,55,"Volume");
		end();
		row();
		label("Dist");
		field(EchoDistance,range.distance,rowText);
		ui.create({U::Label,None,105,y,40,15,"Min",0});
		field(EchoMinimum,range.minimum,factorText);
		key(RangeEcho,190,110,"Note echo");
		end();
		row();
		key(SetRangeOptions,8,292,"Apply settings");
		end();
		return;
	}
	for (int b=0;b<2;++b) {
		row();
		label(b ? "Block" : "Track");
		key(b ? CutBlock : CutTrack,56,48,"Cut");
		key(b ? CopyBlock : CopyTrack,105,49,"Copy");
		key(b ? PasteBlock : PasteTrack,155,52,"Paste");
		key(b ? SwapBlock : SwapTrack,208,48,"Swap");
		key(b ? DeleteTrack : InsertTrack,257,43,b ? "Del.T" : "Ins.T");
		end();
	}
	row();
	label("Tracks");
	static const char *widths[]={"4","8","12","16"};
	for (int i=0;i<4;++i) key(Action(Width4+i),56+i*41,40,widths[i],tracks==4*(i+1) ? U::Selected : 0);
	key(FreeBuffer,220,80,"Free buf");
	end();
	row();
	label("Lines");
	field(BlockRowsValue,rows,rowText);
	key(SetBlockRows,101,43,"Set");
	key(TenFewerLines,145,38,"-10");
	key(FewerLines,184,38,"-1");
	key(MoreLines,223,38,"+1");
	key(TenMoreLines,262,38,"+10");
	end();
	row();
	label("Scale");
	field(BlockFactorValue,factor,factorText);
	key(SetFactor,101,43,"Set");
	key(Expand,145,77,"Expand");
	key(Shrink,223,77,"Shrink");
	end();
	row();
	key(GrowLine,8,90,"Ins. line");
	key(RemoveLine,99,90,"Del. line");
	key(SplitBlock,190,55,"Split");
	key(JoinBlock,246,54,"Join");
	end();
	row();
	label("Marks");
	static const char *steps[]={"1","2","3","4","8","16","0"};
	for (int i=0;i<7;++i) key(Action(Mark1+i),56+35*i,34,steps[i]);
	end();
	row();
	key(AppendBlock,8,66,"Append");
	key(AppendDefault,75,79,"App. DF");
	key(InsertBlock,155,66,"Insert");
	key(InsertDefault,222,78,"Ins. DF");
	end();
	row();
	key(RemoveLast,8,145,"Remove last");
	key(DeleteBlock,154,146,"Delete block");
	end();
	row();
	key(FilePage,8,58,"Files");
	key(PlayPage,67,56,"Play");
	key(FocusInstrumentName,124,58,"Instr");
	key(LiveSynthPage,183,59,"Synth");
	key(EditPage,243,57,"Edit");
	end();
	row();
	key(MiscPage,8,72,"Misc");
	key(VolumePage,81,72,"Vol");
	key(TransposePage,154,72,"Trans");
	key(RangePage,227,73,"Range");
	end();
}

const char *MEDBlockMenu::choose(Action key,const char *lines,const char *scale)
{
	action=None;
	value=0;
	if (rangeMode) {
		// Track switches stay local until the user applies or runs a command.
		if (key>=RangeTrack0 && key<=RangeTrack15) range.selected^=1u<<(key-RangeTrack0);
		else if (key==RangeSet || key==RangeClearTracks) range.selected=key==RangeSet ? 0xffff : 0;
		else if (key==ChordMode) range.chord=!range.chord;
		else if (key==ChordReset) range.reset=!range.reset;
		else {
			if ((key<RangeSelectTrack || key>RangeEcho) && key!=SetRangeOptions)
				return "Unknown range command.";
			auto number=[](const char *s,int id) {
				int n=0;
				if (s) for (;*s;++s) {
					if (*s<'0' || *s>'9') return 0;
					n=10*n+(*s-'0');
					if (n>MEDRangeView::echoLimit(id)) return 0;
				}
				return n;
			};
			const int distance=number(lines,EchoDistance),minimum=number(scale,EchoMinimum);
			if (!distance) return "Echo distance must be 1 to 999.";
			if (!minimum) return "Echo minimum must be 1 to 64.";
			range.distance=distance;
			range.minimum=minimum;
			action=key;
		}
		return nullptr;
	}
	if (opensDialog(key)) { action=key; return nullptr; }
	if (!((key>=CutTrack && key<=PasteBlock) || (key>=SwapTrack && key<=ClearMarks) ||
	      (key>=AppendBlock && key<=JoinBlock) || (key>=Width4 && key<=Width16) ||
	      key==Expand || key==Shrink)) return "Unknown block command.";
	if (key==SetBlockRows || key==SetFactor || key==Expand || key==Shrink) {
		const bool length=key==SetBlockRows;
		const char *s=length ? lines : scale;
		const char *error=length ? "Use a length of 1 to 256 lines." : "Use a scale factor of 2 to 99.";
		if (!s || !*s) return error;
		for (;*s;++s) {
			if (*s<'0' || *s>'9' || value>99) return error;
			value=10*value+(*s-'0');
		}
		if (length ? (value<1 || value>256) : (value<2 || value>99)) return error;
		if (key==Expand && rows*value>256) return "Expansion exceeds 256 lines.";
		if (key==Shrink && rows%value) return "Scale must divide the line count.";
	}
	action=key;
	return nullptr;
}

MEDInstrumentView::FieldLayout MEDInstrumentView::fieldLayout() const
{
	FieldLayout layout={};
	auto field=[&](Action id,const char *label) { layout.rows[layout.count++]={id,label}; };
	field(InstrumentName,"Name");
	if (!details.length) return layout;
	if (hasLoopFields()) {
		field(LoopStart,"Loop start");
		field(LoopLength,"Loop length");
	}
	field(SamplePitch,"Pitch");
	field(SampleFine,"Finetune");
	if (hasGateFields()) {
		field(SampleHold,"Hold");
		field(SampleDecay,"Decay");
	}
	field(SampleLevel,"Volume");
	return layout;
}

void MEDInstrumentView::FieldLayout::build(TrackerUI &ui) const
{
	for (int i=0;i<count;++i)
		ui.create({TrackerUI::Entry,rows[i].id,8,19+17*i,286,13,rows[i].label,0});
}

bool MEDInstrumentView::focusField(TrackerUIEntries &ui,Action key) const
{
	if (key==FocusInstrumentName || key==ClearInstrumentName) ui.focusEntry(InstrumentName);
	else if (key==FocusLoopStart && hasLoopFields()) ui.focusEntry(LoopStart);
	else return false;
	return true;
}

static bool instrumentNumber(const char *text,int &value,bool allowNegative=false)
{
	if (!text) return false;
	const bool negative=allowNegative && *text=='-';
	if (negative) ++text;
	if (!*text) return false;
	int n=0;
	for (;*text;++text) {
		if (*text<'0' || *text>'9' || n>(INT_MAX-(*text-'0'))/10) return false;
		n=n*10+(*text-'0');
	}
	value=negative ? -n : n;
	return true;
}

const char *MEDInstrumentView::validateLoop(const char *newStart,const char *newLength,int &offset,int &count) const
{
	const unsigned sampleLength=details.length;
	if (!instrumentNumber(newStart,offset) || unsigned(offset)>=sampleLength)
		return "Loop start must be inside the sample.";
	if (!instrumentNumber(newLength,count) || unsigned(count)>sampleLength-offset)
		return "Loop must fit inside the sample.";
	return nullptr;
}

const char *MEDInstrumentView::validate(const Fields &fields,InstrumentView &result) const
{
	result=details;
	if (!details.length) return nullptr;
	if (hasLoopFields()) {
		int offset,count;
		if (const char *error=validateLoop(fields[LoopStart],fields[LoopLength],offset,count)) return error;
		result.start=offset;
		result.repeat=count;
	}
	// Imported instruments can have wider ranges than the editor. Keep
	// those values when the user changes an unrelated field.
	auto read=[&](Action id,int lo,int hi,int &value) {
		int n;
		if (!instrumentNumber(fields[id],n,lo<0)) return false;
		if (n!=value && (n<lo || n>hi)) return false;
		value=n;
		return true;
	};
	if (!read(SamplePitch,-48,71,result.pitch)) return "Pitch must be -48 to 71.";
	if (!read(SampleFine,-8,7,result.fine)) return "Finetune must be -8 to 7.";
	if (hasGateFields()) {
		if (!read(SampleHold,0,127,result.hold)) return "Hold must be 0 to 127.";
		if (!read(SampleDecay,0,127,result.decay)) return "Decay must be 0 to 127.";
	}
	if (!read(SampleLevel,0,64,result.level)) return "Volume must be 0 to 64.";
	return nullptr;
}

// v4 hunk 9+$40c marks repeating controls. Shift changes the
// transpose increment in 16+$2128, independently of finetune.
bool MEDInstrumentView::repeats(int action)
{
	return action==PrevInstrument || action==NextInstrument ||
	       action==PitchDown || action==PitchUp || action==FineDown || action==FineUp ||
	       action==LevelDown || action==LevelUp;
}

void MEDInstrumentView::update(TrackerUIUpdates &ui,const MEDInstrumentView *old) const
{
	char text[24];
	if (!old || number!=old->number) {
		text[0]=instrumentDigit(number>>5);
		text[1]=instrumentDigit(number);
		text[2]=0;
		ui.setLabel(InstrumentNumber,text);
	}
	if (!old || std::strcmp(name,old->name)) ui.setLabel(InstrumentName,name);
	const auto &s=details;
	const auto &last=old ? old->details : details;
	if (!old || s.length!=last.length) {
		if (s.length>999999) std::snprintf(text,sizeof(text),"%5uK",s.length/1024);
		else if (s.length) std::snprintf(text,sizeof(text),"%6u",s.length);
		else std::strcpy(text,"     -");
		ui.setLabel(InstrumentLength,text);
	}
	auto set=[&](Action id,int value,int previous) {
		if (old && value==previous) return;
		std::snprintf(text,sizeof(text),"%d",value);
		ui.setLabel(id,text);
	};
	set(LoopStart,s.start,last.start);
	set(LoopLength,s.repeat,last.repeat);
	set(SamplePitch,s.pitch,last.pitch);
	set(SampleFine,s.fine,last.fine);
	set(SampleHold,s.hold,last.hold);
	set(SampleDecay,s.decay,last.decay);
	if (!old || s.kind!=last.kind) {
		ui.select(Samples,s.kind==InstrumentView::Sample);
		ui.select(MEDSynth,s.kind==InstrumentView::Synth);
		ui.select(MEDHybrid,s.kind==InstrumentView::Hybrid);
	}
	if (!old || s.level!=last.level) {
		std::snprintf(text,sizeof(text),"%02d/%02X",s.level,unsigned(s.level));
		ui.setLabel(LevelValue,text);
		ui.setValue(SampleLevel,s.level,64);
	}
}

void MEDEditDialog::build(TrackerUI &ui)
{
	using U=TrackerUI;
	int y=19;
	auto row=[&]() { ui.create({U::Panel,None,8,y,292,15,"",0}); };
	auto end=[&]() { ui.endPanel(); y+=17; };
	auto label=[&](const char *name,int w) { ui.create({U::Label,None,8,y,w,15,name,0}); };
	auto key=[&](int a,int x,int w,const char *name) { ui.create({U::Button,a,x,y,w,15,name,0}); };
	row();
	label("Tracks",52);
	ui.create({U::Label,TrackBank,62,y,80,15,"00 - 15",0});
	key(TracksOn,144,76,"All on");
	key(TracksOff,221,79,"All off");
	end();
	for (int b=0;b<2;++b) {
		row();
		for (int i=0;i<8;++i) key(Mute0+b*8+i,8+36*i,35,"00");
		end();
	}
	row();
	label("Keypad",56);
	key(PadTracks,64,76,"Tracks");
	key(PadInstrument,141,96,"Instrument");
	key(PadMap2,238,62,"MAP2");
	end();
	row();
	label("Octave",52);
	static const char *numbers[]={"0","1","2","3","4","5","6","7"};
	for (int i=0;i<8;++i) key(EditOctave1+i,60+30*i,29,numbers[i]);
	end();
	row();
	label("Advance",64);
	key(AuditionRow,72,86,"Audition");
	key(AdvanceUp,159,70,"Up");
	key(AdvanceDown,230,70,"Down");
	end();
	row();
	key(AdvanceTrackLeft,8,72,"Track <");
	key(AdvanceTrackRight,81,72,"Track >");
	key(AdvanceFieldLeft,154,72,"Field <");
	key(AdvanceFieldRight,227,73,"Field >");
	end();
	row();
	key(SpaceDelete,8,88,"Space=Del");
	key(ToggleEntry,97,62,"Entry");
	key(AutoSpace,160,91,"Spacing");
	ui.create({U::Entry,SetSpacing,252,y,48,15,"1",0});
	end();
	row();
	label("Key",32);
	key(PrevProgram,40,22,"<");
	key(NumberProgram,63,22,"0");
	key(NextProgram,86,22,">");
	key(LeftProgram,109,54,"L.Alt");
	key(RightProgram,164,54,"R.Alt");
	ui.create({U::Label,ProgramContents,221,y,79,15,"--- 00000",0});
	end();
	row();
	label("Pick",40);
	key(PickNote,48,54,"Note");
	key(PickRange,103,63,"Range");
	key(PickBuffer,167,70,"Buffer");
	key(ClearProgram,238,62,"Clear");
	end();
}

void MEDEditView::readTracks(const bool *mute,int first,int count)
{
	bank=first&~15;
	tracks=count;
	muted=0;
	for (int i=0;i<16 && bank+i<count;++i) if (mute[bank+i]) muted|=1u<<i;
}

void MEDEditView::update(TrackerUIUpdates &ui,const MEDEditView *old,bool compact,bool refreshSpacing) const
{
	char text[24];
	const bool bankChanged=!old || tracks!=old->tracks || bank!=old->bank;
	if (compact && bankChanged) {
		std::snprintf(text,sizeof(text),"%02d - %02d",bank,bank+15);
		ui.setLabel(TrackBank,text);
	}
	if (bankChanged || muted!=old->muted) for (int i=0;i<16;++i) {
		const bool present=bank+i<tracks;
		if (compact && bankChanged) {
			std::snprintf(text,sizeof(text),"%02d",bank+i);
			ui.setButtonText(Mute0+i,text);
		}
		ui.select(Mute0+i,present && !(muted&(1u<<i)));
		if (bankChanged) ui.setEnabled(Mute0+i,present);
	}
	if (!old || octave!=old->octave)
		for (int i=0;i<(compact?8:9);++i) ui.select(EditOctave1+i,octave==i+1);
	if (!old || instrumentPad!=old->instrumentPad) {
		ui.select(PadTracks,!instrumentPad);
		ui.select(PadInstrument,instrumentPad);
	}
	if (!old || map2!=old->map2) ui.select(PadMap2,map2);
	if (!old || spaceDelete!=old->spaceDelete) ui.select(SpaceDelete,spaceDelete);
	if (!old || entry!=old->entry) ui.select(ToggleEntry,entry);
	if (!old || automatic!=old->automatic) ui.select(AutoSpace,automatic);
	if (!old || refreshSpacing || spacing!=old->spacing) ui.setValue(SetSpacing,spacing,16);
	for (int i=0;i<7;++i)
		if (!old || selected(i)!=old->selected(i)) ui.select(AuditionRow+i,selected(i));
	if (!old || program!=old->program) {
		char id[]={program<10 ? char('0'+program) : program==10 ? 'L' : 'R',0};
		ui.setButtonText(NumberProgram,id);
		ui.select(LeftProgram,program==10);
		ui.select(RightProgram,program==11);
	}
	if (!old || std::strcmp(contents,old->contents)) ui.setLabel(ProgramContents,contents);
}

bool MEDTransposeDialog::editsPattern(Action action)
{
	return (action>=TransposeUp && action<=DeleteInstrumentNotes) ||
	       action==ReplaceInstrument || action==SwapInstruments || action==ReplaceNote || action==SwapNotes;
}

void MEDTransposeDialog::build(TrackerUI &ui)
{
	using U=TrackerUI;
	int y=19;
	auto row=[&]() { ui.create({U::Panel,None,8,y,292,15,"",0}); };
	auto end=[&]() { ui.endPanel(); y+=17; };
	auto label=[&](const char *name,int w) { ui.create({U::Label,None,8,y,w,15,name,0}); };
	auto key=[&](Action a,int x,int w,const char *name) {
		ui.create({U::Button,a,x,y,w,15,name,0});
	};
	row();
	key(AffectSong,8,49,"Song");
	key(AffectBlock,58,51,"Block");
	key(AffectTrack,110,51,"Track");
	key(AffectTracks,162,80,"Sel.trks");
	key(AffectRange,243,57,"Range");
	end();
	row();
	label("Instrument",90);
	key(AffectAll,98,91,"All");
	key(AffectCurrent,190,110,"Current");
	end();
	row();
	label("Shift",50);
	key(TransposeDown,58,50,"-1");
	key(TransposeUp,109,50,"+1");
	key(OctaveDown,160,69,"-Oct");
	key(OctaveUp,230,70,"+Oct");
	end();
	row();
	label("Note",50);
	key(SourceNote,58,44,"---");
	key(ReplaceNote,103,84,"Replace");
	key(SwapNotes,188,67,"Swap");
	key(TargetNote,256,44,"---");
	end();
	row();
	label("From",40);
	key(PrevSourceInstrument,48,25,"-");
	key(SourceInstrument,74,45,"000");
	key(NextSourceInstrument,120,25,"+");
	ui.create({U::Label,None,168,y,32,15,"To",0});
	key(PrevTargetInstrument,200,25,"-");
	key(TargetInstrument,226,45,"000");
	key(NextTargetInstrument,272,28,"+");
	end();
	row();
	key(ReplaceInstrument,8,100,"Replace ID");
	key(SwapInstruments,109,76,"Swap ID");
	key(DeleteInstrumentNotes,186,114,"Delete notes");
	end();
	row();
	label("Playback",72);
	key(PlayTransposeDown,80,24,"-");
	static const U::Range shift={-MEDTransposeView::MaxShift,MEDTransposeView::MaxShift,0};
	ui.create({U::Slider,SetPlayTranspose,105,y,135,15,"Semitones",0,&shift});
	key(PlayTransposeUp,241,24,"+");
	ui.create({U::Label,TransposeValue,268,y,32,15," 00",0});
	end();
	row();
	label("Text",40);
	ui.create({U::Entry,SetAnnotation,48,y,252,15,"",0});
	end();
	row();
	label("Pick a note, then play a key.",292);
	end();
}

void MEDTransposeView::update(TrackerUIUpdates &ui,const MEDTransposeView *old,Action released) const
{
	char text[16];
	// A momentary button releases even when it represents the current choice.
	if (!old || scope!=old->scope || released==AffectSong+scope)
		for (int i=0;i<5;++i) ui.select(AffectSong+i,scope==i);
	for (int i=0;i<2;++i) {
		const int id=i ? TargetNote : SourceNote;
		if (!old || current!=old->current || released==AffectAll+current) ui.select(AffectAll+i,current==i);
		if (!old || picking!=old->picking) ui.select(id,picking==i+1);
		if (!old || std::strcmp(notes[i],old->notes[i])) ui.setButtonText(id,notes[i]);
		if (!old || instrument[i]!=old->instrument[i]) {
			std::snprintf(text,sizeof(text),"%02d",instrument[i]);
			ui.setButtonText(i ? TargetInstrument : SourceInstrument,text);
		}
	}
	if (!old || amount!=old->amount) {
		// v4 hunk 11+$1d72 prints a space or minus and two digits.
		std::snprintf(text,sizeof(text),"%c%02d",amount<0 ? '-' : ' ',amount<0 ? -amount : amount);
		ui.setLabel(TransposeValue,text);
		ui.setValue(SetPlayTranspose,amount,MaxShift);
	}
	if (!old || released==SetAnnotation || std::strcmp(annotation,old->annotation)) ui.setLabel(SetAnnotation,annotation);
}

// v4 hunk 28+$21a. Only the eight arrow commands repeat.
namespace {
struct VolumeStep {
	Action track,master;
	int delta;
	const char *label;
};
const VolumeStep volumeSteps[]={
	{TrackDown10,MasterDown10,-10,"-10"}, {TrackDown1,MasterDown1,-1,"-1"},
	{TrackUp1,MasterUp1,1,"+1"}, {TrackUp10,MasterUp10,10,"+10"}
};
}

void MEDVolumeDialog::build(TrackerUI &ui)
{
	using U=TrackerUI;
	int y=19;
	auto row=[&]() { ui.create({U::Panel,None,8,y,292,15,"",0}); };
	auto end=[&]() { ui.endPanel(); y+=17; };
	row();
	ui.create({U::Label,None,8,y,58,15,"Tracks",0});
	ui.create({U::Label,TrackBank,66,y,70,15,"0 - 15:",0});
	ui.create({U::Label,None,136,y,110,15,"Selected",0});
	ui.create({U::Label,SelectedTrack,246,y,54,15,"00",0});
	end();
	for (int b=0;b<2;++b) {
		row();
		for (int i=0;i<8;++i)
			ui.create({U::Button,VolumeTrack0+b*8+i,8+36*i,y,35,15,"64",0});
		end();
	}
	for (int master=0;master<2;++master) {
		row();
		ui.create({U::Label,None,8,y,64,15,master?"Master":"Track",0});
		ui.create({U::Entry,master?SetMasterVolume:SetTrackVolume,72,y,36,15,"64",0});
		for (int i=0;i<4;++i) {
			const auto &step=volumeSteps[i];
			ui.create({U::Button,master?step.master:step.track,109+i*48,y,47,15,step.label,0});
		}
		end();
	}
}

int MEDVolumeView::arrow(int id)
{
	for (int i=0;i<4;++i)
		if (id==volumeSteps[i].track || id==volumeSteps[i].master) return i;
	return -1;
}

int MEDVolumeView::step(int id)
{
	const int i=arrow(id);
	return i<0 ? 0 : volumeSteps[i].delta;
}

void MEDVolumeView::update(TrackerUIUpdates &ui,const MEDVolumeView *old) const
{
	char text[16];
	const bool available=hasLevels();
	const bool changed=!old || bank!=old->bank || selected!=old->selected;
	if (!old || available!=old->hasLevels()) {
		for (int i=VolumeTrack0;i<=TrackUp10;++i) ui.setEnabled(i,available);
	}
	if (!old || bank!=old->bank) {
		std::snprintf(text,sizeof(text),"%d-%d:",bank,bank+15);
		ui.setLabel(TrackBank,bank ? text : "0 - 15:");
	}
	if (changed) {
		std::snprintf(text,sizeof(text),"%02d",bank+selected);
		ui.setLabel(SelectedTrack,available ? text : "--");
	}
	for (int i=0;i<16;++i) {
		if (!old || bank!=old->bank || levels[i]!=old->levels[i]) {
			std::snprintf(text,sizeof(text),"%02d",levels[i]);
			ui.setButtonText(VolumeTrack0+i,available ? text : "--");
		}
		if (changed) ui.select(VolumeTrack0+i,available && i==selected);
	}
	if (changed || levels[selected]!=old->levels[selected])
		ui.setValue(SetTrackVolume,available ? levels[selected] : 0,64);
	if (!old || master!=old->master) ui.setValue(SetMasterVolume,master,64);
}

namespace {
// The score panel uses the same strikes as the native TextFonts. The
// packed rows let a backend with icon buttons use those strikes directly.
struct ScoreArtwork {
	unsigned char lengths[10][28]={}, selectors[16][5]={}, signs[2][7]={};
	TrackerUI::Bitmap duration[10], track[16], accidental[2];
	ScoreArtwork()
	{
		MEDScore::SymbolBits bits={};
		MEDScore::makeSymbols(bits);
		for (int i=0;i<10;++i) {
			const int w=MEDScore::symbolWidth(i);
			const int bytes=(w+7)/8;
			duration[i]={w,14,lengths[i]};
			for (int y=0;y<14;++y) {
				lengths[i][bytes*y]=bits[y][i]>>8;
				if (bytes==2) lengths[i][bytes*y+1]=bits[y][i]&255;
			}
		}
		for (int i=0;i<16;++i) {
			// The track numbers start at x+6, hex letters at x+5.
			track[i]={8,5,selectors[i]};
			for (int y=0;y<5;++y)
				selectors[i][y]=i<10 ? ClassicGlyphs::figureRow(i,y)>>10 :
				                       ClassicGlyphs::panelRow('A'+i-10,y)>>9;
		}
		for (int i=0;i<2;++i) {
			accidental[i]={8,7,signs[i]};
			for (int y=0;y<7;++y) signs[i][y]=MEDScore::icon[i+2][y];
		}
	}
};
const ScoreArtwork &scoreArtwork() { static const ScoreArtwork art; return art; }

// v4 hunk 34+$1464 has four step arrows and a downward pointer. Keep
// their eight scanlines in a single strike for both toolkits.
struct VolumeArtwork {
	unsigned char rows[5][16]={};
	TrackerUI::Bitmap arrows[5];
	unsigned char emblem[45*22]={};
	TrackerUI::Bitmap logo={176,45,emblem};
	VolumeArtwork()
	{
		for (int i=0;i<5;++i) arrows[i]={12,8,rows[i]};
		for (int y=0;y<8;++y) {
			const int d=y<4?4-y:y-4;
			const unsigned left=d<=2 ? 63>>(2*d) : 0;
			const unsigned right=d<=2 ? (63<<(2*d))&63 : 0;
			const unsigned down=y<2 ? 0x1f80 : (0xfff>>(2*(y-2)))<<(y+2);
			const unsigned bits[]={left*65<<4,left<<7,right<<7,right*65<<4,down};
			for (int i=0;i<5;++i) {
				rows[i][2*y]=bits[i]>>8;
				rows[i][2*y+1]=bits[i]&255;
			}
		}
		// The right side has no commands. Reuse the in-app MilkyTracker art.
		for (int y=0;y<45;++y) for (int x=0;x<108;++x)
			if (MEDWelcome::pixel(x*MEDWelcome::Width/108,y*MEDWelcome::Height/45)&2)
				emblem[y*22+(x+34)/8]|=128>>((x+34)%8);
	}
};
}

void MEDRangeView::update(TrackerUIUpdates &ui,const MEDRangeView *old) const
{
	char text[16];
	for (int i=0;i<16;++i) {
		if (!old || bank!=old->bank) {
			std::snprintf(text,sizeof(text),"%X",bank+i);
			ui.setButtonText(RangeTrack0+i,text);
		}
		if (!old || ((old->selected^selected)&(1u<<i)))
			ui.select(RangeTrack0+i,selected&(1u<<i));
	}
	if (!old || chord!=old->chord) ui.select(ChordMode,chord);
	if (!old || reset!=old->reset) ui.select(ChordReset,reset);
	if (!old || distance!=old->distance) ui.setValue(EchoDistance,distance,echoLimit(EchoDistance));
	if (!old || minimum!=old->minimum) ui.setValue(EchoMinimum,minimum,echoLimit(EchoMinimum));
	auto endpoint=[&](int i,int n) {
		if (n<0) ui.setLabel(RangeEndpoint0+i,i<2 ? "-" : "---");
		else {
			std::snprintf(text,sizeof(text),i<2 ? "%X" : "%03d",i<2 ? n%16 : n);
			ui.setLabel(RangeEndpoint0+i,text);
		}
	};
	if (!old || firstTrack!=old->firstTrack) endpoint(0,firstTrack);
	if (!old || lastTrack!=old->lastTrack) endpoint(1,lastTrack);
	if (!old || firstRow!=old->firstRow) endpoint(2,firstRow);
	if (!old || lastRow!=old->lastRow) endpoint(3,lastRow);
}

void MEDFileView::describeEntry(char (&line)[100],const char *name,long long size,bool directory)
{
	if (directory) std::snprintf(line,sizeof(line),"(dir) %.46s",name);
	else std::snprintf(line,sizeof(line),"%-42.42s %10lld",name,size);
}

void MEDFileView::describeDisk(char (&line)[100],long long blocks,long long used,long long freeBytes)
{
	if (blocks<=0) std::strcpy(line,"Directory loaded");
	else std::snprintf(line,sizeof(line),"Disk %3lld %% full (%lld bytes free)",used*100/blocks,freeBytes);
}

// v4 hunk 20+$13e6. Each list has a 20-pixel scroller to its right.
void buildMEDBrowserLayout(TrackerUI &ui,int x,int y,int width,int height)
{
	using U=TrackerUI;
	const int split=x+width-184;
	ui.create({U::Label,DiskName,x+6,y+2,split-x-28,8,"",0});
	ui.create({U::List,SelectEntry,x+4,y+10,split-x-24,height-12,"",0});
	ui.create({U::Slider,ScrollFiles,split-20,y+10,20,height-12,"",U::Vertical});
	ui.create({U::List,SelectVolume,split,y+10,164,height-12,"",0});
	ui.create({U::Slider,ScrollRoots,split+164,y+10,20,height-12,"",U::Vertical});
}

void MEDScoreDialog::build(TrackerUI &ui,bool compact)
{
	using U=TrackerUI;
	// Each row is a horizontal native group. On desktop keep the
	// controls centred underneath the whole bar.
	const int left=compact ? 8 : (WideWidth-292)/2;
	int y=17;
	auto row=[&](int h=12) {
		ui.create({U::Panel,None,8,y,(compact ? Width : WideWidth)-16,h,"",0});
	};
	auto end=[&](int h=12) { ui.endPanel(); y+=h; };
	auto key=[&](int id,int x,int w,const char *label) {
		ui.create({U::Button,id,left+x,y,w,12,label,U::Tiny});
	};
	auto text=[&](int id,int x,int w,const char *label) {
		ui.create({U::Label,id,left+x,y,w,12,label,U::Tiny});
	};
	auto number=[&](int id,int x) { ui.create({U::Entry,id,left+x,y,34,12,"0",0}); };
	row(76);
	ui.create({U::Staff,StaffClick,8,y,compact ? 292 : 620,76,"",0});
	end(76);
	row();
	key(ScoreBack,0,20,"<");
	text(ScorePosition,22,47,"Row 000");
	key(ScoreForward,70,20,">");
	key(ScoreEdit,91,36,"Edit");
	key(ScoreInsert,128,31,"Ins");
	key(ScoreDelete,160,31,"Del");
	text(ScoreNote,195,30,"---");
	text(None,229,32,"Len");
	text(ScoreLength,262,30,"1");
	end();
	row();
	static const char *lengths[]={"16","8","4","2","1"};
	for (int i=0;i<2;++i) {
		const int x=i*147;
		text(None,x,34,i ? "Rest" : "Note");
		for (int j=0;j<5;++j) key(ScoreValue+i*5+j,x+35+22*j,21,lengths[j]);
	}
	end();
	row();
	key(ScoreHide,0,33,"Hide");
	key(ScoreNumbers,34,30,"Num");
	text(None,67,16,"Tr");
	number(ScoreTranspose,84);
	key(FewerSigns,120,18,"-");
	text(ScoreSigns,140,12,"0");
	key(MoreSigns,154,18,"+");
	key(Sharps,174,20,"#");
	key(Flats,195,20,"b");
	key(ThreeFour,216,37,"3/4");
	key(FourFour,254,38,"4/4");
	end();
	static const char *banks[]={"Show","Ghost","Track"};
	static const char *hex[]={"0","1","2","3","4","5","6","7","8","9","A","B","C","D","E","F"};
	for (int i=0;i<3;++i) {
		row();
		text(None,0,36,banks[i]);
		for (int j=0;j<16;++j) key(ScoreShow+i*16+j,37+16*j,15,hex[j]);
		end();
	}
	row();
	text(None,0,41,"Preset");
	for (int i=0;i<5;++i) key(ScorePreset+i,42+25*i,24,hex[i+1]);
	key(ScoreClear,168,62,"Clear");
	key(ScoreSave,231,61,"Save");
	end();
	row();
	key(ScoreHeader,0,50,"Header");
	key(ScoreNotesOut,51,48,"Notes");
	key(ScoreTextOut,100,44,"Text");
	key(ScoreToFile,145,48,">File");
	key(ScoreFeed,194,44,"Feed");
	key(ScorePrint,239,53,"Print");
	end();
	row();
	text(None,0,43,"Blocks");
	number(ScoreFirst,44);
	text(None,81,18,"to");
	number(ScoreEnd,101);
	key(ScoreAll,136,38,"All");
	end();
	row();
	text(ScoreStatus,0,292,"");
	end();
}

void MEDLibraryDialog::build(TrackerUI &ui,bool amigaPaths)
{
	using U=TrackerUI;
	auto row=[&](int y,int height) { ui.create({U::Panel,None,8,y,292,height,"",0}); };
	auto key=[&](Action id,int x,int y,int width,const char *label) {
		ui.create({U::Button,id,x,y,width,15,label,U::Tiny});
	};
	row(19,12);
	ui.create({U::Label,LibraryStatus,8,19,292,12,"",U::Tiny});
	ui.endPanel();
	row(33,94);
	ui.create({U::List,SelectName,8,33,145,94,"",U::InsetFrame});
	ui.create({U::List,SelectDir,155,33,145,94,"",U::InsetFrame});
	ui.endPanel();
	row(129,15);
	key(ListAddName,8,129,72,"Add name");
	key(ForgetName,81,129,72,"Del name");
	key(ListAddDir,155,129,72,"Add dir");
	key(ForgetDir,228,129,72,"Del dir");
	ui.endPanel();
	row(146,15);
	key(ListSaveInstrument,8,146,67,"Save inst");
	key(ListSaveAll,76,146,63,"Save all");
	key(ArmDelete,140,146,69,"Delete file");
	key(SavePathsHere,210,146,43,">CD");
	key(SavePathsSystem,254,146,46,amigaPaths ? ">S:" : ">CFG");
	ui.endPanel();
}

void buildMEDLibraryLayout(TrackerUI &ui,bool scrollGadgets,bool amigaPaths)
{
	using U=TrackerUI;
	auto key=[&](Action id,int x,int y,int width,const char *label) {
		ui.create({U::Button,id,x,y,width,11,label,U::Compact});
	};
	auto text=[&](int x,int y,int width,const char *label) {
		ui.create({U::Label,None,x,y,width,5,label,U::Compact});
	};
	ui.create({U::Label,LibraryStatus,10,78,620,11,"",U::InsetFrame});
	const int width=scrollGadgets ? 260 : 280;
	ui.create({U::List,SelectName,10,90,width,106,"",U::InsetFrame});
	if (scrollGadgets) ui.create({U::Slider,ScrollNames,270,90,20,106,"",U::Vertical});
	ui.create({U::List,SelectDir,350,90,width,106,"",U::InsetFrame});
	if (scrollGadgets) ui.create({U::Slider,ScrollDirs,610,90,20,106,"",U::Vertical});
	text(304,90,36,"NAME");
	key(ListAddName,290,96,30,"ADD");
	key(ForgetName,320,96,30,"DEL");
	text(311,109,32,"DIR");
	key(ListAddDir,290,115,30,"ADD");
	key(ForgetDir,320,115,30,"DEL");
	text(309,128,35,"FILE");
	key(ListSaveInstrument,290,134,60,"SAVE INST");
	key(ListSaveAll,290,145,60,"SAVE ALL");
	key(ArmDelete,290,156,60,"DELETE");
	text(293,169,57,"SAVE LIST");
	key(SavePathsHere,290,175,30,">CD");
	key(SavePathsSystem,320,175,30,amigaPaths ? ">S:" : ">CFG");
}

// Coordinates refer to the unscaled 640-wide editor. The backends supply
// the fonts, entry gadgets and frame relief for the same control list.
void buildMEDPageLayout(TrackerUI &ui,Action page)
{
	using U=TrackerUI;
	static const char *const hex[]={"0","1","2","3","4","5","6","7","8","9","A","B","C","D","E","F"};
	static const char *const directions[]={"ROW","UP","DN","TR>","<TR","F>","<F"};
	static const U::Range rgb={0,15,0},volume={0,64,0},transpose={-MEDTransposeView::MaxShift,MEDTransposeView::MaxShift,0};
	auto key=[&](int id,int x,int y,int w,int h,const char *label,unsigned style=U::Compact) {
		ui.create({U::Button,id,x,y,w,h,label,style});
	};
	auto text=[&](int id,int x,int y,int w,int h,const char *label,unsigned style=U::Caption) {
		ui.create({U::Label,id,x,y,w,h,label,style});
	};
	switch (page) {
	case NotationPage:
		ui.create({U::Staff,StaffClick,0,77,640,76,"",0});
		ui.create({U::Panel,ScoreControls,0,153,640,44,"",0});
		break;
	case ScoreControls: {
		const unsigned button=U::ClassicBevel|U::Compact|U::Proportional;
		const unsigned label=U::ClassicCaption|U::Proportional;
		const unsigned field=U::InsetFrame|U::CenterText;
		static const char *const print[]={"PRINT","HEADER","NOTES","TEXT",">FILE","FFEED"};
		// Hunk 9+$de8, +$ff0 and +$1078. Only PRINT is momentary.
		for (int i=0;i<6;++i) key(Action(ScorePrint+i),11+50*(i%2),153+11*(i/2),50,11,print[i],button);
		text(None,9,189,29,5,"BLKS:",label|U::Compact);
		// V4 has two 16-pixel interiors. MilkyTracker block indices
		// can reach 255, so keep the frames and use the narrow digits.
		const unsigned rangeField=U::ClassicBevel|U::InsetFrame|U::NarrowFigures;
		ui.create({U::Entry,ScoreFirst,38,186,20,11,"0",rangeField});
		text(None,58,189,5,5,">",label);
		ui.create({U::Entry,ScoreEnd,63,186,20,11,"0",rangeField});
		key(ScoreAll,83,186,28,11,"ALL",button);
		ui.create({U::Panel,ScoreNotes,115,154,76,18,"",U::InsetFrame});
		ui.create({U::Panel,ScoreRests,194,154,63,18,"",U::InsetFrame});
		key(ScoreInsert,115,172,28,11,"INS",button);
		key(ScoreDelete,143,172,29,11,"DEL",button);
		text(None,174,175,16,5,"NT",label|U::Bold);
		text(None,190,175,4,5,":",label);
		text(ScoreNote,194,172,30,11,"---",field);
		text(None,225,175,10,5,"L:",label);
		text(ScoreLength,235,172,22,11,"",field);
		text(None,115,189,26,5,"INS:",label|U::Bold);
		key(ScoreHide,141,186,37,11,"HIDE",button);
		text(None,180,189,12,5,"T:",label);
		ui.create({U::Entry,ScoreTranspose,192,186,36,11,"",U::ClassicBevel|U::InsetFrame});
		key(ScoreNumbers,231,186,34,11,"NUM",button);
		text(None,285,156,39,5,"SHOW",label|U::Bold);
		text(None,324,156,48,5,"TRACKS",label|U::Bold);
		text(None,372,156,4,5,":",label);
		text(None,279,167,24,5,"GHO",label|U::Bold);
		text(None,303,167,21,5,"ST",label);
		text(None,324,167,48,5,"TRACKS",label|U::Bold);
		text(None,372,167,4,5,":",label);
		text(None,304,178,28,5,"SEL.",label|U::Bold);
		text(None,332,178,40,5,"TRACK",label|U::Bold);
		text(None,372,178,4,5,":",label);
		for (int i=0;i<3;++i) ui.create({U::Panel,ScoreBank0+i,376,153+11*i,256,11,"",0});
		text(None,269,189,33,5,"PSET:",label);
		for (int i=0;i<5;++i)
			ui.create({U::Button,ScorePreset+i,302+16*i,186,16,11,hex[i+1],button,nullptr,&scoreArtwork().track[i+1]});
		key(ScoreClear,382,186,26,11,"CLR",button);
		key(ScoreSave,408,186,32,11,"SAVE",button);
		text(None,450,189,22,5,"SIG:",label);
		text(ScoreSigns,472,186,16,11,"",field);
		key(FewerSigns,488,186,16,11,"-",U::ClassicBevel);
		key(MoreSigns,504,186,16,11,"+",U::ClassicBevel);
		ui.create({U::Button,Sharps,520,186,16,11,"#",button,nullptr,&scoreArtwork().accidental[0]});
		ui.create({U::Button,Flats,536,186,16,11,"b",button,nullptr,&scoreArtwork().accidental[1]});
		text(None,557,189,15,5,"TS",label|U::Compact);
		text(None,572,189,4,5,":",label);
		key(ThreeFour,576,186,28,11,"3/4",U::ClassicBevel);
		key(FourFour,604,186,28,11,"4/4",U::ClassicBevel);
		break;
	}
	case ScoreBank0: case ScoreBank1: case ScoreBank2:
		for (int i=0;i<16;++i)
			ui.create({U::Button,ScoreShow+16*(page-ScoreBank0)+i,376+16*i,153+11*(page-ScoreBank0),
			           16,11,hex[i],U::ClassicBevel,nullptr,&scoreArtwork().track[i]});
		break;
	case ScoreNotes: case ScoreRests: {
		static const int edges[][6]={{117,130,142,154,171,189},{196,211,225,233,243,255}};
		const int rest=page==ScoreRests;
		const int *x=edges[rest];
		for (int i=0;i<5;++i)
			ui.create({U::Button,ScoreValue+5*rest+i,x[i],155,x[i+1]-x[i],16,"",
			           U::ClassicBevel|U::Flat|U::Toggle,nullptr,&scoreArtwork().duration[5*rest+i]});
		break;
	}
	case BlockPage: {
		// v4 hunk 9+$5ec stores the interiors. Each native frame adds
		// two pixels horizontally and one vertically on each side.
		const unsigned button=U::ClassicBevel|U::Compact;
		const unsigned label=U::ClassicCaption|U::Compact;
		const unsigned length=U::ClassicBevel|U::LengthIcon;
		text(None,10,18,30,11,"TRK",label);
		key(CutTrack,40,18,48,11,"CUT",button);
		key(CopyTrack,88,18,48,11,"COPY",button);
		key(PasteTrack,136,18,48,11,"PASTE",button);
		key(SwapTrack,184,18,48,11,"SWAP",button);
		key(InsertTrack,234,18,54,11,"INS.TR",button);
		text(None,10,29,30,11,"BLK",label);
		key(CutBlock,40,29,48,11,"CUT",button);
		key(CopyBlock,88,29,48,11,"COPY",button);
		key(PasteBlock,136,29,48,11,"PASTE",button);
		key(SwapBlock,184,29,48,11,"SWAP",button);
		key(DeleteTrack,234,29,54,11,"DEL.TR",button);
		text(None,288,18,38,11,"TRKS",label);
		key(Width4,326,18,33,11,"4",U::ClassicBevel|U::ClassicDigits);
		key(Width8,359,18,33,11,"8",U::ClassicBevel|U::ClassicDigits);
		key(Width12,392,18,33,11,"12",U::ClassicBevel|U::ClassicDigits);
		key(Width16,425,18,33,11,"16",U::ClassicBevel|U::ClassicDigits);
		text(None,288,29,46,11,"LINES",label);
		ui.create({U::Entry,SetBlockRows,334,29,44,11,"",U::ClassicBevel|U::InsetFrame});
		key(FewerLines,378,29,20,11,"<",length);
		key(MoreLines,398,29,20,11,">",length);
		key(TenFewerLines,418,29,20,11,"<<",length);
		key(TenMoreLines,438,29,20,11,">>",length);
		key(Expand,10,41,78,11,"EXPAND",button);
		ui.create({U::Entry,SetFactor,88,41,24,11,"",U::ClassicBevel|U::InsetFrame|U::Padded});
		key(Shrink,112,41,78,11,"SHRINK",button);
		key(GrowLine,190,41,50,11,"INS.L",button);
		key(RemoveLine,240,41,50,11,"DEL.L",button);
		key(FreeBuffer,290,41,70,11,"FREE BUF",button);
		key(Mark1,360,41,14,11,"1",button);
		key(Mark2,374,41,14,11,"2",button);
		key(Mark3,388,41,14,11,"3",button);
		key(Mark4,402,41,14,11,"4",button);
		key(Mark8,416,41,14,11,"8",button);
		key(Mark16,430,41,14,11,"16",U::ClassicBevel|U::Caption|U::Tiny);
		key(ClearMarks,444,41,14,11,"0",button);
		key(AppendBlock,10,52,65,11,"APPEND",button);
		key(AppendDefault,75,52,25,11,"DF",button);
		key(InsertBlock,100,52,65,11,"INSERT",button);
		key(InsertDefault,165,52,25,11,"DF",button);
		key(RemoveLast,190,52,90,11,"REMOVE LAST",U::ClassicBevel|U::Caption);
		key(DeleteBlock,280,52,90,11,"DELETE BLK",button);
		key(SplitBlock,370,52,44,11,"SPLIT",button);
		key(JoinBlock,414,52,44,11,"JOIN",button);
		break;
	}
	case VolumePage: {
		static const VolumeArtwork art;
		const unsigned label=U::ClassicCaption|U::Proportional;
		const unsigned inset=U::ClassicBevel|U::InsetFrame;
		text(None,14,21,29,5,"THE",label);
		text(None,43,21,63,5,"RELATIVE",label);
		text(None,106,21,61,5,"VOLUMES",label);
		text(None,167,21,21,5,"OF",label);
		text(None,188,21,53,5,"TRACKS",label);
		text(TrackBank,241,21,37,5,"0 - 15:",label);
		for (int i=0;i<16;++i)
			key(VolumeTrack0+i,20+20*(i%8),28+11*(i/8),20,11,"64",inset|U::Highlight|U::ClassicDigits);
		text(None,183,30,25,5,"MAS",label);
		text(None,208,30,25,5,"TER",label);
		text(None,183,36,50,5,"VOLUME",label);
		ui.create({U::Label,MasterArrow,184,42,12,8,"",0,nullptr,&art.arrows[4]});
		text(SelectedTrack,20,51,20,11,"00",U::CenterText|U::InsetFrame);
		text(None,43,51,8,11,":",label);
		// Hunk 9+$a74..+$ae8 gives the inner edges of the buttons
		// and the two 24x8 integer gadgets at (54,53) and (171,53).
		for (int i=0;i<2;++i) {
			const int x=i ? 169 : 52;
			const int field=i ? SetMasterVolume : SetTrackVolume;
			ui.create({U::Entry,field,x,51,28,11,"",inset});
			for (int k=0;k<4;++k) {
				const auto &step=volumeSteps[k];
				ui.create({U::Button,i ? step.master : step.track,x+28+20*k,51,20,11,
				           step.label,U::ClassicBevel,nullptr,&art.arrows[k]});
			}
		}
		ui.create({U::Divider,VolumeDivider,279,18,2,45,"",U::ClassicBevel});
		ui.create({U::Label,VolumeLogo,282,18,176,45,"",0,nullptr,&art.logo});
		break;
	}
	case ChordPanel:
		key(ChordMode,370,30,61,9,"CHORD",U::ClassicBevel|U::Flat|U::Toggle);
		key(ChordReset,431,30,25,9,"RST",U::ClassicBevel|U::Compact|U::Proportional);
		break;
	case RangePage: {
		const unsigned tight=U::ClassicBevel|U::Compact|U::Proportional;
		const unsigned letters=tight|U::SpacedCaption;
		const unsigned figures=tight|U::NarrowFigures;
		const unsigned label=U::ClassicCaption|U::Proportional;
		const unsigned endpoint=U::InsetFrame|U::CenterText;
		text(None,14,21,39,5,"SELECT",label|U::Compact);
		text(None,53,21,5,5,":",label|U::Caption);
		for (int i=0;i<16;++i) key(RangeTrack0+i,58+22*i,18,22,11,hex[i],U::ClassicBevel|U::ClassicDigits|U::WideDigit);
		key(RangeSet,410,18,24,11,"SET",tight);
		key(RangeClearTracks,434,18,24,11,"CLR",tight);
		key(RangeSelectTrack,10,29,104,11,"SELECT TRACK",letters);
		key(RangeCut,114,29,58,11,"CUT",letters);
		key(RangeCopy,172,29,58,11,"COPY",letters);
		key(RangePaste,230,29,58,11,"PASTE",letters);
		key(RangePasteSelected,288,29,80,11,"PASTE SELECT",tight);
		ui.create({U::Panel,ChordPanel,368,29,90,11,"",U::ClassicBevel|U::RaisedFrame});
		ui.endPanel();
		key(RangeSelectBlock,10,40,104,11,"SELECT BLOCK",letters);
		key(RangeClear,114,40,58,11,"CLEAR",letters);
		key(RangeCancel,172,40,58,11,"CANCEL",letters);
		text(None,238,43,46,5,"SPREAD",label|U::SpacedCaption);
		text(None,284,43,4,5,":",label|U::Caption);
		key(RangeSpread2,288,40,14,11,"2",figures);
		key(RangeSpread3,302,40,14,11,"3",figures);
		key(RangeSpread4,316,40,14,11,"4",figures);
		text(None,349,43,33,5,"SLIDE",label|U::SpacedCaption);
		text(None,382,43,4,5,":",label|U::Caption);
		key(RangeSlide1,386,40,18,11,"1",figures);
		key(RangeSlide2,404,40,18,11,"2",figures);
		key(RangeSlideVolume,422,40,36,11,"VOL",letters);
		key(RangeEcho,10,52,76,11,"NOTE ECHO",letters);
		text(None,90,55,27,5,"DIST",label|U::Caption);
		ui.create({U::Entry,EchoDistance,117,52,28,11,"",U::ClassicBevel|U::InsetFrame});
		text(None,150,55,22,5,"MIN",label|U::Caption);
		ui.create({U::Entry,EchoMinimum,172,52,28,11,"",U::ClassicBevel|U::InsetFrame});
		text(None,305,55,39,5,"RANGE",label|U::Caption);
		text(None,344,55,4,5,":",label|U::Caption);
		text(RangeEndpoint0,348,52,12,11,"",endpoint);
		text(None,362,55,8,5,">",label|U::Caption);
		text(RangeEndpoint1,370,52,12,11,"",endpoint);
		text(RangeEndpoint2,386,52,28,11,"",endpoint);
		text(None,416,55,8,5,">",label|U::Caption);
		text(RangeEndpoint3,424,52,28,11,"",endpoint);
		break;
	}
	case EditPage: {
		const unsigned button=U::ClassicBevel|U::Compact;
		const unsigned caption=U::Proportional|U::ClassicCaption;
		const unsigned tight=button|U::Proportional;
		text(None,11,18,47,11,"TRK ON:",caption);
		for (int i=0;i<16;++i) key(Mute0+i,58+22*i,18,22,11,hex[i],U::ClassicBevel|U::ClassicDigits);
		key(TracksOn,410,18,24,11,"SET",U::ClassicBevel|U::Caption);
		key(TracksOff,434,18,24,11,"CLR",U::ClassicBevel|U::Caption);
		text(None,16,29,52,11,"KEYPAD:",caption);
		key(PadTracks,68,29,73,11,"TRK ON/OFF",tight);
		key(PadInstrument,141,29,65,11,"SEL.INSTR",tight);
		key(PadMap2,206,29,36,11,"MAP2",tight);
		text(None,17,40,51,12,"OCTAVE:",caption);
		for (int i=0;i<9;++i) key(EditOctave1+i,68+17*i,40,17,12,hex[i+1],button);
		text(None,17,52,28,11,"ADV.",caption);
		for (int i=0;i<7;++i) key(AuditionRow+i,45+23*i,52,23,11,directions[i],U::ClassicBevel|U::AdvanceIcon);
		text(None,211,52,31,11,"PICK:",caption);
		key(ClearProgram,242,29,34,23,"CLR",button|U::Vertical);
		key(NumberProgram,276,29,13,12,"0",U::ClassicBevel|U::InsetFrame);
		text(None,289,29,13,12,"=",U::ClassicCaption|U::Caption);
		text(ProgramContents,302,29,76,12,"",U::CenterText|U::RaisedFrame);
		key(PrevProgram,276,41,20,11,"",U::ClassicBevel|U::Left);
		key(NextProgram,296,41,20,11,"",U::ClassicBevel|U::Right);
		key(LeftProgram,316,41,31,11,"L.ALT",U::ClassicBevel|U::Caption|U::Tiny);
		key(RightProgram,347,41,31,11,"R.ALT",U::ClassicBevel|U::Caption|U::Tiny);
		key(PickNote,242,52,46,11,"NOTE",button);
		key(PickRange,288,52,54,11,"RANGE",button);
		key(PickBuffer,342,52,36,11,"BUF",button);
		key(SpaceDelete,378,29,80,10,"SPACE=DEL",tight);
		key(ToggleEntry,378,39,80,12,"EDIT ON",button|U::Padded);
		key(AutoSpace,378,51,44,12,"SPC",button);
		ui.create({U::Entry,SetSpacing,422,51,36,12,"",U::ClassicBevel|U::RaisedFrame});
		break;
	}
	case TransposePage: {
		const unsigned label=U::ClassicCaption|U::TransposeFont|U::Caption;
		const unsigned button=U::ClassicBevel|U::TransposeFont|U::Caption;
		const unsigned symbol=U::ClassicBevel|U::TransposeFont;
		text(None,22,21,48,5,"AFFECT:",label);
		key(AffectSong,70,18,50,11,"  SONG",button);
		key(AffectBlock,120,18,52,11," BLOCK",button);
		key(AffectTrack,172,18,50,11," TRACK",button);
		key(AffectTracks,222,18,56,11," SEL.TRKS",U::ClassicBevel|U::TransposeFont|U::Compact);
		key(AffectRange,278,18,54,11,"RANGE",button);
		text(None,339,21,41,5,"INSTR:",label);
		key(AffectAll,380,18,34,11,"  ALL",button);
		key(AffectCurrent,414,18,44,11,"  CURR",button);
		text(None,15,33,41,5,"INSTR:",label);
		text(None,142,32,16,5,"NO",label);
		text(None,158,32,20,5,"TE:",label);
		key(SourceNote,178,29,28,11,"---",U::ClassicBevel);
		key(ReplaceNote,206,29,20,11,">",symbol);
		key(SwapNotes,226,29,20,11,"=",symbol);
		key(TargetNote,246,29,28,11,"---",U::ClassicBevel);
		key(TransposeUp,274,29,44,11,"1/2^",symbol);
		key(TransposeDown,318,29,44,11,"1/2v",symbol);
		key(OctaveUp,362,29,48,11," OCT^",symbol);
		key(OctaveDown,410,29,48,11," OCTv",symbol);
		key(DeleteInstrumentNotes,12,40,34,11," DEL",button);
		key(SourceInstrument,46,40,20,11,"01",U::ClassicBevel|U::InsetFrame);
		key(ReplaceInstrument,66,40,20,11,">",symbol);
		key(SwapInstruments,86,40,20,11,"=",symbol);
		key(TargetInstrument,106,40,20,11,"01",U::ClassicBevel|U::InsetFrame);
		text(None,138,43,37,5,"PLAY",label);
		text(None,175,43,76,5,"TRANSPOSE:",label);
		ui.create({U::Slider,SetPlayTranspose,251,40,132,11,"Playback semitones",U::ClassicBevel,&transpose});
		key(PlayTransposeDown,383,40,22,11,"[",symbol);
		key(PlayTransposeUp,405,40,22,11," ]",symbol);
		text(TransposeValue,427,40,31,11,"",U::InsetFrame|U::CenterText);
		text(None,15,54,35,5,"TEXT:",label);
		ui.create({U::Entry,SetAnnotation,50,51,408,11,"",U::ClassicBevel|U::InsetFrame});
		break;
	}
	case InstrumentPage: {
		const unsigned frame=U::RaisedFrame|U::CenterText;
		const unsigned keyFace=U::ClassicBevel;
		const unsigned caption=U::ClassicCaption|U::Caption;
		text(InstrumentNumber,12,18,20,10,"",frame);
		ui.create({U::Entry,InstrumentName,32,18,280,10,"",U::ClassicBevel|U::RaisedFrame});
		key(InstrumentMidi,312,18,60,10,"MIDI",keyFace);
		key(FirstInstrument,12,28,31,11,"|<",keyFace);
		key(PrevInstrument,43,28,31,11,"",keyFace|U::Left);
		key(NextInstrument,74,28,31,11,"",keyFace|U::Right);
		key(LastInstrument,105,28,31,11,">|",keyFace);
		key(LastUsedInstrument,136,28,22,11,">>",keyFace);
		key(ClearInstrument,12,39,44,11,"CLEAR",keyFace|U::Compact);
		key(LoadInstrument,56,39,102,11,"LOAD INSTR",keyFace|U::Compact);
		ui.create({U::Panel,PitchGroup,158,28,84,22,"",U::RaisedFrame|U::ClassicBevel});
		ui.endPanel();
		ui.create({U::Panel,FineGroup,242,28,76,22,"",U::RaisedFrame|U::ClassicBevel});
		ui.endPanel();
		text(None,318,28,26,11,"HLD:",caption);
		ui.create({U::Entry,SampleHold,344,28,28,11,"",U::ClassicBevel|U::InsetFrame});
		text(None,318,39,26,11,"DEC:",caption);
		ui.create({U::Entry,SampleDecay,344,39,28,11,"",U::ClassicBevel|U::InsetFrame});
		text(None,372,18,32,10,"LEN:",caption);
		text(InstrumentLength,404,18,52,10,"",frame);
		text(None,372,28,32,11,"REP:",caption);
		ui.create({U::Entry,LoopStart,404,28,52,11,"",U::ClassicBevel|U::RaisedFrame});
		text(None,372,39,32,11,"RPL:",caption);
		ui.create({U::Entry,LoopLength,404,39,52,11,"",U::ClassicBevel|U::RaisedFrame});
		text(None,11,50,36,13,"TYPE:",caption);
		key(Samples,47,50,50,13,"SAMPLE",keyFace|U::Caption);
		key(MEDSynth,97,50,50,13,"SYNTH",keyFace|U::Compact);
		key(MEDHybrid,147,50,50,13,"HYBRID",keyFace|U::Caption);
		text(None,197,50,37,13,"VOL:",caption);
		text(LevelValue,234,50,50,13,"",frame);
		ui.create({U::Slider,SampleLevel,284,50,138,13,"Sample volume",U::ClassicBevel,&volume});
		key(LevelDown,422,50,18,13,"",keyFace|U::Left);
		key(LevelUp,440,50,18,13,"",keyFace|U::Right);
		break;
	}
	case MiscPage: {
		// v4 hunk 9+$928, including the three proportional gadgets at +$9f0.
		static const unsigned char glyphs[][12]={
			{0xfe,0,0xc3,0,0xc3,0,0xfe,0,0xc6,0,0xc3,0},
			{0x7e,0,0xc3,0,0xc0,0,0xcf,0,0xc3,0,0x7e,0},
			{0xff,0,0xc1,128,0xff,0,0xc1,128,0xc1,128,0xff,0}
		};
		static const U::Bitmap components[]={{11,6,glyphs[0]},{11,6,glyphs[1]},{11,6,glyphs[2]}};
		static const char *const letters[]={"R","G","B"},*const names[]={"Red","Green","Blue"};
		for (int i=0;i<3;++i) {
			int y=20+10*i;
			ui.create({U::Label,None,13,y,11,10,letters[i],U::ClassicCaption,nullptr,&components[i]});
			ui.create({U::Slider,RedLevel+i,24,y,134,10,names[i],U::ClassicBevel,&rgb});
			text(Component0+i,158,y,12,10,"0",U::CenterText|U::RaisedFrame);
		}
		const unsigned small=U::ClassicBevel|U::Compact;
		const unsigned option=small|U::Proportional;
		const unsigned caption=U::ClassicBevel|U::Caption;
		const unsigned choice=U::ClassicBevel|U::Proportional;
		for (int i=0;i<8;++i) key(Color0+i,10+20*i,50,20,12,"",U::ClassicBevel|U::Highlight);
		key(ResetColors,170,20,22,21,"R\nE\nS",small);
		key(UndoColors,170,41,22,21,"UN\nDO",small);
		key(PTKeys,192,18,37,11,"PTKEY",caption);
		text(None,231,18,43,11,"PATHS:",U::ClassicCaption|U::Proportional);
		key(AddPaths,274,18,32,11,"ADD",option);
		key(RemovePaths,306,18,32,11,"REM",option);
		key(NoteB,192,29,37,11,"H>B",option);
		text(None,231,29,21,11,"WB:",U::ClassicCaption|U::Proportional);
		key(WorkbenchOpen,252,29,43,11,"OPEN",option);
		key(WorkbenchClose,295,29,43,11,"CLOSE",option);
		key(Optimize,192,40,57,11,"OPTIMIZE",caption);
		key(MouseCursor,249,40,54,11,"MOUSE2",option);
		key(SaveClassicPrefs,192,51,76,11,"SAVE PREFS",option);
		key(EightColumns,268,51,35,11,"NO16",option);
		key(DepthTwo,303,51,35,11,"DEP2",option);
		key(ArmAll,340,18,118,11,"CLEAR ALL",choice);
		key(ArmSong,340,29,118,11,"CLEAR SONG ONLY",choice);
		key(ArmQuit,340,40,118,11,"QUIT",choice);
		key(ConfirmMisc,340,51,118,12,"^  CONFIRM  ^",small);
		break;
	}
	case PitchGroup: case FineGroup: {
		const unsigned keyFace=U::ClassicBevel,caption=U::ClassicCaption|U::Caption;
		const bool pitch=page==PitchGroup;
		if (pitch) {
			text(None,160,29,80,7,"TRANSPOSE",caption);
			ui.create({U::Entry,SamplePitch,164,36,36,11,"",U::ClassicBevel|U::InsetFrame});
		} else {
			text(None,244,29,72,7,"FINETUNE",caption);
			ui.create({U::Entry,SampleFine,248,36,28,11,"",U::ClassicBevel|U::InsetFrame});
		}
		key(pitch?PitchDown:FineDown,pitch?200:276,36,18,11,"-",keyFace);
		key(pitch?PitchUp:FineUp,pitch?218:294,36,18,11,"+",keyFace);
		break;
	}
	case SaveFormatGroup:
		text(None,12,19,86,7,"SAVE FORMAT:",U::Caption|U::ClassicCaption);
		for (int i=FormatMED;i<=FormatMOD;++i)
			key(Action(i),12,26+9*(i-FormatMED),86,9,songFormats[i-FormatMED],U::ClassicBevel);
		break;
	case MessageTools: case MapTools: {
		// v4 FILES commands 13/14 at x392..420 and 15/16 at x425..453.
		const bool map=page==MapTools;
		const int column=map ? 423 : 390;
		text(None,359,20,31,18,map ? "MAP" : "MSG",U::Caption|U::ClassicCaption);
		key(LoadMessage,column,20,33,9,"LOAD",U::ClassicBevel|U::Caption);
		key(SaveMessage,column,29,33,9,"SAVE",U::ClassicBevel|U::Caption);
		key(CancelMessage,map ? 390 : 423,20,33,18,"BACK",U::ClassicBevel|U::Caption);
		break;
	}
	case FileToolGroup:
		text(None,359,20,31,9,"SMP",U::Caption|U::ClassicCaption);
		key(MessageEditor,359,29,31,9,"MSG",U::ClassicBevel|U::Caption);
		key(LoadSample,390,20,33,9,"LOAD",U::ClassicBevel|U::Caption);
		key(SaveSample,423,20,33,9,"SAVE",U::ClassicBevel|U::Caption);
		key(SampleWAV,390,29,33,9,"WAV",U::ClassicBevel|U::Caption);
		key(SampleIFF,423,29,33,9,"IFF",U::ClassicBevel|U::Caption);
		break;
	case VolumeLogo:
		text(None,332,37,110,8,"MilkyTracker");
		break;
	case FilePage:
		ui.create({U::Panel,SaveFormatGroup,10,18,90,45,"",U::ClassicBevel|U::RaisedFrame});
		ui.endPanel();
		key(FileInfo,100,18,34,11,"INFO",U::ClassicBevel|U::Caption);
		key(Parent,100,29,34,11,"UP",U::ClassicBevel);
		key(Open,134,18,94,11,"LOAD SONG",U::ClassicBevel|U::Compact);
		key(Save,134,29,94,11,"SAVE SONG",U::ClassicBevel|U::Compact);
		key(LoadInstrument,228,18,94,11,"LOAD INSTR",U::ClassicBevel|U::Compact);
		key(SaveInstrument,228,29,94,11,"SAVE INSTR",U::ClassicBevel|U::Compact);
		key(Rescan,322,18,35,22,"SCAN",U::ClassicBevel|U::Caption);
		ui.create({U::Panel,FileToolGroup,357,18,101,22,"",U::ClassicBevel|U::RaisedFrame});
		ui.endPanel();
		text(None,100,41,34,11,"DIR:",U::Caption|U::ClassicCaption);
		ui.create({U::Entry,Directory,134,41,324,11,"",U::ClassicBevel|U::RaisedFrame});
		text(None,100,52,34,11,"FILE:",U::Caption|U::ClassicCaption);
		ui.create({U::Entry,AcceptFile,134,52,324,11,"",U::ClassicBevel|U::RaisedFrame});
		break;
	default: break;
	}
}

void buildMEDSynthEmpty(TrackerUI &ui)
{
	using U=TrackerUI;
	ui.create({U::Label,None,70,83,140,10,"NO LIVE MED PROGRAM",U::Compact});
	ui.create({U::Button,SynthEditor,22,96,240,20,"MILKYSYNTH / MED",0});
	ui.create({U::Button,MEDSynth,22,117,120,21,"SYNTH",0});
	ui.create({U::Button,MEDHybrid,142,117,120,21,"HYBRID",0});
}

// Page 13, hunk 9+$10fc. Keep the two 67+53 line banks separate so MUI
// can lay them out inside a scrolling Workbench window.
void buildMEDSynthLayout(TrackerUI &ui)
{
	using U=TrackerUI;
	auto key=[&](Action id,const char *label,int x,int y,int w,int h=11,unsigned style=U::Compact) {
		ui.create({U::Button,id,x,y,w,h,label,style});
	};
	auto text=[&](const char *label,int x,int y,int w,int h=5) {
		ui.create({U::Label,None,x,y,w,h,label,U::Compact});
	};
	auto value=[&](Action id,int x,int y,int w) {
		ui.create({U::Label,id,x,y,w,11,"",U::InsetFrame});
	};
	ui.create({U::Waveform,WaveDraw,12,78,260,66,"",U::InsetFrame});
	ui.create({U::Waveform,WaveDrawRight,370,78,260,66,"",U::InsetFrame});
	key(WaveCopyLeft,"<COPY",272,78,49);
	key(WaveCopyRight,"COPY>",321,78,49);
	key(WaveExchange,"<EXCHANGE>",272,89,98);
	key(WaveMix,"<MIX",272,100,48);
	key(WaveAdd,"<ADD",320,100,50);
	key(WaveEditLeft,"<EDIT",272,111,48);
	key(WaveEditRight,"EDIT>",320,111,50);
	key(WaveUndo,"UNDO",272,122,98);
	key(WaveAll,"RANGE ALL",272,133,98);

	text("WF:",10,147,21);
	ui.create({U::Entry,WaveIndex,31,144,32,11,"",U::InsetFrame});
	value(WaveHex,63,144,24);
	key(WavePrev,"-",87,144,20);
	key(WaveNext,"+",107,144,20);
	text("/",127,146,12,7);
	value(WaveCount,139,144,28);
	text("LEN:",167,147,31);
	ui.create({U::Entry,WaveLength,198,144,32,11,"",U::InsetFrame});
	key(WaveShorter,"-",230,144,20);
	key(WaveLonger,"+",250,144,20);
	key(WavePixel,"PIXEL",272,144,44);
	key(WaveLine,"LINE",316,144,38);
	key(WaveBlend,"MIX",354,144,34);
	text("ADD:",8,158,30);
	text("DEL:",8,169,30);
	key(WaveInsert,"HERE",38,155,42);
	key(WaveAppend,"LAST",80,155,42);
	key(WaveDelete,"HERE",38,166,42);
	key(WaveDropLast,"LAST",80,166,42);
	text("RNG:",123,158,29);
	key(WaveCut,"CUT",152,155,32);
	key(WaveCopy,"COPY",184,155,40);
	key(WavePaste,"PASTE",224,155,46);
	key(WaveClear,"CLR",270,155,30);
	key(WaveDouble,"DBL",300,155,30);
	key(WaveReverse,"REV",330,155,30);
	key(WaveRotateLeft,"<",360,155,14);
	key(WaveRotateRight,">",374,155,14);
	text("TRANSFORM:",123,169,71);
	key(WaveMark,"START",194,166,50);
	key(WaveTransform,"DO!!",244,166,56);
	text("STRETCH:",9,180,60);
	text("VOL.CHG.:",7,190,62);
	ui.create({U::Entry,WaveStretch,69,177,39,10,"",U::RaisedFrame});
	ui.create({U::Entry,WaveVolume,69,187,39,10,"",U::RaisedFrame});
	key(WaveFirst,"<",108,177,14,20);
	key(WaveMiddle,"+",122,177,14,20);
	key(WaveLast,">",136,177,14,20);
	key(WaveSine,"SIN",150,177,40,10);
	key(WaveDown,"RMP-",190,177,40,10);
	key(WaveTriangle,"TRI",150,187,40,10);
	key(WaveUp,"RMP+",190,187,40,10);
	key(WaveSquare,"SQR",230,177,40,10);
	key(WaveNoise,"NOIS",270,177,40,10);
	key(WaveZero,"CLR",230,187,40,10);
	key(WaveReset,"ALL",270,187,40,10);
	text("SPEED:",330,168,45);
	text("VOL",316,177,30);
	text("WF",316,188,30);
	key(SynthVolSpeed,"",346,174,20,11,0);
	key(SynthWaveSpeed,"",346,185,20,11,0);
	key(SynthFaster,"",366,174,20,11,U::Up);
	key(SynthSlower,"",366,185,20,11,U::Down);
	// The columns show the same six addresses in decimal, hexadecimal,
	// volume and waveform order. The current row is the third.
	auto column=[&](int c,int x,int w) {
		ui.create({U::List,SynthCell+c*6,x,146,w,50,"",U::InsetFrame});
	};
	column(0,394,28);
	column(1,423,20);
	column(2,444,36);
	column(3,481,36);
	key(SynthUp,"",517,146,12,25,U::Up);
	key(SynthDown,"",517,171,12,25,U::Down);
	key(SynthInsert,"INS",530,146,32);
	key(SynthDelete,"DEL",562,146,32);
	key(SynthTransition,"G.TRN",594,146,36);
	text("RANGE START",536,161,90);
	text("RANGE END",536,179,76);
	value(WaveStart,539,167,32);
	value(WaveEnd,539,185,32);
	key(WaveStartDown,"-",571,167,20);
	key(WaveStartUp,"+",591,167,20);
	key(WaveEndDown,"-",571,185,20);
	key(WaveEndUp,"+",591,185,20);
}

// Six rows centred on the third address, as in hunk 30+$e82.
// Use the spare column for navigation and the lower rows for entry.
void MEDTableDialog::build(TrackerUI &ui,Part part)
{
	using U=TrackerUI;
	int x=8,y=19;
	auto row=[&]() { ui.create({U::Panel,None,8,y,292,14,"",0}); };
	auto end=[&]() { ui.endPanel(); x=8; y+=15; };
	auto item=[&](Action a,int w,const char *label) {
		const auto kind=a==None || a==SynthTableStatus || a==SynthBankInfo ||
		                a==SynthWaveNumber || a==WaveStart || a==WaveEnd ? U::Label : U::Button;
		ui.create({kind,a,x,y,w,14,label,0});
		x+=w+2;
	};
	if (part==Common) {
		row();
#ifdef SYNTH
		item(SynthTableStatus,158,"");
		item(SynthWavePage,58,"Wave");
		item(SynthEditor,72,"Program");
#else
		item(SynthTableStatus,232,"");
		item(SynthWavePage,58,"Wave");
#endif
		end();
		return;
	}
	y+=15;
	if (part==Wave) {
		row();
		item(WavePrev,24,"<"); item(SynthWaveNumber,72,""); item(WaveNext,24,">");
		item(WaveEditLeft,54,"Live"); item(WaveEditRight,54,"Work"); item(SynthBankPage,54,"Bank");
		end();
		ui.create({U::Panel,None,8,y,292,64,"",0});
		ui.create({U::Waveform,SynthWaveGraph,26,y,256,64,"",0});
		ui.endPanel();
		y+=66;
		row();
		item(WaveStartDown,24,"-"); item(WaveStart,68,""); item(WaveStartUp,24,"+");
		item(WaveEndDown,24,"-"); item(WaveEnd,68,""); item(WaveEndUp,24,"+");
		item(WaveAll,48,"All");
		end();
		row();
		item(WavePixel,46,"Pixel"); item(WaveLine,42,"Line"); item(WaveBlend,46,"Blend");
		item(WaveUndo,44,"Undo"); item(WaveFirst,34,"|<"); item(WaveMiddle,34,"Mid"); item(WaveLast,34,">|");
		end();
		row();
		item(WaveCopyRight,88,"Live>Work"); item(WaveCopyLeft,88,"Work>Live");
		item(WaveExchange,40,"Swap"); item(WaveMix,34,"Mix"); item(WaveAdd,34,"Add");
		end();
		row();
		item(WaveCut,32,"Cut"); item(WaveCopy,40,"Copy"); item(WavePaste,46,"Paste");
		item(WaveClear,46,"Clear"); item(WaveDouble,32,"Dbl"); item(WaveReverse,32,"Rev");
		item(WaveRotateLeft,25,"<<"); item(WaveRotateRight,25,">>");
		end();
		row();
		item(WaveSine,36,"Sin"); item(WaveDown,46,"Ramp-"); item(WaveTriangle,36,"Tri");
		item(WaveUp,46,"Ramp+"); item(WaveSquare,36,"Sqr"); item(WaveNoise,46,"Noise"); item(WaveZero,34,"Zero");
		end();
		return;
	}
	if (part==Bank) {
		row();
		item(SynthBankInfo,292,"");
		end();
		auto fieldRow=[&](Action id,Action apply,const char *label,const char *initial) {
			row();
			item(None,154,label);
			ui.create({U::Entry,id,x,y,64,14,initial,0});
			x+=66;
			item(apply,70,"Set");
			end();
		};
		fieldRow(WaveIndex,SynthSelectWave,"Wave number","0");
		fieldRow(WaveLength,SynthSetLength,"Length in bytes","0");
		row();
		item(WaveShorter,145,"Shorten by 2"); item(WaveLonger,145,"Extend by 2");
		end();
		row();
		item(WaveInsert,145,"Insert here"); item(WaveAppend,145,"Append");
		end();
		row();
		item(WaveDelete,145,"Delete here"); item(WaveDropLast,145,"Delete last");
		end();
		row();
		item(WaveMark,145,"Mark start"); item(WaveTransform,145,"Transform");
		end();
		fieldRow(WaveVolume,SynthSetVolume,"Range volume %","100");
		fieldRow(WaveStretch,SynthSetStretch,"Stretch by","0");
		row();
		item(WaveReset,292,"Reset waves and tables...");
		end();
		return;
	}
	const int widths[]={46,42,58,58};
	const char *headers[]={"Dec","Hex","Volume","Wave"};
	row();
	for (int c=0;c<4;++c) item(None,widths[c],headers[c]);
	item(ToggleEntry,80,"Edit");
	end();
	const Action actions[]={SynthUp,SynthDown,SynthInsert,SynthDelete,SynthTransition,SynthNumeric};
	const char *names[]={"Up","Down","Insert","Delete","G.TRN","Zero"};
	for (int i=0;i<6;++i) {
		row();
		for (int c=0;c<4;++c) item(Action(SynthCell+c*6+i),widths[c],"");
		item(actions[i],80,names[i]);
		end();
	}
	row();
	item(None,48,"Speed");
	item(SynthVolSpeed,76,"");
	item(SynthWaveSpeed,76,"");
	item(SynthSlower,42,"-");
	item(SynthFaster,42,"+");
	end();
	row();
	item(SynthLeft,40,"<");
	item(SynthCommand,62,"Cmd");
	item(SynthHigh,70,"High");
	item(SynthLow,70,"Low");
	item(SynthRight,40,">");
	end();
	for (int i=0;i<16;++i) {
		if (!(i%8)) row();
		item(Action(SynthDigit+i),34,"");
		if (i%8==7) end();
	}
}

// SMPED. The v4 hunk 9+$134c records describe inclusive button interiors.
// The bevel adds two columns and one row on each side. The numeric
// Intuition gadgets start at +$147c. Keep the 64-line trace independent.
void MEDSampleDialog::build(TrackerUI &ui,Part part)
{
	using U=TrackerUI;
	int x=8,y=30;
	auto row=[&]() { ui.create({U::Panel,None,8,y,292,15,"",0}); };
	auto end=[&]() { ui.endPanel(); y+=16; x=8; };
	auto key=[&](Action a,int w,const char *label) {
		ui.create({U::Button,a,x,y,w,15,label,0});
		x+=w+1;
	};
	auto field=[&](Action a,int w,const char *label,int caption) {
		ui.create({U::Label,None,x,y,caption,15,label,0});
		x+=caption;
		ui.create({U::Entry,a,x,y,w,15,"",0});
		x+=w+3;
	};
	if (part==Common) {
		ui.create({U::Panel,None,8,17,292,12,"",0});
		ui.create({U::Label,PCMStatus,8,17,292,12,"",0});
		ui.endPanel();
		row();
		field(PCMLength,68,"Size",44);
		key(PCMResize,74,"Resize");
		key(PCMPlayRange,50,"Play");
		key(PCMWavePage,51,"Wave");
		end();
		row();
		field(PCMStart,68,"Start",44);
		field(PCMEnd,68,"End",32);
		key(PCMRangeAll,74,"All");
		end();
		row();
		key(PCMUndo,45,"Undo");
		key(PCMRedo,45,"Redo");
		key(PCMReverse,67,"Reverse");
		key(PCMMonitor,68,"Monitor");
		key(PCMRecord,62,"Record");
		end();
		row();
		key(PCMCut,38,"Cut");
		key(PCMCopy,43,"Copy");
		key(PCMPaste,50,"Paste");
		key(PCMMix,37,"Mix");
#ifdef SYNTH
		key(PCMDiscard,72,"Clr clip");
		key(PCMToSynth,47,"R>SY");
#else
		key(PCMDiscard,120,"Clear clip");
#endif
		end();
		row();
		key(PCMClear,55,"Clear");
		key(PCMDelete,57,"Delete");
		key(PCMLoopRange,88,"Set loop");
		key(PCMFromLoop,89,"Get loop");
		end();
		row();
		key(PCMLoop,53,"Loop");
		key(PCMLoopStart,52,"Start");
		key(PCMLoopEnd,41,"End");
		key(PCMLoopDec,31,"<");
		key(PCMLoopInc,31,">");
		key(PCMPrevZero,39,"<0");
		key(PCMNextZero,39,"0>");
		end();
		return;
	}
	// The two lower pages share the space below the loop controls.
	y+=6*16;
	if (part==Wave) {
		ui.create({U::Panel,None,8,y,292,64,"",0});
		ui.create({U::Waveform,PCMGraph,10,y,GraphWidth,64,"",0});
		ui.endPanel();
		y+=65;
		row();
		key(PCMPlayDisplay,45,"Hear");
		key(PCMShowRange,48,"Range");
		key(PCMShowAll,43,"Full");
		key(PCMZoomIn,29,"+");
		key(PCMZoomOut,29,"-");
		key(PCMDots,45,"Dots");
		key(PCMFreehand,47,"Draw");
		end();
		return;
	}
	row();
	field(PCMPitch,36,"Pitch",44);
	key(PCMPickPitch,36,"---");
	field(PCMDestination,36,"Dest",37);
	key(PCMPickDestination,36,"---");
	key(PCMChangeRate,59,"Rate");
	end();
	row();
	key(PCMOctaveUp,62,"+ Oct");
	key(PCMOctaveDown,62,"- Oct");
	field(PCMNoiseLevel,44,"Level",46);
	key(PCMNoise,73,"Noise");
	end();
	row();
	field(PCMGain,45,"Gain %",54);
	field(PCMGainEnd,45,"to",24);
	key(PCMVolume,118,"Apply gain");
	end();
	row();
	field(PCMDepth,44,"Depth",46);
	field(PCMPhase,44,"Phase",46);
	key(PCMFilter,52,"Filt");
	key(PCMBoost,53,"Boost");
	end();
	row();
	field(PCMDelay,51,"Delay",45);
	field(PCMDecay,36,"Dec",30);
	field(PCMEchoCount,36,"N",16);
	key(PCMEcho,69,"Echo");
	end();
}

void buildMEDSampleLayout(TrackerUI &ui)
{
	using U=TrackerUI;
	auto key=[&](Action a,int x,int y,int width,const char *label) {
		ui.create({U::Button,a,x-2,y-1,width+4,11,label,U::ClassicBevel|U::Compact|U::Proportional});
	};
	auto text=[&](int x,int y,int w,const char *label) {
		ui.create({U::Label,None,x,y,w,9,label,U::ClassicCaption|U::Proportional});
	};
	auto number=[&](Action a,int x,int y,int width) {
		ui.create({U::Entry,a,x-2,y-1,width+4,10,"",U::ClassicBevel|U::RaisedFrame});
	};
	ui.create({U::Waveform,PCMGraph,0,77,640,64,"",0});
	text(6,143,68,"BUFF SIZE:");
	number(PCMLength,76,144,56);
	text(6,154,68,"RNG START:");
	number(PCMStart,76,155,56);
	text(6,165,68,"RNG END:");
	number(PCMEnd,76,166,56);
	key(PCMPlayDisplay,136,143,88,"PLAY DISPLAY");
	key(PCMPlayRange,228,143,88,"PLAY RANGE");
	key(PCMShowRange,136,154,88,"SHOW RANGE");
	key(PCMShowAll,228,154,88,"SHOW ALL");
	key(PCMZoomIn,136,165,88,"ZOOM IN");
	key(PCMZoomOut,228,165,88,"ZOOM OUT");
	key(PCMClear,8,176,60,"CLEAR");
	key(PCMDelete,72,176,60,"DEL");
	key(PCMRangeAll,136,176,60,"RANGE ALL");
	key(PCMCut,8,187,60,"CUT");
	key(PCMCopy,72,187,60,"COPY");
	key(PCMPaste,136,187,60,"PASTE");
	key(PCMFilter,200,176,26,"FILT");
	key(PCMBoost,230,176,38,"BOOST");
	key(PCMNoise,200,187,50,"NOISE");
	number(PCMNoiseLevel,254,188,32);
	number(PCMDepth,272,177,32);
	number(PCMPhase,308,177,32);
	key(PCMFreehand,320,165,58,"FREEHAND");
	key(PCMVolume,382,165,50,"CH.VOL.");
	number(PCMGain,433,166,32);
	text(468,165,16,">");
	number(PCMGainEnd,486,166,32);
	key(PCMDiscard,419,154,39,"DEL CB");
	key(PCMMix,492,154,26,"MIX");
	key(PCMEcho,290,187,40,"ECHO");
	text(334,187,30,"RATE:");
	number(PCMDelay,367,188,40);
	text(410,187,32,"DECR:");
	number(PCMDecay,444,188,32);
	text(478,187,14,"N:");
	number(PCMEchoCount,494,188,24);
	key(PCMReverse,462,154,26,"REV");
	key(PCMLoop,344,176,64,"LOOP ON");
	key(PCMLoopStart,412,176,12,"S");
	key(PCMLoopEnd,428,176,10,"E");
	key(PCMLoopDec,442,176,10,"<");
	key(PCMLoopInc,456,176,10,">");
	key(PCMPrevZero,470,176,22,"<0");
	key(PCMNextZero,496,176,22,"0>");
	text(522,143,32,"PITCH");
	text(522,154,32,"DEST");
	number(PCMPitch,556,144,40);
	number(PCMDestination,556,155,40);
	key(PCMPickPitch,600,143,28,"---");
	key(PCMPickDestination,600,154,28,"---");
	key(PCMChangeRate,524,165,112,"CHANGE RATE");
	key(PCMOctaveUp,524,176,54,"+ OCT");
	key(PCMOctaveDown,582,176,54,"- OCT");
	key(PCMLoopRange,524,187,25,"SET");
	key(PCMFromLoop,553,187,25,"GET");
	key(PCMDots,582,187,54,"D.PIXELS");
	// The v4 copy-buffer slots also accommodate the tracker file commands.
	key(PCMUndo,320,143,27,"UNDO");
	key(PCMRedo,351,143,27,"REDO");
	key(PCMLoad,320,154,27,"LOAD");
	key(PCMSave,351,154,27,"SAVE");
	key(PCMMonitor,382,143,66,"MONITOR");
	key(PCMRecord,452,143,66,"RECORD");
	key(PCMToSynth,382,154,33,"R>SY");
}
