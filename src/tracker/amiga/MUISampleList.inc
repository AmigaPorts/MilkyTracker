// SLIST replaces the pattern area independently of the upper tool page.
class SampleListPanel : private ClassicLists, public MEDLibrary
{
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

	void showMode()
	{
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
		prepareLabels();
		return nativeMEDPage(panel,SampleList,[this](const TrackerUI::Item &item) -> Object * {
			const auto action=Action(item.id);
			const char *label=item.text;
			switch (action) {
			case LibraryStatus: return framed(status=field("",0,false,true,font),Recessed);
			case SelectName: return list(names,SelectName,Recessed);
			case ScrollNames: return scroll(names,nameProp,ScrollNames,leftScroll);
			case SelectDir: return list(dirs,SelectDir,Recessed);
			case ScrollDirs: return scroll(dirs,dirProp,ScrollDirs,rightScroll);
			case None: return field(label,0,false,true,strcmp(label,"SAVE LIST") ? &panelFont : &caption);
			case ListSaveInstrument: return key(action,label,0,0,&compact);
			case ListSaveAll: return key(action,label,0,0,&spaced);
			case ArmDelete: return delFile=key(action,label,0,0,&panelFont);
			case SavePathsHere: return key(action,label,0,0,&destination);
			default: break;
			}
			Object *obj=key(action,label,0,0,action==SavePathsSystem ? &destination : &panelFont);
			if (obj) SetAttrs(obj,MUIA_InnerLeft,4,TAG_DONE);
			if (action==ForgetName) delName=obj;
			if (action==ForgetDir) delDir=obj;
			return obj;
		});
	}
	void begin()
	{
		if (!beginIndex("S:MED_paths")) message("Could not read the MED_paths index.");
		showMode();
		refresh(true);
	}
	void refresh(bool rebuildDirs=false)
	{
		if (rebuildDirs) {
			reset(dirs);
			for (const auto &d:paths.dirs) fill(dirs,d.path.c_str());
			if (!current()) fill(dirs,"No list.");
			else quiet(dirs,MUIA_List_Active,active);
			SetAttrs(dirs,MUIA_List_Quiet,FALSE,TAG_DONE);
		}
		reset(names);
		char line[100];
		describe(line);
		textField(status,line);
		auto *dir=current();
		if (dir) for (const auto &name:dir->names) fill(names,name.c_str());
		if (!dir || dir->names.empty()) fill(names,"No entries.");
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
		const Action mode=armed;
		const size_t before=active;
		auto result=choose(a,a==SelectName ? value(names,MUIA_List_Active) :
		                     a==SelectDir ? value(dirs,MUIA_List_Active) : 0);
		showMode();
		if (a==ForgetName || a==ForgetDir || a==ArmDelete) {
			if (current()) quiet(dirs,MUIA_List_Active,armed==ForgetDir ? MUIV_List_Active_Off : active);
			quiet(names,MUIA_List_Active,MUIV_List_Active_Off);
		} else if (a==SelectDir && (active!=before || (mode==ForgetDir && !armed)))
			refresh(mode==ForgetDir);
		else if (a==SelectName && mode==ForgetName && !armed) refresh();
		return result;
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
