// The shared layout must be usable without linking either UI toolkit.
#include "TrackerUI.h"
#include "ControlIDs.h"
#include "amiga/ClassicGrid.h"
#include <cstdio>
#include <vector>

class LayoutRecorder : public TrackerUI
{
	std::vector<Item> items;
	bool panel=false;
public:
	bool valid=true;
	void create(const Item &item) override
	{
		if (item.kind==Panel) {
			if (panel) valid=false;
			panel=true;
		}
		if (item.width<=0 || item.height<=0 || item.x<0 || item.y<0 ||
		    item.x+item.width>640 || item.y+item.height>480) valid=false;
		if (!(item.style&Hidden)) items.push_back(item);
	}
	void endPanel() override
	{
		if (!panel) valid=false;
		panel=false;
	}
	const Item *find(int id,Kind kind) const
	{
		for (const Item &item:items)
			if (item.id==id && item.kind==kind) return &item;
		return nullptr;
	}
	bool checkSmall() const
	{
		if (!valid || panel || find(TABHEADER_CONTROL,Tabs)) return false;
		for (const auto &i:items)
			if (i.x+i.width>320 || i.y+i.height>240) return false;
		for (int i=0;i<5;++i) {
			auto page=find(BUTTON_0+i,Button);
			if (!page || page->y!=225) return false;
		}
		auto grid=find(PATTERN_EDITOR,Pattern);
		auto keyboard=find(CONTAINER_INPUTDEFAULT,InputPanel);
		auto scopes=find(SCOPES_CONTROL,Scopes);
		auto menu=find(CONTAINER_MENU,Panel);
		return checkPanels() && grid && keyboard && scopes && menu && grid->y==0 && grid->width==320 &&
		       grid->height==keyboard->y && keyboard->y+keyboard->height==menu->y &&
		       menu->y==160 && scopes->y==menu->y && find(PIANO_CONTROL,Piano) &&
		       find(MAINMENU_ADVEDIT,Button) && find(MAINMENU_TRANSPOSE,Button) && find(MAINMENU_OPTIMIZE,Button) &&
		       find(MAINMENU_CONFIG,Button) && find(MAINMENU_INSEDIT,Button) && find(MAINMENU_SMPEDIT,Button);
	}
	bool checkPanels() const
	{
		const auto *orders=find(LISTBOX_ORDERLIST,List);
		const auto *repeat=find(BUTTON_ORDERLIST_REPEAT_PLUS,Button);
		const auto *speed=find(BUTTON_BPM_PLUS,Button);
		const auto *step=find(BUTTON_ADD_PLUS,Button);
		if (!orders || !repeat || !speed || !step || !find(BUTTON_ORDERLIST_EXTENT,Button) ||
		    !find(BUTTON_SPEEDCONTAINERFLIP,Button) || !find(BUTTON_ABOUT_ESTIMATESONGLENGTH,Button) ||
		    !find(PEAKLEVEL_CONTROL,Peak)) return false;
		TrackerPanelState alternate;
		alternate.extendedOrders=alternate.flippedSpeed=true;
		return orders->height==36 &&
		       alternate.resolve(CONTAINER_ORDERLIST,*orders).height==60 &&
		       (alternate.resolve(CONTAINER_ORDERLIST,*repeat).style&Hidden) &&
		       (alternate.resolve(CONTAINER_SPEED,*speed).style&Hidden) &&
		       alternate.resolve(CONTAINER_SPEED,*step).y==step->y-12 &&
		       TrackerPanelState().resolve(CONTAINER_SPEED,*step).y==step->y;
	}
	bool check(bool classic,int scopeHeight) const
	{
		if (!valid || panel || (classic && !checkPanels())) return false;
		for (int id:{MAINMENU_PLAY_SONG,MAINMENU_PLAY_PATTERN,MAINMENU_STOP,MAINMENU_EDIT,
		             MAINMENU_LOAD,MAINMENU_CONFIG,MAINMENU_INSEDIT,MAINMENU_SMPEDIT,
		             BUTTON_SAMPLE_LOAD,BUTTON_SAMPLE_SAVE,BUTTON_SAMPLE_EDIT_CLEAR})
			if (!find(id,Button)) return false;
		if (!classic && !find(MAINMENU_HELP,Button)) return false;
		for (int id:{LISTBOX_ORDERLIST,LISTBOX_SONGTITLE,LISTBOX_INSTRUMENTS,LISTBOX_SAMPLES})
			if (!find(id,List)) return false;
		const Item *menu=find(CONTAINER_MENU,Panel);
		const Item *orders=find(CONTAINER_ORDERLIST,Panel);
		const Item *scopes=find(SCOPES_CONTROL,Scopes);
		const Item *pattern=find(PATTERN_EDITOR,Pattern);
		return menu && menu->y==(classic?64:88) && orders && orders->y==(classic?0:24) &&
		       (scopeHeight ? scopes && scopes->height==scopeHeight : !scopes) &&
		       pattern && pattern->y==118+scopeHeight && pattern->y+pattern->height==480;
	}
};

static bool checkClassicGrid()
{
	using MUIInterface::ClassicGrid;
	if (ClassicGrid::Top+ClassicGrid::Height!=197 ||
	    ClassicGrid::Top+ClassicGrid::CursorTop!=131 ||
	    ClassicGrid::Top+ClassicGrid::CursorBottom!=141) return false;
	for (int tracks : {12,16,24,32}) {
		ClassicGrid grid(tracks,true);
		if (grid.columns!=8 || grid.bank(7)!=0 || grid.bank(8)!=8 ||
		    grid.bank(tracks-1)!=(tracks-1)/8*8) return false;
		const int remaining=tracks-grid.bank(tracks-1);
		if (grid.hit(grid.left(remaining-1),0,remaining)!=remaining-1 ||
		    grid.hit(grid.left(remaining),0,remaining)!=-1) return false;
	}
	for (int tracks : {4,8,12,16}) {
		ClassicGrid grid(tracks);
		const int origin=tracks==4 ? 64 : tracks==8 ? 32 : 16;
		const int stride=tracks==4 ? 144 : tracks==8 ? 72 : 36;
		if (grid.hit(origin-1,0,tracks)!=-1 || grid.hit(origin,120,tracks)!=-1 ||
		    grid.hit(origin+stride*tracks,0,tracks)!=-1) return false;
		for (int c=0;c<tracks;++c) {
			if (grid.left(c)!=origin+c*stride ||
			    grid.label(c)!=2*origin-8+c*stride ||
			    grid.meter(c)!=(tracks==4 ? 150 : tracks==8 ? 67 : 33)+c*stride ||
			    grid.divider(c)!=origin+c*stride-1) return false;
			for (int r=0;r<15;++r) {
				int index=r*grid.columns+c;
				if (grid.hit(grid.left(c),r*8,tracks)!=index ||
				    grid.hit(grid.left(c)+stride-1,r*8+7,tracks)!=index) return false;
			}
		}
	}
	return ClassicGrid::instrumentDigit(31)=='V' && ClassicGrid::instrumentDigit(32)=='0';
}

int main()
{
	if (!checkClassicGrid()) {
		std::fprintf(stderr,"Invalid classic grid geometry or hit testing\n");
		return 1;
	}
	if (trackerSectionFor(MAINMENU_CONFIG)!=TrackerSection::Configuration ||
	    trackerSectionFor(MAINMENU_HELP)!=TrackerSection::Help ||
	    trackerSectionFor(MAINMENU_INSEDIT)!=TrackerSection::Instrument ||
	    trackerSectionFor(MAINMENU_SMPEDIT)!=TrackerSection::Sample ||
	    trackerSectionFor(MAINMENU_ADVEDIT)!=TrackerSection::Advanced ||
	    trackerSectionFor(MAINMENU_TRANSPOSE)!=TrackerSection::Transpose ||
	    trackerSectionFor(MAINMENU_OPTIMIZE)!=TrackerSection::Optimize ||
	    trackerSectionFor(BUTTON_SAMPLE_LOAD)!=TrackerSection::None) {
		std::fprintf(stderr,"Incorrect tracker section binding\n");
		return 1;
	}
	for (bool classic:{false,true}) {
		LayoutRecorder ui;
		buildTrackerLayout(ui,320,240,classic,64);
		if (!ui.checkSmall()) {
			std::fprintf(stderr,"Invalid 320x240 layout\n");
			return 1;
		}
	}
	for (bool classic:{false,true}) for (int scopeHeight:{0,48}) {
		LayoutRecorder ui;
		buildTrackerLayout(ui,640,480,classic,scopeHeight);
		if (!ui.check(classic,scopeHeight)) {
			std::fprintf(stderr,"Invalid editor layout (classic=%d, scope height=%d)\n",classic,scopeHeight);
			return 1;
		}
	}
	return 0;
}
