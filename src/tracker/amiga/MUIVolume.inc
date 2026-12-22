// The v4 VOL page has a bank of sixteen recessed selectors. Both numeric
// fields are real MUI strings, separate from the instrument's sample level.
class VolumePanel
{
	ClassicPanel<48> panel;
	ClassicPanel<1> boxes[2];
	Object *tracks[16], *selected, *entries[2], *range;
	TextFont arrows;
	ULONG locations[6];
	UWORD bits[8][6];
	UBYTE emblem[45][22], mapping[2];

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
		for (int y=0;y<8;++y) {
			int d=y<4?4-y:y-4;
			if (d<=2) {
				unsigned left=63>>(2*d),right=(63<<(2*d))&63;
				bits[y][0]=(left*65)<<4;
				bits[y][1]=left<<7;
				bits[y][2]=right<<7;
				bits[y][3]=(right*65)<<4;
			}
			bits[y][4]=y<2?0x1f80:((0xfff>>(2*(y-2)))<<(y+2));
		}
	}

	Object *brand()
	{
		// The panel's right side is decorative. Reduce our splash once
		// to a single plane and let MUI own the image and its redraws.
		memset(emblem,0,sizeof(emblem));
		for (int y=0;y<45;++y) for (int x=0;x<108;++x) {
			const int u=x*256/108,v=y*108/45;
			if ((logo[v][u/4]>>(6-2*(u%4)))&2)
				emblem[y][(x+34)/8]|=128>>((x+34)%8);
		}
		mapping[0]=pen(Paper);
		mapping[1]=pen(Ink);
		return MUI_NewObject(MUIC_Bodychunk,NoFrame,InnerSpacing(0,0),
			MUIA_Bitmap_Width,176,MUIA_Bitmap_Height,45,MUIA_Bodychunk_Depth,1,
			MUIA_Bitmap_MappingTable,(ULONG)mapping,MUIA_Bodychunk_Body,(ULONG)emblem,TAG_DONE);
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

	Object *entry(int i,WORD x)
	{
		Object *obj=MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,3,MUIA_String_Accept,(ULONG)"0123456789",
			MUIA_CycleChain,TRUE,TAG_DONE);
		entries[i]=bindControl(obj,i?SetMasterVolume:SetTrackVolume,MUIA_String_Acknowledge,MUIV_EveryTime);
		WORD left=x+2;
		return boxes[i].make(left,52,24,9,{{obj,left,53,24,8}},Recessed);
	}

	Object *step(Action action,int i)
	{
		static const char *names[]={"A","B","C","D"};
		return key(action,names[i],0,0,&arrows,true);
	}

public:
	Object *make()
	{
		prepareArrows();
		return nativeMEDPage(panel,VolumePage,[&](const TrackerUI::Item &item)->Object * {
			const auto action=Action(item.id);
			if (action==None) return caption(item.text);
			if (action>=VolumeTrack0 && action<VolumeTrack0+16) return track(action-VolumeTrack0);
			switch (action) {
			case TrackBank: return range=caption("0 - 15:");
			case MasterArrow: return field("E",0,false,true,&arrows);
			case SelectedTrack: return selected=framed(field("00",0,false,false,font),Recessed);
			case SetTrackVolume: return entry(0,item.x);
			case TrackDown10: return step(action,0);
			case TrackDown1: return step(action,1);
			case TrackUp1: return step(action,2);
			case TrackUp10: return step(action,3);
			case SetMasterVolume: return entry(1,item.x);
			case MasterDown10: return step(action,0);
			case MasterDown1: return step(action,1);
			case MasterUp1: return step(action,2);
			case MasterUp10: return step(action,3);
			case VolumeDivider: return MUI_NewObject(MUIC_Rectangle,NoFrame,MUIA_Background,MUII_FILL,TAG_DONE);
			case VolumeLogo: return brand();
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
		input=atoi((const char *)value(entries[action==SetMasterVolume],MUIA_String_Contents));
		return action;
	}

	void update(const View &v,const View &old,bool all)
	{
		char number[12];
		const int bank=v.firstTrack&~15;
		const bool changed=all || v.volumeTrack!=old.volumeTrack || bank!=(old.firstTrack&~15);
		if (changed) {
			if (bank) snprintf(number,sizeof(number),"%d-%d:",bank,bank+15);
			SetAttrs(range,MUIA_Font,(ULONG)(bank?&panelKeyFont:&panelFont),
				MUIA_Text_Contents,(ULONG)(bank?number:"0 - 15:"),TAG_DONE);
			snprintf(number,sizeof(number),"%02d",bank+v.volumeTrack);
			textField(selected,number);
		}
		for (int i=0;i<16;++i) {
			if (all || v.trackVolumes[i]!=old.trackVolumes[i]) {
				snprintf(number,sizeof(number),"%02d",v.trackVolumes[i]);
				textField(tracks[i],number);
			}
			if (changed) {
				const bool active=v.volumeTrack==i;
				if (windowed || twoPlanes) highlight(tracks[i],active);
				else SetAttrs(tracks[i],MUIA_Text_PreParse,(ULONG)(active?"\33c\332":"\33c\338"),TAG_DONE);
			}
		}
		if (changed || v.trackVolumes[v.volumeTrack]!=old.trackVolumes[v.volumeTrack])
			quiet(entries[0],MUIA_String_Integer,v.trackVolumes[v.volumeTrack]);
		if (all || v.masterVolume!=old.masterVolume)
			quiet(entries[1],MUIA_String_Integer,v.masterVolume);
	}
};

static VolumePanel volumePanel;
