#ifndef TRACKER_MED_LIBRARY_H
#define TRACKER_MED_LIBRARY_H

#include "MEDPaths.h"
#include <cstring>
#include "TrackerActions.h"
#include "TrackerUI.h"

// The directory index is independent of the current song. DEL removes a
// reference. DELETE only requests a disk operation for a confirmed path.
class MEDLibrary
{
protected:
	using Action=TrackerActions::Action;
	MEDPaths paths;
	size_t active=0,selected=0;
	std::string filename;
	bool loaded=false;
	Action armed=TrackerActions::None;

public:
	Action armedAction() const { return armed; }
	MEDPaths::Directory *addDirectory(const std::string &path)
	{
		auto *dir=paths.addDirectory(path);
		if (dir) active=dir-paths.dirs.data();
		return dir;
	}
	bool write(FILE *file) const { return paths.write(file); }
	template<class Remove>
	bool removeSelected(const std::string &approved,Remove remove)
	{
		auto *dir=current();
		if (!dir || !entry() || approved.empty() || approved!=filename || dir->file(entry())!=approved) return false;
		if (!remove(path())) return false;
		dir->names.erase(dir->names.begin()+selected);
		return true;
	}
	void summary(char (&line)[100],int width)
	{
		auto *dir=current();
		if (armed) {
			std::snprintf(line,sizeof(line),"%s",armed==TrackerActions::ForgetDir ? "Select directory to forget" :
			              armed==TrackerActions::ForgetName ? "Select name to forget" : "Select file to delete from disk");
		} else if (!dir) std::snprintf(line,sizeof(line),"No directories. Use Add dir.");
		else {
			std::snprintf(line,sizeof(line),"%u %s in %s",unsigned(dir->names.size()),
			              dir->names.size()==1 ? "name" : "names",dir->path.c_str());
			if (width>0 && int(std::strlen(line))>width) line[width]=0;
		}
	}
	bool beginIndex(const char *fallback)
	{
		armed=TrackerActions::None;
		if (loaded) return true;
		loaded=true;
		FILE *file=std::fopen("MED_paths","rb");
		if (!file && fallback) file=std::fopen(fallback,"rb");
		if (!file) return true;
		bool ok=paths.read(file);
		std::fclose(file);
		return ok;
	}
	void describe(char (&line)[100])
	{
		auto *dir=current();
		if (!dir) {
			std::snprintf(line,sizeof(line),"No directories in memory!");
			return;
		}
		unsigned total=0;
		for (const auto &d:paths.dirs) total+=d.names.size();
		std::snprintf(line,sizeof(line),"Dir %03u/%03u: %-49.49s (%05u/%05u)",unsigned(active+1),
		              unsigned(paths.dirs.size()),dir->path.c_str(),unsigned(dir->names.size()),total);
	}
	// v4 hunk 16+$ce6 reads -1, 1, 5 from hunk 17+2. The two
	// routines at 26+$120c/$1296 clamp the first visible name, without
	// selecting an instrument. Use the actual viewport for each backend.
	static int lastFirstRow(TrackerUILists &ui,Action list,size_t count)
	{
		return std::max(0,int(count)-std::max(1,ui.visibleRows(list)));
	}
	bool scrollNames(TrackerUILists &ui,unsigned code)
	{
		using namespace TrackerActions;
		auto *dir=current();
		const int last=lastFirstRow(ui,SelectName,dir ? dir->names.size() : 0);
		const int first=ui.firstRow(SelectName);
		int top=first;
		switch (code) {
		case 0x3d: top=0; break;
		case 0x3e: --top; break;
		case 0x3f: top-=5; break;
		case 0x1d: top=last; break;
		case 0x1e: ++top; break;
		case 0x1f: top+=5; break;
		default: return false;
		}
		top=std::max(0,std::min(top,last));
		if (top!=first) ui.setFirstRow(SelectName,top);
		return true;
	}
	void populate(TrackerUILists &ui,bool rebuildDirs,bool resetNames)
	{
		using namespace TrackerActions;
		auto *dir=current();
		if (rebuildDirs) {
			const int first=resetNames ? int(active) : std::max(0,ui.firstRow(SelectDir));
			ui.beginList(SelectDir);
			for (const auto &d:paths.dirs) ui.appendRow(SelectDir,d.path.c_str());
			if (!dir) ui.appendRow(SelectDir,"No list.");
			ui.endList(SelectDir);
			ui.selectRow(SelectDir,dir ? int(active) : -1);
			ui.setFirstRow(SelectDir,std::min(first,lastFirstRow(ui,SelectDir,paths.dirs.size())));
		}
		// 26+$a48 keeps the current page after removing a name. Only
		// changing directories resets the name list to the first row.
		const int first=resetNames ? 0 : std::max(0,ui.firstRow(SelectName));
		ui.beginList(SelectName);
		if (dir) for (const auto &name:dir->names) ui.appendRow(SelectName,name.c_str());
		if (!dir || dir->names.empty()) ui.appendRow(SelectName,"No entries.");
		ui.endList(SelectName);
		ui.setFirstRow(SelectName,std::min(first,lastFirstRow(ui,SelectName,dir ? dir->names.size() : 0)));
	}
	Action activate(TrackerUILists &ui,Action action)
	{
		using namespace TrackerActions;
		const Action mode=armed;
		const size_t before=active;
		const size_t index=action==SelectName || action==SelectDir ? ui.selectedRow(action) : 0;
		const Action result=choose(action,index);
		if (action==ForgetName || action==ForgetDir || action==ArmDelete) {
			ui.selectRow(SelectDir,current() && armed!=ForgetDir ? int(active) : -1);
			ui.selectRow(SelectName,-1);
		} else if (action==SelectDir) {
			if (mode==ForgetDir && !armed) populate(ui,true,index==before);
			else if (active!=before) populate(ui,false,true);
		} else if (action==SelectName && mode==ForgetName && !armed) populate(ui,false,false);
		return result;
	}
protected:
	Action choose(Action action,size_t index)
	{
		using namespace TrackerActions;
		if (action==ForgetName || action==ForgetDir || action==ArmDelete) {
			armed=armed==action ? None : action;
			return None;
		}
		const Action mode=armed;
		if (action==SelectDir) {
			if (index>=paths.dirs.size() || (index==active && mode!=ForgetDir)) return None;
			armed=None;
			if (mode==ForgetDir) {
				paths.dirs.erase(paths.dirs.begin()+index);
				if (active && (index<active || active==paths.dirs.size())) --active;
			} else active=index;
			return None;
		}
		auto *dir=current();
		if (action==SelectName) {
			if (!dir || index>=dir->names.size()) return None;
			armed=None;
			selected=index;
			if (mode==ForgetName) {
				dir->names.erase(dir->names.begin()+index);
				return None;
			}
			if (MEDPaths::isMidi(dir->names[index])) {
				filename.clear();
				return mode==ArmDelete ? None : LoadInstrument;
			}
			filename=dir->file(dir->names[index]);
			if (filename.empty()) return None;
			if (mode==ArmDelete) return ListDeleteFile;
			const size_t n=filename.size();
			return n>=3 && filename[n-3]=='.' && (filename[n-2]=='x' || filename[n-2]=='X') &&
			       (filename[n-1]=='i' || filename[n-1]=='I') ? LoadInstrument : LoadSample;
		}
		armed=None;
		return action;
	}
public:
	MEDPaths::Directory *current() { return active<paths.dirs.size() ? &paths.dirs[active] : nullptr; }
	const char *entry()
	{
		auto *dir=current();
		return dir && selected<dir->names.size() ? dir->names[selected].c_str() : nullptr;
	}
	const char *path() const { return filename.c_str(); }
};
#endif
