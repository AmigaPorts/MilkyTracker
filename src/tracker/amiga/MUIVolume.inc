// The v4 VOL page has a bank of sixteen recessed selectors. Both numeric
// fields are real MUI strings, separate from the instrument's sample level.
class VolumePanel : private TrackerUIUpdates
{
	ClassicPanel<48> panel;
	ClassicPanel<1> boxes[2];
	Object *tracks[16], *selected, *entries[2], *range;
	TextFont arrows;
	ULONG locations[6];
	UWORD bits[8][6];
	Object *trackSteps[4];
	UBYTE mapping[2];

	void prepareArrows()
	{
		arrows=small;
		arrows.tf_LoChar='A';
		arrows.tf_HiChar='E';
		arrows.tf_XSize=12;
		arrows.tf_YSize=8;
		arrows.tf_Baseline=6;
		arrows.tf_CharData=bits;
		arrows.tf_CharLoc=locations;
		arrows.tf_Modulo=sizeof(bits[0]);
		for (int i=0;i<6;++i) locations[i]=(ULONG(i*16)<<16)|12;
	}

	const char *glyph(const TrackerUI::Item &item,int i)
	{
		static const char *const letters[]={"A","B","C","D","E"};
		const UBYTE *rows=item.bitmap->bits;
		for (int y=0;y<8;++y) bits[y][i]=(rows[2*y]<<8)|rows[2*y+1];
		return letters[i];
	}

	Object *brand(const TrackerUI::Bitmap &image)
	{
		mapping[0]=pen(Paper);
		mapping[1]=pen(Ink);
		return MUI_NewObject(MUIC_Bodychunk,NoFrame,InnerSpacing(0,0),
			MUIA_Bitmap_Width,image.width,MUIA_Bitmap_Height,image.height,MUIA_Bodychunk_Depth,1,
			MUIA_Bitmap_MappingTable,(ULONG)mapping,MUIA_Bodychunk_Body,(ULONG)image.bits,TAG_DONE);
	}

	static Object *caption(const char *text)
	{
		return field(text,0,false,true,&panelFont);
	}

	Object *track(int i)
	{
		tracks[i]=key(Action(VolumeTrack0+i),"64",0,0,font);
		if (tracks[i]) SetAttrs(tracks[i],MUIA_UserData,Recessed,TAG_DONE);
		return tracks[i];
	}

	Object *entry(const TrackerUI::Item &item)
	{
		const int i=item.id==SetMasterVolume;
		const MEDNumberField f(item);
		Object *obj=MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,f.digits+1,MUIA_String_Accept,(ULONG)"0123456789",
			MUIA_CycleChain,TRUE,TAG_DONE);
		entries[i]=bindControl(obj,Action(item.id),MUIA_String_Acknowledge,MUIV_EveryTime);
		WORD left=item.x+f.left;
		return boxes[i].make(left,item.y+1,f.width,item.height-2,
			{{obj,left,WORD(item.y+f.top),WORD(f.width),8}},Recessed);
	}

public:
	Object *make()
	{
		prepareArrows();
		return nativeMEDPage(panel,VolumePage,[&](const TrackerUI::Item &item)->Object * {
			const auto action=Action(item.id);
			if (action==None) return caption(item.text);
			if (action>=VolumeTrack0 && action<VolumeTrack0+16) return track(action-VolumeTrack0);
			const int i=MEDVolumeView::arrow(action);
			if (i>=0) {
				Object *button=key(action,glyph(item,i),0,0,&arrows,true);
				if (action<MasterDown10) trackSteps[i]=button;
				return button;
			}
			switch (action) {
			case TrackBank: return range=caption(item.text);
			case MasterArrow: return field(glyph(item,4),0,false,true,&arrows);
			case SelectedTrack: return selected=framed(field(item.text,0,false,false,font),Recessed);
			case SetTrackVolume: case SetMasterVolume: return entry(item);
			case VolumeDivider: return MUI_NewObject(MUIC_Rectangle,NoFrame,MUIA_Background,MUII_FILL,TAG_DONE);
			case VolumeLogo: return brand(*item.bitmap);
			default: return key(action,item.text,0,0,&small);
			}
		});
	}

	bool editing(ULONG active) const
	{
		return ui.page==VolumePage-PlayPage && (active==(ULONG)entries[0] || active==(ULONG)entries[1]);
	}

	Action acknowledge(Action action)
	{
		auto *field=entries[action==SetMasterVolume];
		input=MEDVolumeView::clamp(atoi((const char *)value(field,MUIA_String_Contents)));
		quiet(field,MUIA_String_Integer,input);
		return action;
	}

	void update(const View &v,const View &old,bool all)
	{
		v.volume.update(*this,all ? nullptr : &old.volume);
	}

private:
	void setLabel(int id,const char *label) override
	{
		if (id==TrackBank)
			SetAttrs(range,MUIA_Font,(ULONG)(label[0]=='0'?&panelFont:&panelKeyFont),
			         MUIA_Text_Contents,(ULONG)label,TAG_DONE);
		else textField(selected,label);
	}
	void setButtonText(int id,const char *label) override { textField(tracks[id-VolumeTrack0],label); }
	void select(int id,bool on) override
	{
		auto *button=tracks[id-VolumeTrack0];
		if (windowed || twoPlanes) highlight(button,on);
		else SetAttrs(button,MUIA_Text_PreParse,(ULONG)(on?"\33c\332":"\33c\338"),TAG_DONE);
	}
	void setEnabled(int id,bool enabled) override
	{
		Object *obj=id<=VolumeTrack15 ? tracks[id-VolumeTrack0] : id==SetTrackVolume ? entries[0] :
		            trackSteps[MEDVolumeView::arrow(id)];
		SetAttrs(obj,MUIA_Disabled,!enabled,TAG_DONE);
	}
	void setValue(int id,int level,int) override
	{
		quiet(entries[id==SetMasterVolume],MUIA_String_Integer,level);
	}
};

static VolumePanel volumePanel;
