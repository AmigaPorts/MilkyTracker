#ifndef TRACKER_PPUI_MED_LIBRARY_H
#define TRACKER_PPUI_MED_LIBRARY_H

#include "MEDLibrary.h"
#include "MEDPlayLayout.h"
#include "PPUIMEDBody.h"
#include "Container.h"
#include "ListBox.h"
#include "ListBoxFileBrowser.h"
#include "PPPath.h"
#include "osinterface/PPSystem.h"
#include "Screen.h"
#include <memory>
#include <sys/stat.h>

class PPUIMEDLibrary : public PPUIMEDBody, public MEDLibrary, private TrackerUILists
{
	PPListBox *names=nullptr,*dirs=nullptr;
	std::string config;
	PPListBox *list(int id) const { return id==TrackerActions::SelectName ? names : dirs; }
	int selectedRow(int id) const override { return list(id)->getSelectedIndex(); }
	int firstRow(int id) const override { return list(id)->getStartIndex(); }
	int visibleRows(int id) const override { return list(id)->getNumVisibleItems(); }
	void setFirstRow(int id,int row) override { list(id)->setStartIndex(row); }
	void selectRow(int id,int row) override { list(id)->setSelectedIndex(row,false,false); }
	void beginList(int id) override { list(id)->clear(); }
	void appendRow(int id,const char *label) override { list(id)->addItem(label); }
	void endList(int) override {}

	void showStatus()
	{
		using namespace TrackerActions;
		char line[100];
		describe(line);
		setLabel(LibraryStatus,line);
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
		if (config.empty()) {
			std::unique_ptr<char[]> path(PPSystemString(System::getConfigFileName()).toASCIIZ());
			config=path.get();
			config.resize(config.find_last_of("/\\")+1);
			config+="MED_paths";
		}
		bool ok=beginIndex(config.c_str());
		refresh(true);
		return ok;
	}
	void refresh(bool rebuildDirs=false,bool resetNames=false)
	{
		populate(*this,rebuildDirs,resetNames);
		showStatus();
	}
	bool shortcut(unsigned code)
	{
		if (!scrollNames(*this,code)) return false;
		screen->paintControl(names);
		return true;
	}
	Action handle(Action a)
	{
		Action result=activate(*this,a);
		showStatus();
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
		refresh(true,true);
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
