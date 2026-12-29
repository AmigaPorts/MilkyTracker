// The synth is a secondary MUI window on the same screen. The application
// loop keeps servicing Paula and AHI while a program is being edited.
namespace {
class NativeSynth
{
	using Messages=MEDMessageEditor;
	using Map=MEDMapEditor;
	enum { Choose=0x20000, Back, Forward, Apply, Cancel, Parameter, Entry=Parameter+SynthEditorModel::Rows,
	       MessageItem=Entry+SynthEditorModel::Rows, MapItem=MessageItem+Messages::Items };
	Object *mapRows[Map::Rows],*mapButtons[Map::Buttons];
	Object *body,*items[Messages::Items];
	int fileOp=0;
	bool saving() const { return model->mapEditor() ? fileOp==Map::Save : fileOp==Messages::SaveFile; }
#ifdef MILKY_MUI_OCTAMED
	bool browsing=false;
	Action returnPage=None,returnCommand=None;
	Action browse(ULONG id)
	{
		if (id==CancelMessage) {
			fileOp=0; // Cancel
			return MessageFile;
		}
		if (id>=Directory && id<=Rescan) id=browser.handle(Action(id));
		if (id==(saving() ? SaveMessage : LoadMessage)) {
			if (*browser.path()) return MessageFile;
			browser.focusFile();
		}
		return None;
	}
#endif
	std::unique_ptr<SynthEditorModel> model;
	Object *dialog=NULL,*mode,*status,*prev,*next,*apply,*cancel;
	Object *name[SynthEditorModel::Rows],*sliders[SynthEditorModel::Rows],*number[SynthEditorModel::Rows];

	static Object *caption(int width)
	{
		return MUI_NewObject(MUIC_Text,MUIA_Font,(ULONG)font,InnerSpacing(0,0),
			MUIA_Text_SetMin,FALSE,width?MUIA_FixWidth:TAG_IGNORE,width,TAG_DONE);
	}
	static void notifyDialog(Object *obj,ULONG attr,ULONG id)
	{
		DoMethod(obj,MUIM_Notify,attr,attr==MUIA_Pressed ? FALSE : MUIV_EveryTime,
		         application,2,MUIM_Application_ReturnID,id);
	}
	Object *messagePage()
	{
		TagItem rows[Messages::LayoutRows+2]={{MUIA_Group_Spacing,1}};
		for (int row=0;row<Messages::LayoutRows;++row) {
			TagItem tags[Messages::Items+3]={{MUIA_Group_Horiz,TRUE},{MUIA_Group_Spacing,2}};
			int n=2;
			for (const auto &spec:Messages::layout()) {
				if (spec.y!=row) continue;
				int id=spec.id;
				Object *&obj=items[id];
				if (id<Messages::Fields) {
					const char *accept=id>=Messages::Hex ? "0123456789ABCDEFabcdef " : "0123456789";
					obj=MUI_NewObject(MUIC_String,StringFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
						MUIA_String_MaxLen,spec.limit+1,MUIA_CycleChain,TRUE,
						id==Messages::Name?TAG_IGNORE:MUIA_String_Accept,(ULONG)accept,
						MUIA_HorizWeight,spec.width,TAG_DONE);
				} else if (id<Messages::NumberLabel) obj=button(spec.label);
				else {
					obj=caption(spec.width*3/2);
					if (obj) SetAttrs(obj,MUIA_Text_Contents,(ULONG)spec.label,TAG_DONE);
				}
				tags[n++]={MUIA_Group_Child,(ULONG)obj};
			}
			rows[row+1]={MUIA_Group_Child,(ULONG)MUI_NewObjectA(MUIC_Group,tags)};
		}
		return MUI_NewObjectA(MUIC_Group,rows);
	}
	bool readFields(bool leaving)
	{
		if (auto *messages=model->messageEditor()) {
			const char *fields[Messages::Fields];
			for (int i=0;i<Messages::Fields;++i)
				fields[i]=(const char *)value(items[i],MUIA_String_Contents);
			const char *error=messages->read(fields);
			if (!error && leaving && (error=model->leaveError())) refresh();
			if (!error) return true;
			SetAttrs(status,MUIA_Text_Contents,(ULONG)error,TAG_DONE);
			return false;
		}
		// Changing the wave can change the bounds and defaults of the
		// remaining fields. Do not feed stale values back into the model.
		for (int i=0;i<SynthEditorModel::Rows;++i) {
			auto f=model->field(i);
			if (!*f.name || f.min==f.max) continue;
			const char *text=(const char *)value(number[i],MUIA_String_Contents);
			char *end=NULL;
			long n=strtol(text,&end,f.hex ? 16 : 10);
			if (text==end || *end || n<f.min || n>f.max) {
				SetAttrs(status,MUIA_Text_Contents,(ULONG)"Value outside range. Correct the selected field.",TAG_DONE);
				SetAttrs(dialog,MUIA_Window_ActiveObject,(ULONG)number[i],TAG_DONE);
				return false;
			}
			if (n!=f.value) {
				model->change(i,n);
				if ((!i && model->waveTools()) || (model->mapEditor() && i<2)) {
					refresh();
					return false;
				}
			}
		}
		if (leaving && model->leaveError()) {
			SetAttrs(status,MUIA_Text_Contents,(ULONG)model->leaveError(),TAG_DONE);
			return false;
		}
		return true;
	}
	void refresh()
	{
		char text[80];
		model->describe(text,sizeof(text));
		SetAttrs(status,MUIA_Text_Contents,(ULONG)text,TAG_DONE);
		const bool recording=model->capturing();
		SetAttrs(mode,MUIA_Disabled,recording,TAG_DONE);
		SetAttrs(apply,MUIA_Disabled,recording,TAG_DONE);
		SetAttrs(prev,MUIA_Disabled,recording || model->page()==0,TAG_DONE);
		SetAttrs(next,MUIA_Disabled,recording || model->page()+1==model->pages(),TAG_DONE);
		auto *messages=model->messageEditor();
		SetAttrs(body,MUIA_Group_ActivePage,messages?1:0,TAG_DONE);
		if (messages) {
			for (int i=0;i<Messages::Items;++i) {
				if (i<Messages::NumberLabel)
					SetAttrs(items[i],MUIA_Disabled,!messages->enabled(i),TAG_DONE);
				if (const char *label=messages->buttonText(i))
					SetAttrs(items[i],MUIA_Text_Contents,(ULONG)label,TAG_DONE);
				if (i<Messages::Fields || i>=Messages::Address) {
					messages->format(i,text,sizeof(text));
					SetAttrs(items[i],MUIA_NoNotify,TRUE,i<Messages::Fields?MUIA_String_Contents:MUIA_Text_Contents,
					         (ULONG)text,TAG_DONE);
				}
			}
			return;
		}
		auto *map=model->mapEditor();
		for (auto *row:mapRows) SetAttrs(row,MUIA_Group_ActivePage,map?1:0,TAG_DONE);
		if (map) for (int i=0;i<Map::Buttons;++i)
			SetAttrs(mapButtons[i],MUIA_Disabled,!map->enabled(i),MUIA_Text_Contents,(ULONG)map->label(i),TAG_DONE);
		for (int i=0;i<SynthEditorModel::Rows;++i) {
			auto f=model->field(i);
			SetAttrs(name[i],MUIA_Text_Contents,(ULONG)f.name,TAG_DONE);
			SetAttrs(sliders[i],MUIA_NoNotify,TRUE,MUIA_Disabled,!*f.name || f.min==f.max,
				MUIA_Numeric_Min,f.min,MUIA_Numeric_Max,f.max>f.min?f.max:f.min+1,MUIA_Numeric_Value,f.value,TAG_DONE);
			snprintf(text,sizeof(text),f.hex?"%02X":"%d",f.value);
			SetAttrs(number[i],MUIA_NoNotify,TRUE,MUIA_Disabled,!*f.name || f.min==f.max,
				MUIA_String_Accept,(ULONG)(f.hex?"0123456789ABCDEFabcdef":"0123456789-"),
				MUIA_String_Contents,(ULONG)(*f.name?text:""),TAG_DONE);
		}
	}
public:
	bool active() const { return dialog!=NULL; }
	void updateStatus()
	{
		if (!model) return;
		if (model->captureComplete()) { refresh(); return; }
		if (!model->statusChanged()) return;
		// Leave the active string gadget and its uncommitted text alone.
		char text[80];
		model->describe(text,sizeof(text));
		SetAttrs(status,MUIA_Text_Contents,(ULONG)text,TAG_DONE);
	}
	void open(ModuleEditor &doc,PlayerMaster &master,Action action)
	{
		if (active()) return;
		model.reset(new SynthEditorModel(doc,master));
		if (action==MessageEditor) model->select(SynthEditorModel::MidiMessages);
		if (action==MEDSynth) model->selectMED(MEDProgram::Type::Synth);
		if (action==MEDHybrid) model->selectMED(MEDProgram::Type::Hybrid);
		static const char *names[SynthEditorModel::ModeCount+1];
		for (int i=0;i<SynthEditorModel::ModeCount;++i) names[i]=SynthEditorModel::label(i);
		mode=cycle(names,model->mode());
		const bool scroll=classicScreen->Width<600;
		prev=button(scroll ? "<" : "_Prev");
		next=button(scroll ? ">" : "_Next");
		apply=button("_Apply");
		cancel=button("_Cancel");
		Object *header=MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
			Child,(ULONG)mode,Child,(ULONG)prev,Child,(ULONG)next,TAG_DONE);
		Object *footer=MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
			Child,(ULONG)apply,Child,(ULONG)cancel,TAG_DONE);
		status=caption(0);
		TagItem tags[SynthEditorModel::Rows+2]={{MUIA_Group_Spacing,1}};
		for (int i=0;i<SynthEditorModel::Rows;++i) {
			name[i]=caption(168);
			number[i]=MUI_NewObject(MUIC_String,StringFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
				MUIA_String_MaxLen,6,MUIA_FixWidth,48,MUIA_CycleChain,TRUE,TAG_DONE);
			sliders[i]=MUI_NewObject(MUIC_Slider,SliderFrame,InnerSpacing(0,0),
				MUIA_Slider_Horiz,TRUE,MUIA_Font,(ULONG)font,MUIA_Numeric_Format,(ULONG)" ",
				MUIA_Numeric_Min,0,MUIA_Numeric_Max,255,MUIA_FixWidth,224,TAG_DONE);
			Object *row=MUI_NewObject(MUIC_Group,MUIA_Group_Horiz,TRUE,
				Child,(ULONG)name[i],Child,(ULONG)sliders[i],Child,(ULONG)number[i],TAG_DONE);
			const int line=i-(SynthEditorModel::Rows-Map::Rows);
			if (line>=0) {
				TagItem buttons[Map::Columns+2]={{MUIA_Group_Horiz,TRUE}};
				for (int j=0;j<Map::Columns;++j) {
					int index=line*Map::Columns+j;
					mapButtons[index]=button(Map::defaultLabel(index));
					buttons[j+1]={MUIA_Group_Child,(ULONG)mapButtons[index]};
				}
				mapRows[line]=row=MUI_NewObject(MUIC_Group,MUIA_Group_PageMode,TRUE,
					Child,(ULONG)row,Child,(ULONG)MUI_NewObjectA(MUIC_Group,buttons),TAG_DONE);
			}
			tags[i+1]={MUIA_Group_Child,(ULONG)row};
		}
		body=MUI_NewObject(MUIC_Group,MUIA_Group_PageMode,TRUE,MUIA_Group_Spacing,0,
			Child,(ULONG)MUI_NewObjectA(MUIC_Group,tags),Child,(ULONG)messagePage(),TAG_DONE);
		// Keep the mode, status and Apply/Cancel accessible at 320x240.
		Object *fields=scroll && body ? scrollable(body) : body;
		if (!fields) {
			MUI_DisposeObject(header);
			MUI_DisposeObject(status);
			MUI_DisposeObject(footer);
			model.reset();
			return;
		}
		Object *root=MUI_NewObject(MUIC_Group,MUIA_Group_Spacing,1,Child,(ULONG)header,
			Child,(ULONG)status,Child,(ULONG)fields,Child,(ULONG)footer,TAG_DONE);
		if (!root) { model.reset(); return; }
		dialog=MUI_NewObject(MUIC_Window,MUIA_Window_Screen,(ULONG)classicScreen,
			MUIA_Window_Title,(ULONG)"MilkyTracker - Instrument synth",MUIA_Window_SizeGadget,scroll,
			scroll?MUIA_Window_Width:TAG_IGNORE,MUIV_Window_Width_Screen(96),
			scroll?MUIA_Window_Height:TAG_IGNORE,MUIV_Window_Height_Screen(94),
			MUIA_Window_RootObject,(ULONG)root,TAG_DONE);
		if (!dialog) { MUI_DisposeObject(root); model.reset(); return; }
		DoMethod(application,OM_ADDMEMBER,(ULONG)dialog);
		notifyDialog(dialog,MUIA_Window_CloseRequest,Cancel);
		notifyDialog(mode,MUIA_Cycle_Active,Choose);
		notifyDialog(prev,MUIA_Pressed,Back);
		notifyDialog(next,MUIA_Pressed,Forward);
		notifyDialog(apply,MUIA_Pressed,Apply);
		notifyDialog(cancel,MUIA_Pressed,Cancel);
		for (int i=0;i<Map::Buttons;++i) notifyDialog(mapButtons[i],MUIA_Pressed,MapItem+i);
		for (int i=0;i<Messages::NumberLabel;++i)
			notifyDialog(items[i],i<Messages::Fields?MUIA_String_Acknowledge:MUIA_Pressed,MessageItem+i);
		for (int i=0;i<SynthEditorModel::Rows;++i) {
			notifyDialog(sliders[i],MUIA_Numeric_Value,Parameter+i);
			notifyDialog(number[i],MUIA_String_Acknowledge,Entry+i);
		}
		refresh();
		SetAttrs(window,MUIA_Window_Sleep,TRUE,TAG_DONE);
		SetAttrs(dialog,MUIA_Window_Open,TRUE,TAG_DONE);
		if (!value(dialog,MUIA_Window_Open)) close();
	}
	// Dispatched through the normal blocking file command, outside the
	// input handler. Both native layouts retain the same modal draft.
	void transferMessage()
	{
		if (!dialog || (!model->messageEditor() && !model->mapEditor())) return;
		auto *map=model->mapEditor();
		const bool save=saving();
		const char *path=nullptr;
#ifdef MILKY_MUI_OCTAMED
		if (classic) {
			if (!browsing) {
				returnPage=ui.welcome ? About : ui.active;
				browsing=true;
				SetAttrs(dialog,MUIA_Window_Open,FALSE,TAG_DONE);
				SetAttrs(window,MUIA_Window_Sleep,FALSE,MUIA_Window_Activate,TRUE,TAG_DONE);
				returnCommand=browser.currentCommand();
				browser.chooseMap(map!=nullptr);
				Action pick=save ? SaveMessage : LoadMessage;
				// FILES -> MSG keeps the selected filename and scroll position.
				if (returnPage==FilePage) browser.selectCommand(pick);
				else classicAction(FilePage,pick);
				redraw=true;
				return;
			}
			if (fileOp) path=browser.path();
		}
#endif
#ifdef MILKY_MUI_STANDARD
		if (!classic) {
			const char *title=map ? (save?"Save input map":"Load input map") :
			                         (save?"Save MIDI message":"Load MIDI message");
			path=requestPath(dialog,title,save);
		}
#endif
		const char *notice=nullptr;
		if (save && path && *path && XMFile::exists(path) && MEDSongList(path).multiple())
			notice="Linked MED. Choose another filename.";
		else if (path && *path && (!save || !XMFile::exists(path) ||
		    MUI_RequestA(application,classic?window:dialog,0,"MilkyTracker","_Yes|_No","Replace the existing file?",NULL)==1)) {
			notice=map ? map->transfer(save,path) : model->messageEditor()->transfer(fileOp,path);
			if (!notice && save) notice="MIDI message saved.";
		}
		fileOp=0;
#ifdef MILKY_MUI_OCTAMED
		if (browsing) {
			browsing=false;
			browser.chooseMap(false);
			browser.selectCommand(returnCommand);
			if (returnPage!=FilePage) classicAction(returnPage);
			else if (save && path && *path) browser.scan();
			SetAttrs(window,MUIA_Window_Sleep,TRUE,TAG_DONE);
			SetAttrs(dialog,MUIA_Window_Open,TRUE,TAG_DONE);
			if (!value(dialog,MUIA_Window_Open)) { close(); return; }
			redraw=true;
		}
#endif
		refresh();
		if (notice) SetAttrs(status,MUIA_Text_Contents,(ULONG)notice,TAG_DONE);
	}
	void close()
	{
		if (!dialog) return;
		SetAttrs(dialog,MUIA_Window_Open,FALSE,TAG_DONE);
		DoMethod(application,OM_REMMEMBER,(ULONG)dialog);
		MUI_DisposeObject(dialog);
		dialog=NULL;
		model.reset();
		SetAttrs(window,MUIA_Window_Sleep,FALSE,MUIA_Window_Activate,TRUE,TAG_DONE);
		redraw=true;
	}
	Action handle(ULONG id)
	{
#ifdef MILKY_MUI_OCTAMED
		if (browsing) return browse(id);
#endif
		if (id==Cancel) { close(); return None; }
		if (!readFields(id==Choose)) {
			if (id==Choose) DoMethod(mode,MUIM_NoNotifySet,MUIA_Cycle_Active,model->mode());
			return None;
		}
		if (id==Apply) {
			const char *error=model->apply();
			if (!error) { close(); return SynthApplied; }
			SetAttrs(status,MUIA_Text_Contents,(ULONG)error,TAG_DONE);
			return None;
		}
		if (id==Choose) model->select(value(mode,MUIA_Cycle_Active));
		else if (id==Back || id==Forward) model->turn(id==Back?-1:1);
		else if (id>=MapItem && id<MapItem+Map::Buttons && model->mapEditor()) {
			int item=id-MapItem;
			if (!model->mapEditor()->enabled(item)) return None;
			if (item==Map::Save || item==Map::Load) {
				fileOp=item;
				return MessageFile;
			}
			model->mapEditor()->action(item);
		}
		else if (id>=MessageItem && id<MessageItem+Messages::NumberLabel && model->messageEditor()) {
			int item=id-MessageItem;
			if (item>=Messages::LoadNew && model->messageEditor()->enabled(item)) {
				fileOp=item;
				return MessageFile;
			}
			model->messageAction(item);
		} else if (id>=Parameter && id<Parameter+SynthEditorModel::Rows) {
			int row=id-Parameter;
			model->change(row,value(sliders[row],MUIA_Numeric_Value));
		} else if (id<Entry || id>=Entry+SynthEditorModel::Rows) return None;
		refresh();
		return None;
	}
} synth;
}
