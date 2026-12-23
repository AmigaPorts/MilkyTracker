#ifndef MILKYPLAY_MEDSONGLIST_H
#define MILKYPLAY_MEDSONGLIST_H

#include "XMFile.h"
#include <string>
#include <vector>

// The index in this list is the zero-based song number for loadModule().
struct MEDSongList
{
	explicit MEDSongList(const SYSCHAR *path);
	std::vector<std::string> labels;
	bool multiple() const { return labels.size()>1; }
};

enum class MEDSaveScope { CurrentSong, AllSongs, Cancel };

// Unedited songs share the live editor's instruments. A failed capture
// leaves single-song import available but disables collection export.
class MEDCollection
{
	struct Link { unsigned field, target; };
	struct Record {
		std::vector<mp_ubyte> bytes, title;
		std::vector<Link> links;
		bool write(XMFile &file,unsigned base,const mp_ubyte *shared) const;
	};
	struct Reader;
	std::vector<Record> songs;
	unsigned current=0, version=0;
	mp_ubyte channelSplit[4]={};
	bool linked=false;
	friend class XModule;
public:
	bool capture(const SYSCHAR *path,unsigned selected);
	unsigned songNumber() const { return available() ? current+1 : 1; }
	unsigned songCount() const { return available() ? songs.size() : 1; }
	bool isLinked() const { return linked; }
	bool available() const { return songs.size()>1; }
	void clear() { songs.clear(); linked=false; }
};

#endif
