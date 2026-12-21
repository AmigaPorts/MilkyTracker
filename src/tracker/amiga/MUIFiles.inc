// The FILES page shares the screen with transport and status controls. Directory
// locks are temporary. Browsing never changes the tracker's current directory.
class FileBrowser
{
	struct Entry {
		std::string name;
		long long size;
		bool directory;
	};
	std::vector<Entry> entries;
	std::vector<std::string> volumes;
	Object *drawer, *file, *files, *roots, *disk, *formats[3];
	struct Command { Action action; Object *button; };
	Command commands[6];
	Action pending;
	char directory[512], selected[768];

	static Object *stringField(Action action,int size)
	{
		return bindControl(MUI_NewObject(MUIC_String,StringFrame,InnerSpacing(0,0),
			MUIA_String_MaxLen,size,MUIA_Font,(ULONG)font,TAG_DONE),
			action,MUIA_String_Acknowledge,MUIV_EveryTime);
	}
	static Object *list(Object *&items,Action action,int width)
	{
		items=MUI_NewObject(MUIC_List,InputListFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_List_ConstructHook,MUIV_List_ConstructHook_String,
			MUIA_List_DestructHook,MUIV_List_DestructHook_String,TAG_DONE);
		if (!items) return NULL;
		bindControl(items,action,MUIA_List_Active,MUIV_EveryTime);
		return MUI_NewObject(MUIC_Listview,MUIA_Listview_List,(ULONG)items,
			MUIA_FixWidth,width,TAG_DONE);
	}
	static void fill(Object *list,const char *name)
	{
		DoMethod(list,MUIM_List_InsertSingle,(ULONG)name,MUIV_List_Insert_Bottom);
	}
	static void reset(Object *list)
	{
		SetAttrs(list,MUIA_List_Quiet,TRUE,TAG_DONE);
		DoMethod(list,MUIM_List_Clear);
	}
	static const char *contents(Object *obj)
	{
		return (const char *)value(obj,MUIA_String_Contents);
	}
	void readVolumes()
	{
		volumes.clear();
		const ULONG flags=LDF_VOLUMES|LDF_ASSIGNS|LDF_DEVICES;
		struct DosList *dl=LockDosList(flags|LDF_READ);
		if (dl) {
			while ((dl=NextDosEntry(dl,flags))) {
				const UBYTE *name=(const UBYTE *)BADDR(dl->dol_Name);
				if (name && *name) volumes.push_back(std::string((const char *)name+1,*name)+":");
			}
			UnLockDosList(flags|LDF_READ);
		}
		std::sort(volumes.begin(),volumes.end());
		reset(roots);
		for (const auto &name:volumes) fill(roots,name.c_str());
		SetAttrs(roots,MUIA_List_Quiet,FALSE,TAG_DONE);
	}
public:
	Action format;
	bool editing(ULONG active) const { return active==(ULONG)file || active==(ULONG)drawer; }
	Object *toolbar()
	{
		directory[0]=0;
		format=FormatMED;
		static ClassicPanel<17> panel;
		commands[0]={Open,key(Open,"LOAD SONG")};
		commands[1]={Save,key(Save,"SAVE SONG")};
		commands[2]={LoadInstrument,key(LoadInstrument,"LOAD INSTR")};
		commands[3]={SaveInstrument,key(SaveInstrument,"SAVE INSTR")};
		commands[4]={LoadSample,key(LoadSample,"LOAD SMP")};
		commands[5]={SaveSample,key(SaveSample,"SAVE SMP")};
		// Native save formats occupy the left column. Retain the song and
		// instrument positions and dedicate the right column to sample I/O.
		return panel.make(10,18,448,44,{
			{field("SAVE FORMAT:",0,false,false,&captionFont),12,18,86,8},
			{formats[0]=key(FormatMED,"MED"),12,26,86,12},
			{formats[1]=key(FormatXM,"XM"),12,38,86,12},
			{formats[2]=key(FormatMOD,"MOD"),12,50,86,12},
			{ui.info=key(FileInfo,"INFO"),100,18,34,11},{key(Parent,"UP"),100,29,34,11},
			{commands[0].button,134,18,94,11},{commands[1].button,134,29,94,11},
			{commands[2].button,228,18,94,11},{commands[3].button,228,29,94,11},
			{commands[4].button,322,18,94,11},{commands[5].button,322,29,94,11},
			{key(Rescan,"SCAN"),416,18,42,22},
			{field("DIR:",0,false,false,&captionFont),100,40,34,11},
			{drawer=stringField(Directory,sizeof(directory)),134,40,324,11},
			{field("FILE:",0,false,false,&captionFont),100,51,34,11},
			{file=stringField(AcceptFile,256),134,51,324,11}
		},MUIV_Frame_Text);
	}
	Object *body()
	{
		Object *left=list(files,SelectEntry,452);
		if (left) bindControl(left,EnterEntry,MUIA_Listview_DoubleClick,TRUE);
		disk=field("",0,false,true);
		return group(Vertical,{group(Horizontal,{disk},640,10),
			group(Horizontal,{left,list(roots,SelectVolume,188)})},640,120);
	}
	void begin(Action action)
	{
		pending=action;
		for (const auto &command:commands) highlight(command.button,command.action==pending);
		// Invalidate the previous selection even if the drawer is now unavailable.
		SetAttrs(file,MUIA_String_Contents,(ULONG)"",TAG_DONE);
		scan();
	}
	void scan(const char *requested=NULL)
	{
		if (!*directory) {
#ifdef __amigaos4__
			if (!NameFromLock(GetCurrentDir(),directory,sizeof(directory))) strcpy(directory,"PROGDIR:");
#else
			if (!GetCurrentDirName(directory,sizeof(directory))) strcpy(directory,"PROGDIR:");
#endif
		}
		BPTR lock=Lock((STRPTR)(requested ? requested : directory),ACCESS_READ);
		char resolved[sizeof(directory)];
		bool ok=lock && NameFromLock(lock,resolved,sizeof(resolved));
		if (ok) {
			auto add=[this](const char *name,long long size,bool dir) {
				const char *ext=strrchr(name,'.');
				if (!ext || strcasecmp(ext,".info")) entries.push_back({name,size,dir});
			};
#ifdef __amigaos4__
			APTR context=ObtainDirContextTags(EX_LockInput,lock,EX_DataFields,EXF_NAME|EXF_TYPE|EXF_SIZE,TAG_DONE);
			ok=context!=NULL;
			if (ok) {
				entries.clear();
				while (struct ExamineData *e=ExamineDir(context))
					add(e->Name,e->FileSize,EXD_IS_DIRECTORY(e));
				ReleaseDirContext(context);
			}
#else
			auto *fib=(struct FileInfoBlock *)AllocDosObject(DOS_FIB,NULL);
			ok=fib && Examine(lock,fib) && fib->fib_DirEntryType>0;
			if (ok) {
				entries.clear();
				while (ExNext(lock,fib)) add((const char *)fib->fib_FileName,fib->fib_Size,fib->fib_DirEntryType>0);
			}
			if (fib) FreeDosObject(DOS_FIB,fib);
#endif
		}
		if (!ok) {
			if (lock) UnLock(lock);
			SetAttrs(drawer,MUIA_String_Contents,(ULONG)directory,TAG_DONE);
			message("Could not read the directory.");
			return;
		}
		strcpy(directory,resolved);
		struct InfoData info={};
		char line[100]="Directory loaded";
		if (Info(lock,&info) && info.id_NumBlocks>0)
			snprintf(line,sizeof(line)," Disk %3ld %% full (%lld bytes free)",
				long((long long)info.id_NumBlocksUsed*100/info.id_NumBlocks),
				static_cast<long long>(info.id_NumBlocks-info.id_NumBlocksUsed)*info.id_BytesPerBlock);
		UnLock(lock);
		SetAttrs(disk,MUIA_Text_Contents,(ULONG)line,TAG_DONE);
		std::sort(entries.begin(),entries.end(),[](const Entry &a,const Entry &b) {
			return a.directory!=b.directory ? a.directory : strcasecmp(a.name.c_str(),b.name.c_str())<0;
		});
		SetAttrs(drawer,MUIA_String_Contents,(ULONG)directory,TAG_DONE);
		SetAttrs(file,MUIA_String_Contents,(ULONG)"",TAG_DONE);
		reset(files);
		fill(files,"(Parent Dir)");
		for (const Entry &entry:entries) {
			if (entry.directory) snprintf(line,sizeof(line),"(dir) %.45s",entry.name.c_str());
			else snprintf(line,sizeof(line),"%-40.40s %10lld",entry.name.c_str(),entry.size);
			fill(files,line);
		}
		SetAttrs(files,MUIA_List_Quiet,FALSE,TAG_DONE);
		readVolumes();
		selectFormat(format);
	}
	void selectFormat(Action a)
	{
		format=a;
		for (int i=0;i<3;++i) highlight(formats[i],FormatMED+i==format);
	}
	const char *path()
	{
		if (!*contents(file)) return "";
		strcpy(selected,directory);
		return AddPart(selected,(STRPTR)contents(file),sizeof(selected)) ? selected : "";
	}
	Action handle(Action a)
	{
		if (a==AcceptFile) return pending;
		if (a==Directory) scan(contents(drawer));
		else if (a==Rescan) scan();
		else if (a==SelectVolume) {
			unsigned index=value(roots,MUIA_List_Active);
			if (index<volumes.size()) scan(volumes[index].c_str());
		} else if (a>=FormatMED && a<=FormatMOD) selectFormat(a);
		else {
			unsigned index=a==Parent ? 0 : value(files,MUIA_List_Active);
			if (!index) {
				BPTR lock=Lock(directory,ACCESS_READ);
				BPTR parent=lock ? ParentDir(lock) : 0;
				if (lock) UnLock(lock);
				if (parent) {
					char name[sizeof(directory)];
					if (NameFromLock(parent,name,sizeof(name))) scan(name);
					UnLock(parent);
				}
			} else if (index<=entries.size()) {
				const Entry &e=entries[index-1];
				if (e.directory) {
					char name[sizeof(directory)];
					strcpy(name,directory);
					if (AddPart(name,(STRPTR)e.name.c_str(),sizeof(name))) scan(name);
				} else {
					SetAttrs(file,MUIA_String_Contents,(ULONG)e.name.c_str(),TAG_DONE);
					if (a==EnterEntry) return pending;
				}
			}
		}
		return None;
	}
} browser;
