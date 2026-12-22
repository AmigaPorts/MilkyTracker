#ifndef TRACKER_PPUI_MED_PAGE_H
#define TRACKER_PPUI_MED_PAGE_H

#include "MEDPlayLayout.h"
#include "PPUIControlPanel.h"
#include "Container.h"
#include "ListBox.h"
#include <cstdio>
#include <cstring>
#include <vector>

// The screen owns the controls. Keep the entry list so an unfinished edit
// survives refreshes from the player, even inside a nested panel.
struct PPUIMEDPage : PPUIControlPanel {
	PPControl *container;
	std::vector<PPListBox *> fields;
	PPUIMEDPage(PPScreen *screen,PPContainer *host,EventListenerInterface *owner,TrackerActions::Action page,
	             int idBase,const PPColor *color=nullptr)
		:PPUIControlPanel(screen,owner,idBase,color)
	{
		using namespace TrackerActions;
		mount(host);
		create({Panel,PagePanel,8,17,452,47,"",InsetFrame});
		container=panel;
		buildMEDPageLayout(*this,page);
		endPanel();
		if (page==FilePage) {
			find(FileInfo)->enable(false);
#ifndef SYNTH
			find(MessageEditor)->enable(false);
#endif
		}
		if (page==MiscPage) {
			for (int i=AddPaths;i<=WorkbenchClose;++i) find(i)->enable(false);
		}
		if (page==EditPage) {
			for (int i=AuditionRow;i<=AdvanceFieldLeft;++i) find(i)->enable(false);
		}
#ifndef SYNTH
		if (page==InstrumentPage) {
			find(MEDSynth)->enable(false);
			find(MEDHybrid)->enable(false);
		}
#endif
	}
	void create(const Item &item) override
	{
		using namespace TrackerActions;
		PPUIControlPanel::create(item);
		if (item.kind==Entry) fields.push_back(static_cast<PPListBox *>(find(item.id)));
		if (item.kind==Panel && item.id!=PagePanel) buildMEDPageLayout(*this,Action(item.id));
	}
	void put(int id,const char *s)
	{
		auto *field=static_cast<PPListBox *>(find(id));
		if (!field->isEditing() && std::strcmp(field->getItem(0),s)) field->updateItem(0,s);
	}
	void number(int id,int value)
	{
		char s[16];
		std::snprintf(s,sizeof(s),"%d",value);
		put(id,s);
	}
};
#endif
