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

#endif
