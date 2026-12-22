// Both disk panels use native listviews with separate prop and repeat gadgets.
class ClassicLists
{
protected:
	TextFont listFont;
	// The prop track and each repeat arrow have their own bounds in the
	// FILES layout. MUI keeps the scrolling and selection native.
	Object *list(Object *&items,Action action,Relief border=Raised)
	{
		items=MUI_NewObject(MUIC_List,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)&listFont,
			MUIA_List_ConstructHook,MUIV_List_ConstructHook_String,
			MUIA_List_DestructHook,MUIV_List_DestructHook_String,TAG_DONE);
		if (!items) return NULL;
		bindControl(items,action,MUIA_List_Active,MUIV_EveryTime);
		Object *view=MUI_NewObject(MUIC_Listview,MUIA_Listview_List,(ULONG)items,
			MUIA_Listview_ScrollerPos,MUIV_Listview_ScrollerPos_None,NoFrame,InnerSpacing(0,0),TAG_DONE);
		if (action==SelectEntry) view=bindControl(view,EnterEntry,MUIA_Listview_DoubleClick,TRUE);
		return framed(view,border);
	}
	static Object *scroll(Object *items,Object *&prop,Action action,ClassicPanel<3> &column)
	{
		prop=bindControl(MUI_NewObject(MUIC_Prop,NoFrame,InnerSpacing(0,0),MUIA_Prop_Horiz,FALSE,
		                              MUIA_Prop_Entries,13,MUIA_Prop_Visible,13,TAG_DONE),
		                 action,MUIA_Prop_First,MUIV_EveryTime);
		Object *up=arrowButton(MUII_ArrowUp,20,true), *down=arrowButton(MUII_ArrowDown,20,true);
		Object *box=column.make(0,0,20,106,{
			{framed(prop,Raised),0,0,20,86},{up,0,86,20,10},{down,0,96,20,10}
		});
		if (!box || !items) return box;
		auto link=[&](ULONG attr,ULONG target) {
			DoMethod(items,MUIM_Notify,attr,MUIV_EveryTime,prop,3,MUIM_NoNotifySet,target,MUIV_TriggerValue);
		};
		link(MUIA_List_Entries,MUIA_Prop_Entries);
		link(MUIA_List_Visible,MUIA_Prop_Visible);
		link(MUIA_List_First,MUIA_Prop_First);
		// Timer fires on the initial press as well as on repeats.
		for (Object *button:{up,down}) {
			ULONG step=button==up ? MUIM_Prop_Decrease : MUIM_Prop_Increase;
			DoMethod(button,MUIM_Notify,MUIA_Timer,MUIV_EveryTime,prop,2,step,1);
		}
		return box;
	}
	// On MUI 3.8 setting List_First directly can leave the list unchanged.
	// Jump to the leading or trailing entry without changing selection.
	static void scrollTo(Object *items,Object *prop)
	{
		LONG top=value(prop,MUIA_Prop_First);
		LONG first=value(items,MUIA_List_First);
		LONG visible=value(items,MUIA_List_Visible);
		if (first<0 || visible<=0 || top==first) return;
		DoMethod(items,MUIM_List_Jump,top<first ? top : top+visible-1);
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
};

// The FILES page shares the screen with transport and status controls. Directory
// locks are temporary. Browsing never changes the tracker's current directory.
class FileBrowser : private ClassicLists
{
	struct Entry {
		std::string name;
		long long size;
		bool directory;
	};
	std::vector<Entry> entries;
	std::vector<std::string> volumes;
	Object *drawer, *file, *files, *roots, *disk, *formats[4], *wav, *iff;
	Object *fileProp, *rootProp, *fileTools, *loadMessage, *saveMessage, *loadMap, *saveMap;
	bool choosingMap=false;
	struct Command { Action action; Object *button; };
	Command commands[6];
	Action pending=Open;
	char directory[512], selected[768];

	static Object *stringField(Action action,int size)
	{
		return bindControl(MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),
			MUIA_String_MaxLen,size,MUIA_Font,(ULONG)font,TAG_DONE),
			action,MUIA_String_Acknowledge,MUIV_EveryTime);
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
	bool sampleIFF;
	Action currentCommand() const { return pending; }
	void focusFile() { SetAttrs(window,MUIA_Window_ActiveObject,(ULONG)file,TAG_DONE); }
	bool editing(ULONG active) const { return active==(ULONG)file || active==(ULONG)drawer; }
	Object *toolbar()
	{
		directory[0]=0;
		format=FormatMED;
		sampleIFF=false;
		static ClassicPanel<13> panel;
		static ClassicPanel<5> saveTypes;
		static ClassicPanel<6> samples;
		static ClassicPanel<4> messages,maps;
		static ClassicPanel<1> pathBox, nameBox;
		commands[0]={Open,key(Open,"LOAD SONG")};
		commands[1]={Save,key(Save,"SAVE SONG")};
		commands[2]={LoadInstrument,key(LoadInstrument,"LOAD INSTR")};
		commands[3]={SaveInstrument,key(SaveInstrument,"SAVE INSTR")};
		commands[4]={LoadSample,key(LoadSample,"LOAD")};
		commands[5]={SaveSample,key(SaveSample,"SAVE")};
		// Four nine-line format buttons inside a second bevel. The file
		// operations use MilkyTracker's own exporters and sample editor.
		Object *types=saveTypes.make(12,19,86,43,{
			{field("SAVE FORMAT:",0,false,false,&captionFont),12,19,86,7},
			{formats[0]=key(FormatMED,"MED"),12,26,86,9},
			{formats[1]=key(FormatXM,"XM"),12,35,86,9},
			{formats[2]=key(FormatTMM,"TMM"),12,44,86,9},
			{formats[3]=key(FormatMOD,"MOD"),12,53,86,9}
		},Raised);
		Object *sampleBox=samples.make(359,19,97,20,{
#ifdef SYNTH
			{field("SMP",0,false,false,&captionFont),359,20,31,9},
			{key(MessageEditor,"MSG",0,0,&captionFont),359,29,31,9},
#else
			{field("SMP",0,false),359,20,31,18},
#endif
			{commands[4].button,390,20,33,9},{commands[5].button,423,20,33,9},
			{wav=key(SampleWAV,"WAV"),390,29,33,9},{iff=key(SampleIFF,"IFF"),423,29,33,9}
		},Raised);
		// v4 FILES commands 13/14. Their inner hit areas are x392..420,
		// y21..27 and y30..36. Back returns to the suspended draft.
		Object *messageBox=messages.make(359,19,97,20,{
			{field("MSG",0,false),359,20,31,18},
			{loadMessage=key(LoadMessage,"LOAD",0,0,&captionFont),390,20,33,9},
			{saveMessage=key(SaveMessage,"SAVE",0,0,&captionFont),390,29,33,9},
			{key(CancelMessage,"BACK",0,0,&captionFont),423,20,33,18}
		},Raised);
		// Commands 15/16 occupy the adjacent column (x425..453).
		Object *mapBox=maps.make(359,19,97,20,{
			{field("MAP",0,false),359,20,31,18},
			{key(CancelMessage,"BACK",0,0,&captionFont),390,20,33,18},
			{loadMap=key(LoadMessage,"LOAD",0,0,&captionFont),423,20,33,9},
			{saveMap=key(SaveMessage,"SAVE",0,0,&captionFont),423,29,33,9}
		},Raised);
		fileTools=group(Pages,{sampleBox,messageBox,mapBox});
		// The two native 320x8 string gadgets start one row below the
		// inside of their frames.
		Object *path=pathBox.make(136,42,320,9,{
			{drawer=stringField(Directory,sizeof(directory)),136,43,320,8}
		},Raised);
		Object *name=nameBox.make(136,53,320,9,{
			{file=stringField(AcceptFile,256),136,54,320,8}
		},Raised);
		return nativeMEDPage(panel,FilePage,[&](const TrackerUI::Item &item)->Object * {
			const auto action=Action(item.id);
			if (action==None) return field(item.text,0,false,false,&captionFont);
			switch (action) {
			case SaveFormatGroup: return types;
			case FileInfo: return ui.info=key(action,item.text);
			case Parent: return key(action,item.text);
			case Open: return commands[0].button;
			case Save: return commands[1].button;
			case LoadInstrument: return commands[2].button;
			case SaveInstrument: return commands[3].button;
			case Rescan: return key(action,item.text);
			case FileToolGroup: return fileTools;
			case Directory: return path;
			case AcceptFile: return name;
			default: return key(action,item.text,0,0,&small);
			}
		});
	}
	Object *body()
	{
		static ClassicPanel<5> panel;
		static ClassicPanel<3> fileScroll, volumeScroll;
		// Topaz 8 has seven ink rows. MUI supplies the final interline gap.
		listFont=*font;
		listFont.tf_YSize=7;
		return nativeMEDPage(panel,BrowserPanel,[&](const TrackerUI::Item &item)->Object * {
			switch (item.id) {
			case DiskName: return disk=field("",0,false,true);
			case SelectEntry: return list(files,SelectEntry);
			case ScrollFiles: return scroll(files,fileProp,ScrollFiles,fileScroll);
			case SelectVolume: return list(roots,SelectVolume);
			default: return scroll(roots,rootProp,ScrollRoots,volumeScroll);
			}
		});
	}
	void chooseMap(bool enabled) { choosingMap=enabled; }
	void selectCommand(Action action)
	{
		pending=action;
		const bool picking=action==LoadMessage || action==SaveMessage;
		SetAttrs(fileTools,MUIA_Group_ActivePage,picking ? (choosingMap?2:1) : 0,TAG_DONE);
		if (picking) {
			SetAttrs(choosingMap?loadMap:loadMessage,MUIA_Disabled,action!=LoadMessage,TAG_DONE);
			SetAttrs(choosingMap?saveMap:saveMessage,MUIA_Disabled,action!=SaveMessage,TAG_DONE);
		}
		for (const auto &command:commands) SetAttrs(command.button,MUIA_Disabled,picking,TAG_DONE);
		for (auto *obj:formats) SetAttrs(obj,MUIA_Disabled,picking,TAG_DONE);
		SetAttrs(ui.info,MUIA_Disabled,picking,TAG_DONE);
		highlight(wav,!sampleIFF);
		highlight(iff,sampleIFF);
		for (const auto &command:commands) highlight(command.button,command.action==pending);
	}
	void begin(Action action)
	{
		selectCommand(action);
		// Invalidate the previous selection even if the drawer is now unavailable.
		SetAttrs(file,MUIA_String_Contents,(ULONG)"",TAG_DONE);
		scan();
	}
	bool scan(const char *requested=NULL)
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
			return false;
		}
		strcpy(directory,resolved);
		struct InfoData info={};
		char line[100]="Directory loaded";
		if (Info(lock,&info) && info.id_NumBlocks>0)
			snprintf(line,sizeof(line),"Disk %3ld %% full (%lld bytes free)",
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
			if (entry.directory) snprintf(line,sizeof(line),"(dir) %.46s",entry.name.c_str());
			else snprintf(line,sizeof(line),"%-42.42s %10lld",entry.name.c_str(),entry.size);
			fill(files,line);
		}
		SetAttrs(files,MUIA_List_Quiet,FALSE,TAG_DONE);
		readVolumes();
		selectFormat(format);
		return true;
	}
	MEDPaths::Directory *addToList(MEDPaths &paths)
	{
		if (!scan()) return NULL;
		auto *dir=paths.addDirectory(directory);
		if (!dir) return NULL;
		// The scan already contains unique filesystem names. Avoid a
		// quadratic duplicate search when indexing a large drawer.
		std::vector<std::string> existing;
		for (const auto &name:dir->names) existing.push_back(MEDPaths::leaf(name));
		auto less=[](const std::string &a,const std::string &b) { return strcasecmp(a.c_str(),b.c_str())<0; };
		std::sort(existing.begin(),existing.end(),less);
		for (const auto &entry:entries)
			if (!entry.directory && MEDPaths::validName(entry.name) &&
			    !std::binary_search(existing.begin(),existing.end(),entry.name,less))
				dir->names.push_back(entry.name);
		return dir;
	}
	void selectFormat(Action a)
	{
		format=a;
		for (int i=0;i<4;++i) highlight(formats[i],FormatMED+i==format);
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
		else if (a==ScrollFiles) scrollTo(files,fileProp);
		else if (a==ScrollRoots) scrollTo(roots,rootProp);
		else if (a==SampleWAV || a==SampleIFF) {
			sampleIFF=a==SampleIFF;
			highlight(wav,!sampleIFF);
			highlight(iff,sampleIFF);
		}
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
