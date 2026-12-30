/*
 *  tracker/TrackerSettingsDatabase.cpp
 *
 *  Copyright 2009 Peter Barth
 *
 *  This file is part of Milkytracker.
 *
 *  Milkytracker is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  Milkytracker is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with Milkytracker.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

/*
 *  TrackerSettingsDatabase.cpp
 *  MilkyTracker
 *
 *  Created by Peter Barth on Tue Mar 15 2005.
 *
 */

#include "BasicTypes.h"
#include "TrackerSettingsDatabase.h"
#include "XMFile.h"
#if defined(__linux__) || defined(__APPLE__)
#include <string>
#include <unistd.h>
#endif

TrackerSettingsDatabase::TrackerSettingsDatabase(const TrackerSettingsDatabase& source) :
	dictionary(source.dictionary),
	maxKeys(source.maxKeys)
{
}

TrackerSettingsDatabase& TrackerSettingsDatabase::operator=(const TrackerSettingsDatabase& source)
{
	if (this != &source)
	{
		dictionary = source.dictionary;		
		maxKeys = source.maxKeys;
	}
	
	return *this;
}

void TrackerSettingsDatabase::store(const PPString& key, const PPString& value)
{
	dictionary.store(key, value);
}

void TrackerSettingsDatabase::store(const PPString& key, const pp_uint32 value)
{
	dictionary.store(key, value);
}

bool TrackerSettingsDatabase::hasKey(const PPString& key)
{
	return dictionary.restore(key) != NULL;
}

PPDictionaryKey* TrackerSettingsDatabase::restore(const PPString& key)
{
	return dictionary.restore(key);
}

// Keep the same little-endian wire format for files and stream exports.
template<class Write>
static bool writeSettings(PPDictionary& dictionary, Write write)
{
	auto number = [&](pp_uint32 n) {
		const pp_uint8 bytes[] = {pp_uint8(n), pp_uint8(n >> 8), pp_uint8(n >> 16), pp_uint8(n >> 24)};
		return write(bytes, 4);
	};
	auto field = [&](const PPString& text) {
		return number(text.length()) && write((const char*)text, text.length());
	};
	if (!number(dictionary.size())) return false;
	for (auto* key = dictionary.getFirstKey(); key; key = dictionary.getNextKey())
	{
		if (!field(key->getKey()) || !field(key->getStringValue()))
		{
			dictionary.stopEnumeration();
			return false;
		}
	}
	return true;
}

bool TrackerSettingsDatabase::save(const SYSCHAR* path)
{
	if (maxKeys >= 0 && dictionary.size() > maxKeys) return false;
#if defined(__linux__) || defined(__APPLE__)
	// Apply and OK must survive stopping the app from an IDE. Replace the
	// previous config only after the new file has been completely written.
	std::string temp = std::string(path) + ".XXXXXX";
	int fd = mkstemp(&temp[0]);
	if (fd < 0) return false;
	FILE* out = fdopen(fd, "wb");
	if (out)
	{
		bool written = writeSettings(dictionary, [out](const void* data, size_t size) {
			return fwrite(data, 1, size, out) == size;
		});
		if (fclose(out) == 0 && written && rename(temp.c_str(), path) == 0)
			return true;
	}
	else close(fd);
	unlink(temp.c_str());
	return false;
#else
	XMFile out(path, true);
	return out.isOpenForWriting() && serialize(out);
#endif
}

bool TrackerSettingsDatabase::serialize(XMFile& f)
{
	if (f.isOpenForWriting())
	{
		if (maxKeys >= 0 && dictionary.size() > maxKeys)
			return false;
		return writeSettings(dictionary, [&f](const void* data, pp_int32 size) {
			return f.write(data, 1, size) == size;
		});
	}
	else
	{
		pp_int32 size = f.readDword();

		if (maxKeys >= 0 && size > maxKeys)
			return false;
	
		for (pp_int32 i = 0; i < size; i++)
		{
			pp_int32 len = f.readDword();
			char* keyBuffer = new char[len+1];
			memset(keyBuffer, 0, len+1);
			f.read(keyBuffer, 1, len);

			len = f.readDword();
			char* valueBuffer = new char[len+1];
			memset(valueBuffer, 0, len+1);
			f.read(valueBuffer, 1, len);
			
			store(keyBuffer, valueBuffer);
			
			delete[] valueBuffer;
			delete[] keyBuffer;
		}
	}
	
	return true;
}
	
void TrackerSettingsDatabase::dump()
{
	const PPDictionaryKey* theKey = dictionary.getFirstKey();
	
	while (theKey)
	{
		theKey = dictionary.getNextKey();
	}
}

