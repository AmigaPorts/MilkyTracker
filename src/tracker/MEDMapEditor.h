#ifndef MILKYTRACKER_MED_MAP_EDITOR_H
#define MILKYTRACKER_MED_MAP_EDITOR_H

#include "MEDInputMap.h"
#include "XMFile.h"
#include <cstring>

// Work on a private map until Apply. MMP0 holds 128 fixed records, without
// a length, name, active flag or IFF chunks. Each function is big endian.
class MEDMapEditor
{
	using Map=MEDInputMap;
	using Byte=Map::Byte;
	Map draft;
	bool dirty=false;
public:
	enum Button { New, Delete, Toggle, Reset, Masks, RestoreNote, Load, Save, Buttons };
	enum { Columns=4, Rows=Buttons/Columns };
	int key=0;
	bool masks=false;
	explicit MEDMapEditor(const Map &source) : draft(source) {}
	bool exists() const { return !draft.keys.empty(); }
	bool changed() const { return dirty; }
	const Map::Entry &entry() const { return draft.keys[key]; }
	void publish(Map &target) { target=std::move(draft); }
	bool enabled(int id) const
	{
		if (id==Load) return true;
		return id==New ? !exists() : exists();
	}
	static const char *defaultLabel(int id)
	{
		static const char *const labels[Buttons]={"New","Delete","Inactive","Reset key",
		                                         "Masks","Note","Load MAP","Save MAP"};
		return labels[id];
	}
	const char *label(int id) const
	{
		if (id==Toggle && draft.active) return "Active";
		if (id==Masks && masks) return "Values";
		return defaultLabel(id);
	}
	void action(int id)
	{
		if (!enabled(id)) return;
		switch (id) {
		case New: draft.create(); break;
		case Delete: draft=Map(); masks=false; break;
		case Toggle: draft.active=!draft.active; break;
		case Reset: draft.reset(key); break;
		case Masks: masks=!masks; return;
		case RestoreNote: draft.keys[key].function=Map::Note; break;
		default: return;
		}
		dirty=true;
	}
	void change(int row,int value)
	{
		if (!exists()) return;
		auto &e=draft.keys[key];
		if (!row) { if (value>=0 && value<Map::Keys) key=value; return; }
		if (row==1 && value>=0 && value<=Map::LastRow) e.function=Map::Function(value);
		else if (row>=2 && row<=5 && value>=0 && value<=255) {
			int i=row-2;
			if (masks) e.keep[i]=value;
			else {
				e.data[i]=value;
				e.keep[i]=0;
			}
		} else return;
		dirty=true;
	}

	bool load(XMFileBase &file)
	{
		Byte raw[Map::RecordSize];
		if (!file.isOpen() || file.read(raw,1,4)!=4 || memcmp(raw,"MMP0",4)) return false;
		Map next;
		next.keys.resize(Map::Keys);
		for (auto &e:next.keys) {
			if (file.read(raw,1,sizeof(raw))!=sizeof(raw)) return false;
			unsigned fn=raw[0]*256u+raw[1];
			if (fn>Map::LastRow) return false;
			e.function=Map::Function(fn);
			memcpy(e.data,raw+2,4);
			memcpy(e.keep,raw+6,4);
		}
		// Loading a map must not immediately bind transport or edit keys.
		draft=std::move(next);
		masks=false;
		dirty=true;
		return true;
	}
	bool save(const SYSCHAR *path) const
	{
		if (!exists()) return false;
		XMFile file(path,true);
		if (!file.isOpenForWriting() || file.write("MMP0",1,4)!=4) return false;
		for (const auto &e:draft.keys) {
			Byte raw[Map::RecordSize]={0,Byte(e.function)};
			memcpy(raw+2,e.data,4);
			memcpy(raw+6,e.keep,4);
			if (file.write(raw,1,sizeof(raw))!=sizeof(raw)) return false;
		}
		file.seek(0,XMFileBase::SeekOffsetTypeEnd);
		return file.pos()==4+Map::Keys*Map::RecordSize;
	}
	const char *transfer(bool saving,const SYSCHAR *path)
	{
		if (saving) return save(path) ? "Input map saved." : "Cannot save input map.";
		XMFile file(path);
		return load(file) ? "Map loaded. Select Inactive to enable it." : "Invalid or incomplete MMP0 map.";
	}
};
#endif
