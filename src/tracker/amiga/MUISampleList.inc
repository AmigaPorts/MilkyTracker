// SLIST replaces the pattern area independently of the upper tool page.
class SampleListPanel : private ClassicLists, public NativeLibrary
{
	Object *nameProp,*dirProp,*status,*delName,*delDir,*delFile;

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

	void setFirstRow(int id,int row) override
	{
		Object *prop=id==SelectName ? nameProp : dirProp;
		quiet(prop,MUIA_Prop_First,row);
		scrollTo(items(id),prop);
	}

	void showStatus() override
	{
		char line[100];
		describe(line);
		textField(status,line);
		highlight(delName,armed==ForgetName);
		highlight(delDir,armed==ForgetDir);
		highlight(delFile,armed==ArmDelete);
	}
	MEDPaths::Directory *addFolder() override { return browser.addToList(paths); }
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
	Action handle(Action a)
	{
		if (a==ScrollNames || a==ScrollDirs) {
			if (a==ScrollNames) scrollTo(names,nameProp);
			else scrollTo(dirs,dirProp);
			return None;
		}
		return NativeLibrary::handle(a);
	}
} sampleList;
