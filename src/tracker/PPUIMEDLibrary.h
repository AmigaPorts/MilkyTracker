#ifndef TRACKER_PPUI_MED_LIBRARY_H
#define TRACKER_PPUI_MED_LIBRARY_H

#include "MEDLibrary.h"
#include "MEDPlayLayout.h"
#include "PPUIMEDBody.h"
#include "Container.h"
#include "ListBox.h"
#include "ListBoxFileBrowser.h"
#include "PPPath.h"
#include "PPSystem.h"
#include "Screen.h"
#include <memory>
#include <sys/stat.h>

class PPUIMEDLibrary : public PPUIMEDBody, public MEDLibrary
{
	PPListBox *names=nullptr,*dirs=nullptr;
	std::string config;
	void showMode()
	{
		using namespace TrackerActions;
		for (Action a:{ForgetName,ForgetDir,ArmDelete}) select(a,armed==a);
	}
public:
	PPUIMEDLibrary(PPScreen *screen,EventListenerInterface *listener,int id,PPControl *grid,const PPColor *color)
		:PPUIMEDBody(screen,listener,id,grid,color,TrackerActions::SampleList)
	{
#ifdef AMIGA_ARCH
		config="S:MED_paths";
		buildMEDLibraryLayout(*this,false,true);
#else
		std::unique_ptr<char[]> path(PPSystemString(System::getConfigFileName()).toASCIIZ());
		config=path.get();
		config.resize(config.find_last_of("/\\")+1);
		config+="MED_paths";
		buildMEDLibraryLayout(*this,false,false);
#endif
		endPanel();
	}
	void create(const Item &item) override
	{
		auto moved=item;
		moved.x+=dx;
		moved.y+=dy;
		if (item.kind==List) {
			auto *list=new PPListBox(base+item.id,screen,owner,PPPoint(moved.x,moved.y),
			                         PPSize(item.width,item.height),true,false,true,false);
			list->setSelectOnScroll(false);
			list->setShowIndex(false);
			list->setAutoHideVScroll(false);
			panel->addControl(list);
			if (item.id==TrackerActions::SelectName) names=list;
			else dirs=list;
		} else PPUIControlPanel::create(moved);
	}
	bool begin()
	{
		bool ok=beginIndex(config.c_str());
		refresh();
		return ok;
	}
	void refresh()
	{
		using namespace TrackerActions;
		dirs->clear();
		names->clear();
		for (const auto &d:paths.dirs) dirs->addItem(d.path.c_str());
		auto *dir=current();
		if (dir) {
			dirs->setSelectedIndex(active,false);
			for (const auto &name:dir->names) names->addItem(name.c_str());
		} else dirs->addItem("No list.");
		if (!dir || dir->names.empty()) names->addItem("No entries.");
		char line[100];
		describe(line);
		setLabel(LibraryStatus,line);
		showMode();
	}
	Action handle(Action a)
	{
		using namespace TrackerActions;
		Action result=choose(a,a==SelectName ? names->getSelectedIndex() : dirs->getSelectedIndex());
		if (a==ForgetName || a==ForgetDir || a==ArmDelete) {
			names->setSelectedIndex(-1,false,false);
			if (current()) dirs->setSelectedIndex(armed==ForgetDir ? -1 : int(active),false,false);
		} else if (result==None) refresh();
		showMode();
		return result;
	}
	bool index(PPListBoxFileBrowser &browser)
	{
		if (!browser.gotoPath(browser.getCurrentPathAsString())) return false;
		auto *dir=paths.addDirectory(browser.getCurrentPathAsASCIIString().getStrBuffer());
		if (!dir) return false;
		active=dir-paths.dirs.data();
		MEDPaths::Directory::Scan scan(*dir);
		for (int i=0;const auto *file=browser.getPathEntry(i);++i) {
			if (!file->isFile()) continue;
			std::unique_ptr<char[]> name(file->getName().toASCIIZ());
			scan.add(name.get());
		}
		refresh();
		return true;
	}
	const char *destination(Action a) const
	{
		return a==TrackerActions::SavePathsHere ? "MED_paths" : config.c_str();
	}
	bool writeIndex(const char *target)
	{
		const std::string temp=std::string(target)+".new";
		FILE *out=std::fopen(temp.c_str(),"wbx");
		if (!out) return false;
		bool ok=paths.write(out);
		if (std::fclose(out)) ok=false;
		if (ok && !std::rename(temp.c_str(),target)) return true;
		std::remove(temp.c_str());
		return false;
	}
	bool isFile() const
	{
		struct stat info;
		return !stat(path(),&info) && S_ISREG(info.st_mode);
	}
	bool deleteSelected(const std::string &approved)
	{
		auto *dir=current();
		if (!dir || !entry() || approved!=filename || dir->file(entry())!=approved ||
		    !isFile() || std::remove(path())) return false;
		dir->names.erase(dir->names.begin()+selected);
		refresh();
		return true;
	}
};
#endif
