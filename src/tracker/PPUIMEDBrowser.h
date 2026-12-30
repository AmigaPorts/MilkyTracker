#ifndef TRACKER_PPUI_MED_BROWSER_H
#define TRACKER_PPUI_MED_BROWSER_H

#include "PPUIMEDPage.h"
#include "ListBoxFileBrowser.h"
#include "PPPath.h"
#if defined(__AMIGA__) && !defined(MILKY_AMIGA_PPC)
#include "osinterface/PPPathFactory.h"
#endif
#include "Screen.h"
#include "StaticText.h"
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#if defined(__linux__) || defined(__APPLE__)
#include <sys/statvfs.h>
#ifdef __APPLE__
#include <sys/mount.h>
#else
#include <mntent.h>
#endif
#endif

// PPUI list boxes own their vertical scrollbars. Give each list the union
// of its two layout rectangles, leaving native MUI free to use separate props.
class PPUIMEDBrowser : public PPUIControlPanel, public MEDFileView
{
	// A mouse selection enters a drawer immediately. Keyboard navigation
	// can highlight it first and use Return. A double-click spanning two
	// directories must never confirm a file in the newly opened drawer.
	class Files : public PPListBoxFileBrowser {
		bool changed=false,ignoreDouble=false;
	public:
		using PPListBoxFileBrowser::PPListBoxFileBrowser;
		bool clicked=false;
		void entered() { changed=true; }
		pp_int32 dispatchEvent(PPEvent *event) override
		{
			if (event->getID()==eLMouseDoubleClick && (changed || ignoreDouble)) return 0;
			clicked=event->getID()==eLMouseDown;
			if (clicked) { ignoreDouble=changed; changed=false; }
			auto result=PPListBoxFileBrowser::dispatchEvent(event);
			clicked=false;
			return result;
		}
	};
	EventListenerInterface *owner;
	int base;
	PPContainer *body=nullptr;
	PPUIMEDPage *toolbar=nullptr;
	PPListBox *roots=nullptr;
	std::vector<PPSystemString> volumes;
	void addVolume(const char *caption,const PPSystemString &path)
	{
		for (const auto &v:volumes) if (!v.compareTo(path)) return;
		volumes.push_back(path);
		roots->addItem(PPString(caption,std::min<size_t>(std::strlen(caption),19)));
	}
	void readVolumes()
	{
		roots->clear();
		volumes.clear();
#if defined(__AMIGA__) && !defined(MILKY_AMIGA_PPC)
		std::unique_ptr<PPPath> path(PPPathFactory::createPath());
		path->gotoRoot();
		for (auto *entry=path->getFirstEntry();entry;entry=path->getNextEntry())
			addVolume(entry->getName().getStrBuffer(),entry->getName());
#else
		if (list->canGotoHome()) addVolume("Home",PPSystemString());
		addVolume("Root",PPSystemString("/"));
#if defined(__APPLE__)
		struct statfs *mounts=nullptr;
		int count=getmntinfo(&mounts,MNT_NOWAIT);
		for (int i=0;i<count;++i) {
			const char *path=mounts[i].f_mntonname;
			if (!std::strncmp(path,"/Volumes/",9)) addVolume(path+9,path);
		}
#elif defined(__linux__)
		if (FILE *mounts=setmntent("/proc/self/mounts","r")) {
			while (auto *mount=getmntent(mounts)) {
				const char *path=mount->mnt_dir;
				if (!std::strncmp(path,"/media/",7) || !std::strncmp(path,"/run/media/",11) ||
				    !std::strncmp(path,"/mnt/",5) || !std::strcmp(path,"/home"))
					addVolume(std::strrchr(path,'/')+1,path);
			}
			endmntent(mounts);
		}
#endif
#endif
	}
	void describe()
	{
		char line[100]="Directory loaded";
#if defined(__linux__) || defined(__APPLE__)
		struct statvfs disk={};
		if (!statvfs(list->getCurrentPathAsString().getStrBuffer(),&disk))
			describeDisk(line,disk.f_blocks,disk.f_blocks-disk.f_bfree,
			             static_cast<long long>(disk.f_bavail)*disk.f_frsize);
#endif
		setLabel(TrackerActions::DiskName,line);
		for (int i=0;const auto *entry=list->getPathEntry(i);++i) {
			if (entry->isParent()) std::strcpy(line,"(Parent Dir)");
			else {
				std::unique_ptr<char[]> text(entry->getName().toASCIIZ());
				describeEntry(line,text.get(),entry->getSize(),entry->isDirectory());
			}
			list->updateItem(i,line);
		}
		list->setSelectedIndex(-1,false,false);
		name.clear();
	}
public:
	Files *list=nullptr;
	std::string name;
	PPUIMEDBrowser(PPScreen *s,EventListenerInterface *events,int id,const PPColor *color)
		:PPUIControlPanel(s,events,id,color),owner(events),base(id) {}
	void create(const Item &item) override
	{
		using namespace TrackerActions;
		const PPPoint pos(item.x,item.y);
		const PPSize size(item.width,item.height);
		if (!panel && item.kind!=Slider) {
			find(item.id)->setLocation(pos);
		} else if (item.kind==List) {
			PPListBox *box;
			if (item.id==SelectEntry)
				box=list=new Files(base+item.id,screen,owner,pos,size);
			else box=roots=new PPListBox(base+item.id,screen,owner,pos,size);
			box->setSelectOnScroll(false);
			box->setShowIndex(false);
			box->setFont(PPFont::getFixedFace8x8("IDC-Topaz2.0"));
			box->setAutoHideVScroll(false);
			body->addControl(box);
		} else if (item.kind==Slider) {
			PPListBox *box=item.id==ScrollFiles ? list : roots;
			const PPSize bounds(item.x+item.width-box->getLocation().x,item.height);
			if (box->getSize()!=bounds) box->setSize(bounds);
		} else PPUIControlPanel::create(item);
	}
	void layout(PPControl *grid)
	{
		auto pos=grid->getLocation();
		auto size=grid->getSize();
		pos.x+=2; pos.y++;
		size.width-=4; size.height-=2;
		if (body) {
			const auto old=body->getLocation();
			if (pos.x!=old.x || pos.y!=old.y) body->move(PPPoint(pos.x-old.x,pos.y-old.y));
			if (body->getSize()==size) return;
			body->setSize(size);
		} else {
			PPUIControlPanel::create({Panel,TrackerActions::BrowserPanel,pos.x,pos.y,size.width,size.height,"",ClassicBevel|RaisedFrame});
			body=panel;
		}
		buildMEDBrowserLayout(*this,pos.x,pos.y,size.width,size.height);
		if (panel) endPanel();
	}
	void show(PPControl *grid,bool on)
	{
		if (on) layout(grid);
		if (body) body->show(on);
	}
	void repaint() { screen->paintControl(body); }
	bool focused() const { return list && (list->gotFocus() || roots->gotFocus()); }
	void refresh(PPUIMEDPage &p)
	{
		toolbar=&p;
		refreshFields();
		MEDFileView::update(p);
	}
	void refreshFields()
	{
		if (!toolbar) return;
		toolbar->put(TrackerActions::Directory,list->getCurrentPathAsASCIIString());
		toolbar->put(TrackerActions::AcceptFile,name.c_str());
	}
	void scan()
	{
		list->refreshFiles();
		describe();
		readVolumes();
	}
	bool navigate(Action action,const std::string &text)
	{
		using namespace TrackerActions;
		switch (action) {
		case Directory:
			name.clear();
			if (list->gotoPath(PPSystemString(text.c_str()),false)) {
				// Rebase relative paths after POSIX chdir.
				list->gotoPath(list->getCurrentPathAsString());
				describe();
			}
			break;
		case Parent: list->gotoParent(); describe(); break;
		case Rescan: scan(); break;
		case AcceptFile: name=text; break;
		default: return false;
		}
		return true;
	}
	bool isList(PPObject *sender) const
	{
		return sender==static_cast<PPControl *>(list) || sender==static_cast<PPControl *>(roots);
	}
	const PPSystemString *selection(PPObject *sender,bool confirm)
	{
		if (sender==static_cast<PPControl *>(roots)) {
			const unsigned index=roots->getSelectedIndex();
			if (index>=volumes.size()) return nullptr;
			if (!volumes[index].length()) list->gotoHome();
			else if (!list->gotoPath(volumes[index])) return nullptr;
			describe();
			roots->setSelectedIndex(-1,false,false);
			return nullptr;
		}
		const auto *entry=list->getCurrentSelectedPathEntry();
		if (!entry) return nullptr;
		if (entry->isFile()) {
			std::unique_ptr<char[]> ascii(entry->getName().toASCIIZ());
			name=ascii.get();
			if (confirm) return &entry->getName();
		} else if ((confirm || list->clicked) && list->stepIntoCurrentSelection()>0) {
			list->entered();
			describe();
		}
		return nullptr;
	}
};
#endif
