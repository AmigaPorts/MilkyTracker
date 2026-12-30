#ifndef TRACKER_PPUI_MED_PAGE_H
#define TRACKER_PPUI_MED_PAGE_H

#include "MEDPlayLayout.h"
#include "PPUIControlPanel.h"
#include "Container.h"
#include "Screen.h"
#include "Button.h"
#include "ListBox.h"
#include <cstdio>
#include <cstring>
#include <vector>

// The screen owns the controls. Keep the entry list so an unfinished edit
// survives refreshes from the player, even inside a nested panel.
struct PPUIMEDPage : PPUIControlPanel, TrackerUIEntries {
	PPControl *container;
	TrackerActions::Action tools;
	std::vector<PPListBox *> fields;
	std::vector<PPColor> swatches;
	PPUIMEDPage(PPScreen *screen,PPContainer *host,EventListenerInterface *owner,TrackerActions::Action page,
	             int idBase,const PPColor *color=nullptr,TrackerActions::Action tools=TrackerActions::FileToolGroup)
		:PPUIControlPanel(screen,owner,idBase,color),tools(tools)
	{
		using namespace TrackerActions;
		mount(host);
		create({Panel,PagePanel,8,17,452,47,"",InsetFrame|ClassicBevel});
		container=panel;
		buildMEDPageLayout(*this,page);
		endPanel();
#ifndef SYNTH
		if (page==FilePage && tools==FileToolGroup) find(MessageEditor)->enable(false);
#endif
		if (page==MiscPage) {
			for (int i:{DepthTwo,WorkbenchOpen,WorkbenchClose}) find(i)->enable(false);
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
		if (item.kind==Panel && item.id!=PagePanel) buildMEDPageLayout(*this,item.id==FileToolGroup ? tools : Action(item.id));
	}
	void focusEntry(int id) override
	{
		auto *control=find(id);
		for (auto *field:fields) if (field==control) {
			screen->setFocus(field,false);
			field->placeCursorAtStart();
			screen->paintControl(field);
			return;
		}
	}
	bool editing() const
	{
		for (auto *field:fields) if (field->isEditing()) return true;
		return false;
	}
	void setSwatch(int id,unsigned short rgb) override
	{
		if (swatches.empty()) swatches.resize(8);
		auto &color=swatches[id-TrackerActions::Color0];
		color=PPColor(17*((rgb>>8)&15),17*((rgb>>4)&15),17*(rgb&15));
		static_cast<PPButton *>(find(id))->setColor(color);
	}
	void put(int id,const char *s)
	{
		auto *field=static_cast<PPListBox *>(find(id));
		if (!field->isEditing() && std::strcmp(field->getItem(0),s)) field->updateItem(0,s);
	}
	void setLabel(int id,const char *label) override
	{
		auto *control=find(id);
		for (auto *field:fields) if (control==field) {
			put(id,label);
			return;
		}
		PPUIControlPanel::setLabel(id,label);
	}
	void setValue(int id,int value,int maximum) override
	{
		auto *control=find(id);
		for (auto *field:fields) if (control==field) {
			number(id,value);
			return;
		}
		PPUIControlPanel::setValue(id,value,maximum);
	}
	void number(int id,int value)
	{
		char s[16];
		std::snprintf(s,sizeof(s),"%d",value);
		put(id,s);
	}
};
#endif
