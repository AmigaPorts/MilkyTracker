// MED_paths is a text index shared between songs. Keep optional :: fields
// verbatim, but never pass them to a filesystem operation.
#ifndef MILKYTRACKER_MEDPATHS_H
#define MILKYTRACKER_MEDPATHS_H

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

class MEDPaths
{
	static bool printable(const std::string &text)
	{
		for (unsigned char c:text) if (c<32 || c==127) return false;
		return true;
	}
	static bool equal(const std::string &a,const std::string &b)
	{
		if (a.size()!=b.size()) return false;
		for (size_t i=0;i<a.size();++i) {
			char x=a[i],y=b[i];
			if (x>='a' && x<='z') x-='a'-'A';
			if (y>='a' && y<='z') y-='a'-'A';
			if (x!=y) return false;
		}
		return true;
	}
	static bool number(const std::string &text,size_t &pos,unsigned maxValue,unsigned &out)
	{
		const size_t first=pos;
		out=0;
		while (pos<text.size() && text[pos]>='0' && text[pos]<='9') {
			out=out*10+unsigned(text[pos++]-'0');
			if (out>maxValue) return false;
		}
		return pos!=first;
	}
public:
	static std::string leaf(const std::string &entry)
	{
		return entry.substr(0,entry.find("::"));
	}
	// Hunk 26+$e22 accepts M or m. Recognise the marker even on
	// malformed routes so they never fall through to a disk operation.
	static bool isMidi(const std::string &entry)
	{
		const size_t pos=entry.find("::");
		return pos!=std::string::npos && pos+2<entry.size() &&
		       (entry[pos+2]=='M' || entry[pos+2]=='m');
	}
	static bool midi(const std::string &entry,unsigned &channel,unsigned &preset)
	{
		if (!isMidi(entry)) return false;
		size_t pos=entry.find("::")+3;
		unsigned ch,program=0;
		if (!number(entry,pos,16,ch) || !ch) return false;
		if (pos<entry.size() && (entry[pos++]!='/' || !number(entry,pos,128,program))) return false;
		if (pos!=entry.size()) return false;
		channel=ch;
		preset=program;
		return true;
	}
	// V4 stores two decimal byte counts, converted to Paula words on
	// import. Only apply a loop when it fits the newly loaded sample.
	static bool loop(const std::string &entry,unsigned frames,unsigned &start,unsigned &length)
	{
		size_t pos=entry.find("::");
		if (pos==std::string::npos) return false;
		pos+=2;
		unsigned offset,count;
		if (!number(entry,pos,131071,offset) || pos==entry.size() || entry[pos++]!='/' ||
		    !number(entry,pos,131071,count) || pos!=entry.size()) return false;
		offset&=~1u;
		count&=~1u;
		if (count<2 || offset+count>frames) return false;
		start=offset;
		length=count;
		return true;
	}
	static bool validName(const std::string &entry)
	{
		std::string name=leaf(entry);
		return !name.empty() && name.size()<=255 && entry.size()<=511 &&
			name[0]!='*' && name!="." && name!=".." && printable(entry) &&
			name.find_first_of(":/\\")==std::string::npos;
	}
	static bool validDirectory(const std::string &path)
	{
		if (path.empty() || !printable(path) || path.size()>511 ||
		    path.find("//")!=std::string::npos || path.find('\\')!=std::string::npos) return false;
		// AmigaDOS uses a leading slash to move to a parent directory.
		// POSIX uses it to anchor an absolute path.
#ifdef AMIGA_ARCH
		if (path[0]=='/') return false;
#endif
		size_t colon=path.find(':');
		if (colon!=std::string::npos && (colon!=path.rfind(':') || colon>path.find('/') ||
		    (colon+1<path.size() && path[colon+1]=='/'))) return false;
		std::string parts="/"+path.substr(colon==std::string::npos ? 0 : colon+1)+"/";
		return parts.find("/../")==std::string::npos && parts.find("/./")==std::string::npos;
	}
	struct Directory {
		std::string path;
		std::vector<std::string> names;
		std::string file(const std::string &entry) const
		{
			if (!validDirectory(path) || !validName(entry)) return "";
			return path+(path.back()==':' || path.back()=='/' ? "" : "/")+leaf(entry);
		}
		// Directory scans already contain unique filenames. Compare them
		// with the previous index once, keeping :: loop and MIDI suffixes.
		class Scan {
			Directory &dir;
			std::vector<std::string> existing;
			static std::string fold(std::string name)
			{
				for (auto &ch:name) if (ch>='A' && ch<='Z') ch+='a'-'A';
				return name;
			}
		public:
			explicit Scan(Directory &dir):dir(dir)
			{
				for (const auto &name:dir.names) existing.push_back(fold(leaf(name)));
				std::sort(existing.begin(),existing.end());
			}
			void add(const std::string &name)
			{
				if (validName(name) && leaf(name)==name &&
				    !std::binary_search(existing.begin(),existing.end(),fold(name))) dir.names.push_back(name);
			}
		};
		bool add(const std::string &entry)
		{
			if (!validName(entry)) return false;
			const std::string name=leaf(entry);
			for (const auto &other:names) if (equal(leaf(other),name)) return false;
			names.push_back(entry);
			return true;
		}
	};
	std::vector<Directory> dirs;
	Directory *addDirectory(std::string path)
	{
		if (!validDirectory(path)) return NULL;
		if (path.back()!='/' && path.back()!=':') path+='/';
		if (path.size()>511) return NULL;
		for (auto &dir:dirs) if (equal(path,dir.path)) return &dir;
		dirs.push_back({path,{}});
		return &dirs.back();
	}
	bool read(FILE *file)
	{
		// Commit only after the entire index parses, including its last line.
		std::vector<Directory> parsed;
		std::string line;
		unsigned entries=0;
		for (;;) {
			int c=std::fgetc(file);
			if (c!=EOF && c!='\n') {
				if (line.size()>=513) return false;
				line+=char(c);
				continue;
			}
			if (!line.empty() && line.back()=='\r') line.pop_back();
			if (!line.empty()) {
				if (++entries>65535) return false;
				if (line[0]=='*') {
					if (!validDirectory(line.substr(1))) return false;
					parsed.push_back({line.substr(1),{}});
				} else {
					if (parsed.empty() || !validName(line)) return false;
					parsed.back().names.push_back(line);
				}
				line.clear();
			}
			if (c==EOF) break;
		}
		if (std::ferror(file)) return false;
		dirs.swap(parsed);
		return true;
	}
	bool write(FILE *file) const
	{
		for (const auto &dir:dirs) {
			if (std::fprintf(file,"*%s\n",dir.path.c_str())<0) return false;
			for (const auto &name:dir.names)
				if (std::fprintf(file,"%s\n",name.c_str())<0) return false;
		}
		return std::fflush(file)==0;
	}
};
#endif
