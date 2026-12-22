#ifndef TRACKER_MED_LIBRARY_H
#define TRACKER_MED_LIBRARY_H

#include "MEDPaths.h"
#include "TrackerActions.h"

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
