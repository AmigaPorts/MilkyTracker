#ifndef MILKYTRACKER_MED_MESSAGE_EDITOR_H
#define MILKYTRACKER_MED_MESSAGE_EDITOR_H

#include "MEDMessageFile.h"
#include "MEDMidiCapture.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>

// Modal editor. Borrow unchanged entries until Apply so opening a large
// SysEx bank does not require another copy of every payload on a 68k.
class MEDMessageEditor
{
public:
	using Bank=std::vector<MEDMidiDump>;
	enum { MaxMessages=256, MaxBytes=MEDMessageFile::MaxBytes, NameSize=20, Columns=16, Lines=5, LayoutRows=10, PageSize=Columns*Lines };
	enum Item { Number, Name, Length, Offset, Hex, Fields=Hex+Lines,
	            Previous=Fields, Following, Append, Insert, Remove, AddByte, RemoveByte,
	            Capture, AutoStop, ClearBytes, LoadNew, LoadHere, SaveFile,
	            NumberLabel, NameLabel, LengthLabel, OffsetLabel, Address, Items=Address+Lines };
	struct Control { int id,x,y,width,limit; const char *label; };
	using Layout=Control[Items];
	static const Layout &layout()
	{
		// In reading order. x and width use the shared 304-unit dialog.
		static const Layout controls={
			{NumberLabel,0,0,34,0,"Msg"}, {Number,36,0,32,3,""},
			{Previous,70,0,20,0,"<"}, {Following,92,0,20,0,">"},
			{Append,118,0,48,0,"New"}, {Insert,168,0,66,0,"Insert"}, {Remove,236,0,66,0,"Delete"},
			{NameLabel,0,1,34,0,"Name"}, {Name,36,1,176,NameSize,""},
			{LengthLabel,220,1,30,0,"Len"}, {Length,252,1,50,5,""},
			{OffsetLabel,0,2,52,0,"Offset"}, {Offset,54,2,52,5,""},
			{AddByte,112,2,90,0,"Insert 00"}, {RemoveByte,204,2,98,0,"Delete byte"},
			{Address+0,0,3,44,0,""}, {Hex+0,46,3,256,47,""},
			{Address+1,0,4,44,0,""}, {Hex+1,46,4,256,47,""},
			{Address+2,0,5,44,0,""}, {Hex+2,46,5,256,47,""},
			{Address+3,0,6,44,0,""}, {Hex+3,46,6,256,47,""},
			{Address+4,0,7,44,0,""}, {Hex+4,46,7,256,47,""},
			{Capture,0,8,98,0,"Capture"}, {AutoStop,100,8,102,0,"Auto F7 on"}, {ClearBytes,204,8,98,0,"Clear"},
			{LoadNew,0,9,98,0,"Load new"}, {LoadHere,100,9,102,0,"Load here"}, {SaveFile,204,9,98,0,"Save MSG"},
		};
		return controls;
	}
	explicit MEDMessageEditor(Bank &bank,bool canRecord=true) : source(bank),canCapture(canRecord)
	{
		if (bank.size()<=MaxMessages)
			for (unsigned i=0;i<bank.size();++i) slots.push_back({i,nullptr});
	}
	bool changed() const { return dirty; }
	MEDMidiCapture *capture() const { return recording.get(); }
	const char *buttonText(int id) const
	{
		if (id==Capture) return recording ? "Stop" : "Capture";
		if (id==AutoStop) return autoStop ? "Auto F7 on" : "Auto F7 off";
		return nullptr;
	}
	MEDMidiCapture *beginCapture()
	{
		if (recording || !enabled(Capture)) return nullptr;
		recording.reset(new MEDMidiCapture(entry().data,autoStop));
		return recording.get();
	}
	const char *endCapture(bool keep)
	{
		if (!recording) return nullptr;
		auto input=std::move(recording);
		if (!keep) return nullptr;
		MEDMessageFile::Bytes bytes;
		if (const char *error=input->finish(bytes)) return error;
		replaceData(bytes);
		return nullptr;
	}
	unsigned count() const { return slots.size(); }
	unsigned page() const { return first/Columns; }
	unsigned pages() const { return size()<=MaxBytes && size()>PageSize ? 1+(size()-PageSize+Columns-1)/Columns : 1; }
	void turn(int delta)
	{
		if (recording) return;
		int next=std::max(0,std::min(int(pages()-1),int(page())+delta));
		first=next*Columns;
		cursor=std::max(first,std::min(cursor,first+PageSize-1));
	}
	bool enabled(int id) const
	{
		if (recording) return id==Capture;
		if (!canCapture && (id==Capture || id==AutoStop)) return false;
		if (source.size()>MaxMessages) return false;
		if (id==Append || id==Insert || id==LoadNew) return count()<MaxMessages;
		if (!count()) return false;
		if (id==Number) return count()>1;
		if (id==Previous) return index>0;
		if (id==Following) return index+1<count();
		if (id==Remove) return true;
		if (size()>MaxBytes) return false;
		if (id==Capture || id==ClearBytes || id==SaveFile) return size()!=0;
		if (id==AddByte) return size()<MaxBytes;
		if (id==RemoveByte) return cursor+1<size();
		return true;
	}
	void describe(char *text,unsigned capacity) const
	{
		if (source.size()>MaxMessages) snprintf(text,capacity,"More than 256 messages. Read only.");
		else if (!count()) snprintf(text,capacity,"Choose New to create the first MIDI message.");
		else if (size()>MaxBytes) snprintf(text,capacity,"Over 65536 bytes. Only deletion available.");
		else snprintf(text,capacity,"Msg %u/%u   10%02X / Y%02X   %s",index+1,count(),index,index,
		              entry().valid()?"Ready":"Invalid MIDI - skipped");
	}
	void format(int id,char *out,unsigned capacity) const
	{
		*out=0;
		if (!count()) return;
		if (id==Number) snprintf(out,capacity,"%u",index+1);
		else if (id==Length) snprintf(out,capacity,"%u",size());
		else if (id==Offset) snprintf(out,capacity,"%u",cursor);
		else if (id==Name) {
			const auto &ext=entry().extension;
			unsigned i=0;
			while (i<NameSize && i<ext.size() && i+1<capacity && ext[i]) {
				out[i]=ext[i]<32 ? ' ' : ext[i];
				++i;
			}
			out[i]=0;
		} else if (id>=Address) snprintf(out,capacity,"%05u",first+(id-Address)*Columns);
		else if (id>=Hex && id<Fields) {
			unsigned start=first+(id-Hex)*Columns;
			for (unsigned i=0,pos=0;i<Columns && start+i<size() && pos+4<=capacity;++i)
				pos+=snprintf(out+pos,capacity-pos,i && !(i%2)?" %02X":"%02X",entry().data[start+i]);
		}
	}

	// Validate the entire visible page before changing the draft. Row edits
	// overwrite bytes. Length explicitly truncates or zero-extends the entry.
	const char *read(const char *const fields[])
	{
		if (!count() || recording) return nullptr;
		unsigned number;
		if (!decimal(fields[Number],count(),number) || !number) return "Choose an existing message number.";
		if (size()<=MaxBytes) {
			const char *error=readEntry(fields);
			if (error) return error;
		}
		if (number!=index+1) select(number-1);
		return nullptr;
	}
	// A file operation targets the draft. Only Apply publishes an import.
	// Keep the extension (including its 20-byte name) on replacement.
	const char *transfer(int id,const SYSCHAR *path)
	{
		if (!enabled(id)) return "Message operation unavailable.";
		if (id==SaveFile)
			return MEDMessageFile::save(path,entry().data) ? nullptr : "Cannot save MIDI message.";
		if (id!=LoadNew && id!=LoadHere) return "Unknown message operation.";
		XMFile file(path);
		if (!file.isOpen()) return "Cannot open MIDI message.";
		MEDMessageFile::Bytes bytes;
		if (!MEDMessageFile::load(file,bytes)) return "Invalid or incomplete MDU0 message.";
		if (id==LoadNew) action(Append);
		replaceData(bytes);
		return nullptr;
	}
	void action(int id)
	{
		if (!enabled(id)) return;
		switch (id) {
		case AutoStop: autoStop=!autoStop; return;
		case ClearBytes: {
			auto &bytes=edit().data;
			std::fill(bytes.begin(),bytes.end(),0);
			break;
		}
		case Previous: select(index-1); return;
		case Following: select(index+1); return;
		case Insert: case Append: {
			unsigned pos=id==Insert ? index : count();
			Slot slot={0,std::unique_ptr<MEDMidiDump>(new MEDMidiDump)};
			slot.edited->data.resize(8);
			slot.edited->extension.resize(NameSize);
			slots.insert(slots.begin()+pos,std::move(slot));
			select(pos);
			break;
		}
		case Remove:
			slots.erase(slots.begin()+index);
			select(index && index==count() ? index-1 : index);
			break;
		case AddByte: case RemoveByte: {
			auto &bytes=edit().data;
			if (id==AddByte) bytes.insert(bytes.begin()+cursor,0);
			else bytes.erase(bytes.begin()+cursor);
			reveal(cursor);
			break;
		}
		default: return;
		}
		dirty=true;
	}

	// Called once under the player lock. The caller allocates the destination
	// and releases the old bank outside the critical section.
	void publish(Bank &replacement)
	{
		for (unsigned i=0;i<count();++i) {
			auto &slot=slots[i];
			std::swap(replacement[i],slot.edited ? *slot.edited : source[slot.original]);
		}
		source.swap(replacement);
	}
private:
	struct Slot { unsigned original; std::unique_ptr<MEDMidiDump> edited; };
	Bank &source;
	std::vector<Slot> slots;
	unsigned index=0,cursor=0,first=0;
	bool dirty=false;
	bool canCapture,autoStop=true;
	std::unique_ptr<MEDMidiCapture> recording;
	void replaceData(MEDMessageFile::Bytes &bytes)
	{
		auto &slot=slots[index];
		if (!slot.edited) {
			slot.edited.reset(new MEDMidiDump);
			slot.edited->extension=source[slot.original].extension;
		}
		slot.edited->data.swap(bytes);
		select(index);
		dirty=true;
	}
	void select(unsigned pos) { index=pos; cursor=first=0; }
	void reveal(unsigned offset)
	{
		cursor=offset;
		if (cursor<first || cursor>=first+PageSize) first=cursor/Columns*Columns;
		first=std::min(first,(pages()-1)*Columns);
	}
	const MEDMidiDump &entry() const
	{
		const auto &slot=slots[index];
		return slot.edited ? *slot.edited : source[slot.original];
	}
	unsigned size() const { return count() ? entry().data.size() : 0; }
	MEDMidiDump &edit()
	{
		auto &slot=slots[index];
		if (!slot.edited) slot.edited.reset(new MEDMidiDump(entry()));
		return *slot.edited;
	}
	static bool decimal(const char *s,unsigned maxValue,unsigned &n)
	{
		n=0;
		if (!*s) return false;
		for (;*s;++s) {
			if (*s<'0' || *s>'9') return false;
			n=n*10+(*s-'0');
			if (n>maxValue) return false;
		}
		return true;
	}
	const char *readEntry(const char *const fields[])
	{
		unsigned length,offset;
		if (!decimal(fields[Length],MaxBytes,length) || (!length && size())) return "Length must be 1 to 65536.";
		if (!decimal(fields[Offset],MaxBytes-1,offset)) return "Offset must be 0 to 65535.";
		if (strlen(fields[Name])>NameSize) return "Name must fit in 20 bytes.";
		for (auto p=fields[Name];*p;++p)
			if ((unsigned char)*p<32) return "Control character in name.";
		char old[48];
		format(Name,old,sizeof(old));
		bool rename=strcmp(old,fields[Name])!=0;
		unsigned char bytes[PageSize];
		unsigned used[Lines]={},extent=0;
		for (unsigned row=0;row<Lines;++row) {
			format(Hex+row,old,sizeof(old));
			if (!strcmp(old,fields[Hex+row])) continue;
			unsigned digits=0;
			for (auto p=fields[Hex+row];*p;++p) {
				if (*p==' ') continue;
				int nibble=*p>='0' && *p<='9' ? *p-'0' :
				           *p>='A' && *p<='F' ? *p-'A'+10 :
				           *p>='a' && *p<='f' ? *p-'a'+10 : -1;
				if (nibble<0 || digits==Columns*2) return "Use up to 16 hex bytes per row.";
				auto &byte=bytes[row*Columns+digits/2];
				if (digits%2) byte|=nibble;
				else byte=nibble<<4;
				++digits;
			}
			if (!digits || digits%2) return "Enter hex pairs. Use Len to shorten.";
			used[row]=digits/2;
			extent=first+row*Columns+used[row];
		}
		if (length==size()) length=std::max(length,extent);
		if (extent>length || length>MaxBytes) return "Bytes outside message length.";
		if (offset==cursor && offset>=length) offset=length ? length-1 : 0;
		if (offset && offset>=length) return "Offset outside message length.";
		if (rename || extent || length!=size()) {
			auto &dump=edit();
			if (rename) {
				auto &ext=dump.extension;
				if (ext.size()<NameSize) ext.resize(NameSize);
				std::fill_n(ext.begin(),NameSize,0);
				std::copy_n(fields[Name],strlen(fields[Name]),ext.begin());
			}
			dump.data.resize(length);
			for (unsigned i=0;i<Lines;++i)
				if (used[i]) std::copy_n(bytes+i*Columns,used[i],dump.data.begin()+first+i*Columns);
			dirty=true;
		}
		reveal(offset);
		return nullptr;
	}
};
#endif
