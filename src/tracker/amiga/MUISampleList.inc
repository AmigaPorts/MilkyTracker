// SLIST replaces the pattern area independently of the upper tool page.
class SampleListPanel : private ClassicLists
{
	MEDPaths paths;
	size_t active, selected;
	std::string filename;
	bool loaded;
	Action armed;
	Object *names,*dirs,*nameProp,*dirProp,*status,*delName,*delDir,*delFile;

	// Topaz is used for both lists. The commands have two spacings and
	// the save destinations use a longer arrow than the transport keys.
	TextFont compact,spaced,caption,destination;
	WORD compactWidths[96],spacedWidths[96],captionWidths[96],destinationWidths[96];
	WORD compactKern[96],destinationKern[96];
	UWORD bits[5][96];
	ULONG glyphs[96];
	void prepareLabels()
	{
		compact=panelKeyFont;
		memcpy(compactWidths,compact.tf_CharSpace,sizeof(compactWidths));
		// The final ST pair touches in INST and LIST.
		compactWidths['T'-32]=6;
		compactKern['T'-32]=-1;
		compact.tf_CharKern=compactKern;
		compact.tf_CharSpace=compactWidths;
		spaced=compact;
		memcpy(spacedWidths,compactWidths,sizeof(spacedWidths));
		spacedWidths[0]=4;
		spaced.tf_CharSpace=spacedWidths;
		caption=spaced;
		memcpy(captionWidths,spacedWidths,sizeof(captionWidths));
		captionWidths[0]=5;
		caption.tf_CharSpace=captionWidths;
		destination=panelFont;
		memcpy(bits,destination.tf_CharData,sizeof(bits));
		memcpy(glyphs,destination.tf_CharLoc,sizeof(glyphs));
		memcpy(destinationWidths,destination.tf_CharSpace,sizeof(destinationWidths));
		int arrow='>'-32;
		glyphs[arrow]=(ULONG(arrow*16)<<16)|9;
		for (int y=0;y<5;++y) bits[y][arrow]=(y==2?511:y&1?60:48)<<7;
		destinationWidths[arrow]=10;
		destinationWidths['D'-32]=7;
		destinationWidths['S'-32]=8;
		destinationKern['S'-32]=1;
		destination.tf_CharKern=destinationKern;
		destinationWidths[':'-32]=2;
		destination.tf_CharData=bits;
		destination.tf_CharLoc=glyphs;
		destination.tf_CharSpace=destinationWidths;
	}

	void arm(Action action)
	{
		armed=action;
		highlight(delName,armed==ForgetName);
		highlight(delDir,armed==ForgetDir);
		highlight(delFile,armed==ArmDelete);
	}
	static bool removeFile(const char *path)
	{
#ifdef __amigaos4__
		return Delete(path);
#else
		return DeleteFile((STRPTR)path);
#endif
	}
	void saveIndex(const char *target)
	{
		BPTR old=Lock((STRPTR)target,ACCESS_READ);
		if (old) {
			UnLock(old);
			if (!confirm("Replace the existing MED_paths list?")) return;
		}
		// AmigaDOS Rename cannot replace an existing file. Finish the new
		// index before moving the old one aside, and roll back on failure.
		std::string temp=std::string(target)+".new", backup=std::string(target)+".bak";
		BPTR pending=Lock((STRPTR)temp.c_str(),ACCESS_READ);
		if (pending) {
			UnLock(pending);
			message("MED_paths.new already exists. Check the unfinished save.");
			return;
		}
		FILE *out=fopen(temp.c_str(),"wb");
		bool ok=out && paths.write(out);
		if (out && fclose(out)) ok=false;
		if (ok && old) ok=Rename((STRPTR)target,(STRPTR)backup.c_str());
		if (ok && !Rename((STRPTR)temp.c_str(),(STRPTR)target)) {
			if (old) Rename((STRPTR)backup.c_str(),(STRPTR)target);
			ok=false;
		}
		if (ok && old) removeFile(backup.c_str());
		if (!ok) {
			if (out) removeFile(temp.c_str());
			message("Could not save MED_paths. Check the disk and MED_paths.bak.");
		}
	}
	void deleteFile()
	{
		auto *dir=current();
		if (!dir || selected>=dir->names.size() || filename.empty()) return;
		// DeleteFile also accepts empty directories. Only offer to delete
		// regular files, and display the complete path as data.
		bool regular=false;
#ifdef __amigaos4__
		struct ExamineData *info=ExamineObjectTags(EX_StringName,filename.c_str(),TAG_DONE);
		if (info) {
			regular=EXD_IS_FILE(info);
			FreeDosObject(DOS_EXAMINEDATA,info);
		}
#else
		BPTR lock=Lock((STRPTR)filename.c_str(),ACCESS_READ);
		if (lock) {
			auto *info=(struct FileInfoBlock *)AllocDosObject(DOS_FIB,NULL);
			regular=info && Examine(lock,info) && info->fib_DirEntryType==ST_FILE;
			if (info) FreeDosObject(DOS_FIB,info);
			UnLock(lock);
		}
#endif
		if (!regular) { message("Select an existing file."); return; }
		ULONG args[]={(ULONG)filename.c_str()};
		if (MUI_RequestA(application,window,0,(STRPTR)"MilkyTracker",(STRPTR)"_Delete|_Cancel",
		    (STRPTR)"Delete this file from disk?\n%s",args)!=1) return;
		if (!removeFile(filename.c_str())) { message("Could not delete the file."); return; }
		dir->names.erase(dir->names.begin()+selected);
		refresh();
	}
public:
	Object *body()
	{
		static ClassicPanel<18> panel;
		static ClassicPanel<3> leftScroll,rightScroll;
		listFont=*font;
		listFont.tf_YSize=7;
		Object *left=list(names,SelectName,Recessed),*right=list(dirs,SelectDir,Recessed);
		prepareLabels();
		auto button=[this](Action action,const char *label) {
			Object *obj=key(action,label,0,0,action==SavePathsSystem ? &destination : &panelFont);
			if (obj) SetAttrs(obj,MUIA_InnerLeft,4,TAG_DONE);
			return obj;
		};
		return panel.make(2,78,636,118,{
			{framed(status=field("",0,false,true,font),Recessed),10,78,620,11},
			{left,10,90,260,106},{scroll(names,nameProp,ScrollNames,leftScroll),270,90,20,106},
			{right,350,90,260,106},{scroll(dirs,dirProp,ScrollDirs,rightScroll),610,90,20,106},
			{field("NAME",0,false,true,&panelFont),304,90,36,5},
			{button(ListAddName,"ADD"),290,96,30,11},{delName=button(ForgetName,"DEL"),320,96,30,11},
			{field("DIR",0,false,true,&panelFont),311,109,32,5},
			{button(ListAddDir,"ADD"),290,115,30,11},{delDir=button(ForgetDir,"DEL"),320,115,30,11},
			{field("FILE",0,false,true,&panelFont),309,128,35,5},
			{key(ListSaveInstrument,"SAVE INST",0,0,&compact),290,134,60,11},
			{key(ListSaveAll,"SAVE ALL",0,0,&spaced),290,145,60,11},
			{delFile=key(ArmDelete,"DELETE",0,0,&panelFont),290,156,60,11},
			{field("SAVE LIST",0,false,true,&caption),293,169,57,5},
			{key(SavePathsHere,">CD",0,0,&destination),290,175,30,11},{button(SavePathsSystem,">S:"),320,175,30,11}
		},Raised);
	}
	MEDPaths::Directory *current() { return active<paths.dirs.size()?&paths.dirs[active]:NULL; }
	const char *entry()
	{
		auto *dir=current();
		return dir && selected<dir->names.size() ? dir->names[selected].c_str() : NULL;
	}
	const char *path() const { return filename.c_str(); }
	void begin()
	{
		if (!loaded) {
			FILE *file=fopen("MED_paths","rb");
			if (!file) file=fopen("S:MED_paths","rb");
			if (file) {
				if (!paths.read(file)) message("Could not read the MED_paths index.");
				fclose(file);
			}
			loaded=true;
		}
		arm(None);
		refresh(true);
	}
	void refresh(bool rebuildDirs=false)
	{
		if (rebuildDirs) reset(dirs);
		reset(names);
		auto *dir=current();
		unsigned total=0;
		for (const auto &d:paths.dirs) {
			if (rebuildDirs) fill(dirs,d.path.c_str());
			total+=d.names.size();
		}
		if (!dir) {
			if (rebuildDirs) fill(dirs,"No list.");
			textField(status,"No directories in memory!");
		} else {
			if (rebuildDirs) quiet(dirs,MUIA_List_Active,active);
			char line[100];
			snprintf(line,sizeof(line),"Dir %03u/%03u: %-49.49s (%05u/%05u)",unsigned(active+1),
			         unsigned(paths.dirs.size()),dir->path.c_str(),unsigned(dir->names.size()),total);
			textField(status,line);
			for (const auto &name:dir->names) fill(names,name.c_str());
		}
		if (!dir || dir->names.empty()) fill(names,"No entries.");
		if (rebuildDirs) SetAttrs(dirs,MUIA_List_Quiet,FALSE,TAG_DONE);
		SetAttrs(names,MUIA_List_Quiet,FALSE,TAG_DONE);
	}
	bool shortcut(unsigned code)
	{
		LONG top=value(names,MUIA_List_First);
		LONG visible=value(names,MUIA_List_Visible);
		LONG end=std::max<LONG>(0,LONG(value(names,MUIA_List_Entries))-visible);
		switch (code) {
		case 0x3e: --top; break;
		case 0x1e: ++top; break;
		case 0x3f: top-=visible; break;
		case 0x1f: top+=visible; break;
		case 0x3d: top=0; break;
		case 0x1d: top=end; break;
		default: return false;
		}
		SetAttrs(nameProp,MUIA_Prop_First,std::max<LONG>(0,std::min(top,end)),TAG_DONE);
		return true;
	}
	Action handle(Action a)
	{
		if (a==ScrollNames || a==ScrollDirs) {
			if (a==ScrollNames) scrollTo(names,nameProp);
			else scrollTo(dirs,dirProp);
			return None;
		}
		if (a==ForgetName || a==ForgetDir || a==ArmDelete) {
			arm(armed==a ? None : a);
			if (current()) quiet(dirs,MUIA_List_Active,armed==ForgetDir ? MUIV_List_Active_Off : active);
			quiet(names,MUIA_List_Active,MUIV_List_Active_Off);
			return None;
		}
		auto *dir=current();
		if (a==SelectDir) {
			size_t i=value(dirs,MUIA_List_Active);
			if (i>=paths.dirs.size() || (i==active && armed!=ForgetDir)) return None;
			if (armed==ForgetDir) {
				paths.dirs.erase(paths.dirs.begin()+i);
				if (active && (i<active || active==paths.dirs.size())) --active;
			} else active=i;
			refresh(armed==ForgetDir);
			arm(None);
		} else if (a==SelectName) {
			selected=value(names,MUIA_List_Active);
			if (!dir || selected>=dir->names.size()) return None;
			Action mode=armed;
			arm(None);
			if (mode==ForgetName) {
				dir->names.erase(dir->names.begin()+selected);
				refresh();
			} else {
				filename=dir->file(dir->names[selected]);
				if (filename.empty()) return None;
				if (mode==ArmDelete) return ListDeleteFile;
				const char *ext=strrchr(filename.c_str(),'.');
				return ext && !strcasecmp(ext,".xi") ? LoadInstrument : LoadSample;
			}
		} else {
			arm(None);
			return a;
		}
		return None;
	}
	void diskCommand(Action action)
	{
		if (action==ListAddDir) {
			auto *added=browser.addToList(paths);
			if (added) {
				active=added-paths.dirs.data();
				refresh(true);
			}
		} else if (action==ListDeleteFile) deleteFile();
		else saveIndex(action==SavePathsHere ? "MED_paths" : "S:MED_paths");
	}
} sampleList;
