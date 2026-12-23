#ifndef TRACKER_PPUI_MED_LIBRARY_H
#define TRACKER_PPUI_MED_LIBRARY_H

#include "MEDLibrary.h"
#include "MEDPlayLayout.h"
#include "PPUIMEDBody.h"
#include "Container.h"
#include "ListBox.h"
#include "ListBoxFileBrowser.h"
#include "PPPath.h"
#include "osinterface/PPPathFactory.h"
#include "osinterface/PPSystem.h"
#include "Screen.h"
#include <memory>
#include <sys/stat.h>

class PPUILibrary : private TrackerUILists
{
	// A mouse selection arrives on button-down. Opening a confirmation
	// at that point sends button-up to a different window and leaves the
	// list holding the mouse. Forward the selection after release instead.
	class LibraryList final : public PPListBox
	{
		EventListenerInterface *owner;
		bool pressed=false,pending=false;
	public:
		LibraryList(int id,PPScreen *screen,EventListenerInterface *listener,const PPPoint &p,const PPSize &size)
			:PPListBox(id,screen,this,p,size,true,false,true,false),owner(listener) {}
		pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
		{
			if (sender!=static_cast<PPControl *>(this)) return PPListBox::handleEvent(sender,event);
			if (pressed && event->getID()==eSelection) { pending=true; return 0; }
			return owner->handleEvent(sender,event);
		}
		pp_int32 dispatchEvent(PPEvent *event) override
		{
			const auto id=event->getID();
			if (id==eLMouseDown) { pressed=true; pending=false; }
			const auto result=PPListBox::dispatchEvent(event);
			if (id==eLMouseUp) {
				pressed=false;
				if (pending) {
					pending=false;
					int row=getSelectedIndex();
					PPEvent selected(eSelection,&row,sizeof(row));
					return owner->handleEvent(static_cast<PPControl *>(this),&selected);
				}
			}
			return result;
		}
	};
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

protected:
	using Action=TrackerActions::Action;
	MEDLibrary &model;
	explicit PPUILibrary(MEDLibrary &library):model(library)
	{
#ifdef AMIGA_ARCH
		config="S:MED_paths";
#endif
	}
	virtual void showStatus()=0;
	PPListBox *makeList(PPScreen *screen,EventListenerInterface *owner,int base,const TrackerUI::Item &item)
	{
		auto *box=new LibraryList(base+item.id,screen,owner,PPPoint(item.x,item.y),PPSize(item.width,item.height));
		box->setSelectOnScroll(false);
		box->setShowIndex(false);
		box->setAutoHideVScroll(false);
		(item.id==TrackerActions::SelectName ? names : dirs)=box;
		return box;
	}
public:
	bool begin()
	{
		if (config.empty()) {
			std::unique_ptr<char[]> path(PPSystemString(System::getConfigFileName()).toASCIIZ());
			config=path.get();
			config.resize(config.find_last_of("/\\")+1);
			config+="MED_paths";
		}
		bool ok=model.beginIndex(config.c_str());
		refresh(true);
		return ok;
	}
	void refresh(bool rebuildDirs=false,bool resetNames=false)
	{
		model.populate(*this,rebuildDirs,resetNames);
		showStatus();
	}
	bool scroll(PPScreen *screen,unsigned code)
	{
		if (!model.scrollNames(*this,code)) return false;
		screen->paintControl(names);
		return true;
	}
	Action handle(Action a)
	{
		Action result=model.activate(*this,a);
		showStatus();
		return result;
	}
	bool index(PPListBoxFileBrowser &browser)
	{
		// Disk Op. can be filtered to modules. Enumerate the directory
		// independently so it also finds samples and XI instruments.
		std::unique_ptr<PPPath> folder(PPPathFactory::createPath());
		if (!folder || !folder->change(browser.getCurrentPathAsString())) return false;
		auto *dir=model.addDirectory(browser.getCurrentPathAsASCIIString().getStrBuffer());
		if (!dir) return false;
		std::vector<std::string> files;
		for (auto *file=folder->getFirstEntry();file;file=folder->getNextEntry()) {
			if (!file->isFile() || file->isHidden()) continue;
			std::unique_ptr<char[]> name(file->getName().toASCIIZ());
			files.emplace_back(name.get());
		}
		std::sort(files.begin(),files.end());
		MEDPaths::Directory::Scan scan(*dir);
		for (const auto &name:files) scan.add(name);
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
		bool ok=model.write(out);
		if (std::fclose(out)) ok=false;
		if (ok && !std::rename(temp.c_str(),target)) return true;
		std::remove(temp.c_str());
		return false;
	}
	bool isFile() const
	{
		struct stat info;
		return !stat(model.path(),&info) && S_ISREG(info.st_mode);
	}
	bool deleteSelected(const std::string &approved)
	{
		if (!model.removeSelected(approved,[&](const char *file){ return isFile() && !std::remove(file); })) return false;
		refresh();
		return true;
	}
};

class PPUIMEDLibrary : public PPUIMEDBody, public PPUILibrary
{
public:
	PPUIMEDLibrary(PPScreen *screen,EventListenerInterface *listener,int id,PPControl *grid,const PPColor *color,MEDLibrary &model)
		:PPUIMEDBody(screen,listener,id,grid,color,TrackerActions::SampleList),PPUILibrary(model)
	{
#ifdef AMIGA_ARCH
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
		if (item.kind==List) panel->addControl(makeList(screen,owner,base,moved));
		else PPUIControlPanel::create(moved);
	}
	void showStatus() override
	{
		using namespace TrackerActions;
		char line[100];
		model.describe(line);
		setLabel(LibraryStatus,line);
		for (Action a:{ForgetName,ForgetDir,ArmDelete}) select(a,model.armedAction()==a);
	}
	bool shortcut(unsigned code) { return scroll(screen,code); }
};
#endif
