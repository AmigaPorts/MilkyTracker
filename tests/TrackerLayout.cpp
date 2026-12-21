// The shared layout must be usable without linking either UI toolkit.
#include "TrackerUI.h"
#include "ControlIDs.h"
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
	bool check(bool classic,int scopeHeight) const
	{
		if (!valid || panel) return false;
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

int main()
{
	if (trackerSectionFor(MAINMENU_CONFIG)!=TrackerSection::Configuration ||
	    trackerSectionFor(MAINMENU_HELP)!=TrackerSection::Help ||
	    trackerSectionFor(MAINMENU_INSEDIT)!=TrackerSection::Instrument ||
	    trackerSectionFor(MAINMENU_SMPEDIT)!=TrackerSection::Sample ||
	    trackerSectionFor(BUTTON_SAMPLE_LOAD)!=TrackerSection::None) {
		std::fprintf(stderr,"Incorrect tracker section binding\n");
		return 1;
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
