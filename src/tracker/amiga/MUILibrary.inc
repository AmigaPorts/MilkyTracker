// FILES and SLIST enumerate AmigaDOS drawers without changing CurrentDir.
template<class Add>
static bool readDrawer(BPTR lock,Add add)
{
#ifdef __amigaos4__
	APTR context=ObtainDirContextTags(EX_LockInput,lock,EX_DataFields,EXF_NAME|EXF_TYPE|EXF_SIZE,TAG_DONE);
	bool ok=context!=NULL;
	if (ok) {
		while (struct ExamineData *e=ExamineDir(context))
			add(e->Name,e->FileSize,EXD_IS_DIRECTORY(e));
		ReleaseDirContext(context);
	}
#else
	auto *fib=(struct FileInfoBlock *)AllocDosObject(DOS_FIB,NULL);
	bool ok=fib && Examine(lock,fib) && fib->fib_DirEntryType>0;
	if (ok) {
		while (ExNext(lock,fib)) add((const char *)fib->fib_FileName,fib->fib_Size,fib->fib_DirEntryType>0);
	}
	if (fib) FreeDosObject(DOS_FIB,fib);
#endif
	return ok;
}

class NativeLibrary : public MEDLibrary, protected TrackerUILists
{
protected:
	Object *names=nullptr,*dirs=nullptr;
	Object *items(int id) const { return id==SelectName ? names : dirs; }
	int selectedRow(int id) const override { return LONG(value(items(id),MUIA_List_Active)); }
	int firstRow(int id) const override { return LONG(value(items(id),MUIA_List_First)); }
	int visibleRows(int id) const override { return LONG(value(items(id),MUIA_List_Visible)); }
	void setFirstRow(int id,int row) override
	{
		DoMethod(items(id),MUIM_List_Jump,row<firstRow(id) ? row : row+std::max(1,visibleRows(id))-1);
	}
	void selectRow(int id,int row) override
	{
		DoMethod(items(id),MUIM_NoNotifySet,MUIA_List_Active,row<0 ? MUIV_List_Active_Off : row);
	}
	void beginList(int id) override
	{
		SetAttrs(items(id),MUIA_List_Quiet,TRUE,TAG_DONE);
		selectRow(id,-1);
		DoMethod(items(id),MUIM_List_Clear);
	}
	void appendRow(int id,const char *label) override
	{
		DoMethod(items(id),MUIM_List_InsertSingle,(ULONG)label,MUIV_List_Insert_Bottom);
	}
	void endList(int id) override { SetAttrs(items(id),MUIA_List_Quiet,FALSE,TAG_DONE); }
private:
	virtual void showStatus()=0;
	virtual MEDPaths::Directory *addFolder()=0;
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
			if (!confirm("Replace MED_paths?")) return;
		}
		// AmigaDOS Rename cannot replace an existing file. Finish the new
		// index before moving the old one aside, and roll back on failure.
		std::string temp=std::string(target)+".new", backup=std::string(target)+".bak";
		BPTR pending=Lock((STRPTR)temp.c_str(),ACCESS_READ);
		if (pending) {
			UnLock(pending);
			message("MED_paths.new already exists.\nCheck the unfinished save.");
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
			message("Could not save MED_paths.\nCheck the disk and MED_paths.bak.");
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
		// Show the complete path, even on a 320-pixel public screen.
		const std::string approved=filename;
		std::string display=approved;
		const size_t columns=smallLayout ? 32 : 68;
		for (size_t i=columns;i<display.size();i+=columns+1) display.insert(i,"\n");
		ULONG args[]={(ULONG)display.c_str()};
		if (MUI_RequestA(application,requestWindow(),0,(STRPTR)"MilkyTracker",(STRPTR)"_Delete|_Cancel",
		    (STRPTR)"Delete this file from disk?\n%s",args)!=1) return;
		if (!removeSelected(approved,removeFile)) { message("Could not delete the file."); return; }
		refresh();
	}
public:
	void begin()
	{
		if (!beginIndex("S:MED_paths")) message("Could not read the MED_paths index.");
		refresh(true);
	}
	void refresh(bool rebuildDirs=false,bool resetNames=false)
	{
		populate(*this,rebuildDirs,resetNames);
		showStatus();
	}
	bool shortcut(unsigned code) { return scrollNames(*this,code); }
	Action handle(Action a)
	{
		const auto result=activate(*this,a);
		showStatus();
		return result;
	}
	void diskCommand(Action action)
	{
		if (action==ListAddDir) {
			auto *added=addFolder();
			if (added) {
				active=added-paths.dirs.data();
				refresh(true,true);
			}
		} else if (action==ListDeleteFile) deleteFile();
		else saveIndex(action==SavePathsHere ? "MED_paths" : "S:MED_paths");
	}
};
