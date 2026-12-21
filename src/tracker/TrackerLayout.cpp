#include "TrackerUI.h"
#include "ControlIDs.h"

TrackerSection trackerSectionFor(int control)
{
	switch (control) {
	case MAINMENU_CONFIG: return TrackerSection::Configuration;
	case MAINMENU_HELP: return TrackerSection::Help;
	case MAINMENU_INSEDIT: return TrackerSection::Instrument;
	case MAINMENU_SMPEDIT: return TrackerSection::Sample;
	default: return TrackerSection::None;
	}
}

// Main editor layout. The compact and classic MilkyTracker settings apply
// equally to every backend. Glyphs are translated by the receiving toolkit.
namespace {
class EditorLayout
{
	using U=TrackerUI;
	TrackerUI &ui;
	const int width, height;
	const bool classic;
	int left, top;

	void panel(int id,int x,int y,int w,int h)
	{
		left=x;
		top=y;
		ui.create({U::Panel,id,x,y,w,h,"",0});
	}
	void key(int id,int x,int y,int w,int h,const char *label,unsigned style=0)
	{
		ui.create({U::Button,id,left+x,top+y,w,h,label,style});
	}
	void text(int id,int x,int y,int w,const char *value="",unsigned style=0)
	{
		ui.create({U::Label,id,left+x,top+y,w,8,value,style});
	}
	void pair(int plus,int minus,int x,int y,int w,int w2)
	{
		key(plus,x,y,w,11,"+");
		key(minus,x+w+1,y,w2,11,"-");
	}
	void title()
	{
		panel(CONTAINER_ABOUT,classic?114:0,0,classic?206:320,24);
		ui.create({U::List,LISTBOX_SONGTITLE,116,10,202,12,"",0});
		text(STATICTEXT_ABOUT_TIME,118-left,13,142);
		key(BUTTON_ABOUT_ESTIMATESONGLENGTH,268-left,12,48,9,"estimate",U::Tiny);
		ui.create({U::Peak,PEAKLEVEL_CONTROL,116,10,202,12,"",0});
		if (!classic) text(0,4,14,106,"patterns",U::Caption|U::Tiny);
		text(STATICTEXT_ABOUT_HEADING,116-left,3,56,"Song title:",U::Caption|U::Tiny);
		const unsigned tab=U::Flat|U::Toggle|U::Tiny;
		key(BUTTON_ABOUT_FOLLOWSONG,269-left,1,12,9,"F",tab);
		key(BUTTON_ABOUT_PROSPECTIVE,281-left,1,12,9,"P",tab|U::Selected);
		key(BUTTON_ABOUT_WRAPCURSOR,293-left,1,12,9,"W",tab);
		key(BUTTON_ABOUT_LIVESWITCH,305-left,1,12,9,"L",tab);
		key(BUTTON_ABOUT_SHOWPEAK,235-left,1,30,9,"Peak",tab|U::Caption);
		key(BUTTON_ABOUT_SHOWTIME,205-left,1,30,9,"Time",tab|U::Caption);
		key(BUTTON_ABOUT_SHOWTITLE,175-left,1,30,9,"Title",tab|U::Caption);
		ui.endPanel();
	}
	void orders()
	{
		panel(CONTAINER_ORDERLIST,0,classic?0:24,114,64);
		key(BUTTON_ORDERLIST_EXTENT,56,2,19,10,"=",U::Flat|U::Caption);
		key(BUTTON_ORDERLIST_SEQENTRY,56,14,18,11,classic?"Seq":"Add",U::Tiny|U::Compact);
		key(BUTTON_ORDERLIST_CLNENTRY,56,26,18,11,classic?"Cln":"Dup",U::Tiny|U::Compact);
		key(BUTTON_ORDERLIST_INSERT,78,2,33,11,classic?"Ins.":"Add",classic?0:U::Tiny);
		pair(BUTTON_ORDERLIST_NEXT,BUTTON_ORDERLIST_PREVIOUS,78,14,16,16);
		key(BUTTON_ORDERLIST_DELETE,78,26,33,11,"Del",classic?0:U::Tiny);
		pair(BUTTON_ORDERLIST_SONGLENGTH_PLUS,BUTTON_ORDERLIST_SONGLENGTH_MINUS,78,38,16,16);
		pair(BUTTON_ORDERLIST_REPEAT_PLUS,BUTTON_ORDERLIST_REPEAT_MINUS,78,50,16,16);
		text(0,2,40,52,"Length",U::Caption);
		text(1,56,52,32,classic?"Len.":"",U::Caption|U::Hidden);
		text(STATICTEXT_ORDERLIST_SONGLENGTH,58,40,20,"",classic?0:U::Hidden);
		text(2,2,52,52,"Repeat",U::Caption);
		text(STATICTEXT_ORDERLIST_REPEAT,58,52,20);
		ui.create({U::List,LISTBOX_ORDERLIST,2,top+2,51,36,"",0});
		ui.endPanel();
	}
	void speed()
	{
		panel(CONTAINER_SPEED,114,24,97,classic?40:64);
		unsigned label=U::Caption|(classic?0:U::Tiny);
		int y=classic?4:5;
		text(STATICTEXT_SPEED_BPM_DESC,2,y,27,classic?"BPM":" BPM",label);
		text(STATICTEXT_SPEED_BPM,29,4,26);
		unsigned hidden=classic?U::Hidden:0;
		int oct=classic?0:36;
		text(STATICTEXT_SPEED_OCTAVE_DESC,2,y+oct,34,classic?"Oct":" Oct",label|hidden);
		text(STATICTEXT_SPEED_OCTAVE,37,4+oct,18,"",hidden);
		text(STATICTEXT_SPEED_SPEED_DESC,2,y+12,34,classic?"Spd":" TPB",label);
		text(STATICTEXT_SPEED_SPEED,37,16,18);
		text(STATICTEXT_SPEED_PATTERNADD_DESC,2,y+24,34,classic?"Add":" Step",label);
		text(STATICTEXT_SPEED_PATTERNADD,37,28,18);
		text(STATICTEXT_SPEED_MAINVOL_DESC,2,y+24,60,classic?"Mainvol":" Mainvolume",label|U::Hidden);
		text(STATICTEXT_SPEED_MAINVOL,63,28,22,"xx",U::Hidden);
		pair(BUTTON_BPM_PLUS,BUTTON_BPM_MINUS,56,2,14,13);
		key(BUTTON_OCTAVE_PLUS,56,2+oct,14,11,"+",hidden);
		key(BUTTON_OCTAVE_MINUS,71,2+oct,13,11,"-",hidden);
		pair(BUTTON_SPEED_PLUS,BUTTON_SPEED_MINUS,56,14,14,13);
		pair(BUTTON_ADD_PLUS,BUTTON_ADD_MINUS,56,26,14,13);
		if (classic) key(BUTTON_SPEEDCONTAINERFLIP,85,1,10,37,"Flip",U::Flat|U::Caption|U::Vertical);
		ui.endPanel();

		panel(CONTAINER_PATTERN,211,24,109,classic?40:64);
		y=classic?4:6;
		text(0,2,y,48,classic?"Patn.":" Pattern",label);
		text(STATICTEXT_PATTERN_INDEX,52,4,20,"",classic?0:U::Highlight);
		text(0,2,y+12,40,classic?"Len.":" Rows",label);
		text(STATICTEXT_PATTERN_LENGTH,44,16,28);
		pair(BUTTON_PATTERN_PLUS,BUTTON_PATTERN_MINUS,72,2,16,17);
		pair(BUTTON_PATTERN_SIZE_PLUS,BUTTON_PATTERN_SIZE_MINUS,72,14,16,17);
		key(BUTTON_PATTERN_EXPAND,classic?3:72,26,classic?51:16,11,classic?"Expand":"*");
		key(BUTTON_PATTERN_SHRINK,classic?55:89,26,classic?51:17,11,classic?"Shrink":"/");
		ui.endPanel();
	}

	void transport()
	{
		panel(CONTAINER_MENU,0,classic?64:88,320,classic?54:26);
		const char *labels[]={"Zap","Load","Save","Disk Op.","Smp. Ed.","Ins. Ed.","Adv. Edit","Transpose",
		                      "About","Optimize","Options","Config","Play Sng","Pat","Stop"};
		// Hidden commands remain addressable by shortcuts in compact mode.
		for (int i=0;i<15;++i) {
			int id=BUTTON_MENU_ITEM_0+i;
			if (!classic && (id==MAINMENU_LOAD || id==MAINMENU_INSEDIT || id==MAINMENU_SMPEDIT ||
			    id==MAINMENU_CONFIG || i>=12)) continue;
			key(id,4+78*(i%4),3+12*(i/4),i==13?37:(i==2||i==14?38:77),11,labels[i],classic?0:U::Hidden);
		}
		unsigned hidden=classic?0:U::Hidden;
		key(MAINMENU_SAVEAS,199,3,38,11,"As...",hidden);
		key(BUTTON_MENU_ITEM_ADDCHANNELS,238,39,37,11,"Add",hidden);
		key(BUTTON_MENU_ITEM_SUBCHANNELS,276,39,39,11,"Sub",hidden);
		key(MAINMENU_PLAY_POSITION,120,39,39,11,"Pos",hidden);
		if (classic) key(MAINMENU_EDIT,199,39,38,11,"Rec",U::Toggle);
		else {
			key(BUTTON_ABOUT_FOLLOWSONG,1,0,14,28,"F");
			key(MAINMENU_PLAY_SONG,16,0,29,28,">",U::Accent);
			key(MAINMENU_PLAY_PATTERN,46,0,29,28,">|",U::Accent);
			key(MAINMENU_STOP,76,0,29,28,"[]",U::Accent);
			key(MAINMENU_EDIT,106,0,14,28,"R",U::Toggle);
			key(MAINMENU_LOAD,121,0,44,28,"file");
			key(MAINMENU_INSEDIT,166,0,52,28,"instr");
			key(MAINMENU_SMPEDIT,219,0,60,28,"sample");
			key(MAINMENU_CONFIG,280,0,39,14,"config",U::Tiny);
			key(MAINMENU_HELP,280,14,39,14,"Help",U::Tiny);
		}
		ui.endPanel();
	}
	void lists()
	{
		int size=(width-320)/2-4;
		if (size>236) size=236;
		int h=classic?118:120;
		panel(CONTAINER_INSTRUMENTLIST,320,0,width-320,h);
		int w=width<800?28:92;
		key(BUTTON_INSTRUMENT,2,2,w,12,width<800?"Ins":"Instruments",U::Caption|U::Selected|U::Flat|U::Toggle);
		key(BUTTON_INSTRUMENTS_PLUS,w+4,3,15,10,"+");
		key(BUTTON_INSTRUMENTS_MINUS,w+20,3,15,10,"-");
		key(BUTTON_INSTRUMENTS_ROUNDROBIN,w+36,3,15,10,"%",U::Tiny);
		key(BUTTON_INSTRUMENT_MAGIC,w+52,3,15,10,"M",U::Tiny|U::Hidden);
		key(BUTTON_INSTRUMENTEDITOR_CLEAR,size-92,3,30,10,"Zap",U::Tiny);
		key(BUTTON_INSTRUMENTEDITOR_LOAD,size-61,3,30,10,"Load",U::Tiny);
		key(BUTTON_INSTRUMENTEDITOR_SAVE,size-30,3,30,10,"Save",U::Tiny);
		ui.create({U::List,LISTBOX_INSTRUMENTS,322,15,size,h-18,"",0});
		key(BUTTON_SAMPLE_EDIT_CLEAR,2*size+4-92,3,30,10,"Clear",U::Tiny);
		key(BUTTON_SAMPLE_LOAD,2*size+4-61,3,30,10,"Load",U::Tiny);
		key(BUTTON_SAMPLE_SAVE,2*size+4-30,3,30,10,"Save",U::Tiny);
		text(STATICTEXT_SAMPLEHEADER,size+7,4,56,"Samples",U::Caption);
		ui.create({U::List,LISTBOX_SAMPLES,326+size,15,size,h-18,"",0});
		ui.endPanel();
	}
public:
	EditorLayout(U &backend,int w,int h,bool c):ui(backend),width(w),height(h),classic(c) {}
	void build(int scopeHeight)
	{
		title();
		orders();
		speed();
		transport();
		lists();
		if (scopeHeight>0) ui.create({U::Scopes,SCOPES_CONTROL,0,118,width,scopeHeight,"",0});
		panel(CONTAINER_OPENREMOVETABS,0,height-16,32,16);
		key(BUTTON_TAB_OPEN,1,1,14,14,"+",U::Flat);
		key(BUTTON_TAB_CLOSE,16,1,14,14,"-",U::Flat);
		ui.endPanel();
		ui.create({U::Tabs,TABHEADER_CONTROL,32,height-16,width-32,16,"",0});
		ui.create({U::Pattern,PATTERN_EDITOR,0,118+scopeHeight,width,height-118-scopeHeight,"",0});
	}
};
}

void buildTrackerLayout(TrackerUI &ui,int width,int height,bool classic,int scopeHeight)
{
	EditorLayout(ui,width,height,classic).build(scopeHeight);
}
