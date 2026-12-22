#ifndef MILKYPLAY_MED_MESSAGE_FILE_H
#define MILKYPLAY_MED_MESSAGE_FILE_H

#include "MEDMidiDump.h"
#include "XMFile.h"
#include <cstring>

// OctaMED's standalone message format is a stream of unpadded chunks.
// Unlike a module dump entry it contains no name or instrument metadata.
namespace MEDMessageFile
{
	using Bytes=std::vector<MEDMidiDump::Byte>;
	enum { MaxBytes=65536 };

	inline bool load(XMFileBase &file,Bytes &data)
	{
		unsigned char header[8];
		if (!file.isOpen() || file.read(header,1,4)!=4 || memcmp(header,"MDU0",4)) return false;
		const mp_uint32 end=file.size();
		mp_uint32 position=4;
		Bytes result;
		while (position<end) {
			if (end-position<8 || file.read(header,1,8)!=8) return false;
			position+=8;
			mp_uint32 length=0;
			for (int i=4;i<8;++i) length=(length<<8)|header[i];
			if (length>end-position) return false;
			position+=length;
			if (!memcmp(header,"DATA",4) && length && length<=MaxBytes) {
				// Each DATA replaces the current contents. Commit the last
				// one only after checking the rest of the file.
				result.resize(length);
				if (file.read(result.data(),1,length)!=mp_sint32(length)) return false;
			} else {
				file.seek(position);
				if (file.pos()!=position) return false;
			}
		}
		if (result.empty()) return false;
		data.swap(result);
		return true;
	}

	inline bool save(const SYSCHAR *path,const Bytes &data)
	{
		if (data.empty() || data.size()>MaxBytes) return false;
		XMFile file(path,true);
		if (!file.isOpenForWriting()) return false;
		unsigned char header[12]={'M','D','U','0','D','A','T','A'};
		mp_uint32 length=data.size();
		for (int i=0;i<4;++i) header[11-i]=length>>(8*i);
		if (file.write(header,1,12)!=12 || file.write(data.data(),1,length)!=mp_sint32(length)) return false;
		// XMFile caches short writes. Flush before checking the actual size.
		file.seek(0,XMFileBase::SeekOffsetTypeEnd);
		return file.pos()==12+length;
	}
}
#endif
