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

	ClassicSlot track(int i)
	{
		tracks[i]=key(Action(VolumeTrack0+i),"64",0,0,font);
		if (tracks[i]) SetAttrs(tracks[i],MUIA_UserData,Recessed,TAG_DONE);
		return {tracks[i],WORD(20+20*(i%8)),WORD(28+11*(i/8)),20,11};
	}

	ClassicSlot entry(int i,WORD x)
	{
		Object *obj=MUI_NewObject(MUIC_String,NoFrame,InnerSpacing(0,0),MUIA_Font,(ULONG)font,
			MUIA_String_MaxLen,3,MUIA_String_Accept,(ULONG)"0123456789",
			MUIA_CycleChain,TRUE,TAG_DONE);
		entries[i]=bindControl(obj,i?SetMasterVolume:SetTrackVolume,MUIA_String_Acknowledge,MUIV_EveryTime);
		WORD left=x+2;
		return {boxes[i].make(left,52,24,9,{{obj,left,53,24,8}},Recessed),x,51,28,11};
	}

	ClassicSlot step(Action action,int i,WORD x)
	{
		static const char *names[]={"A","B","C","D"};
		return {key(action,names[i],0,0,&arrows,true),x,51,20,11};
	}

public:
	Object *make()
	{
		prepareArrows();
		return panel.make(10,18,448,45,{
			{caption("THE"),14,21,29,5},{caption("RELATIVE"),43,21,63,5},
			{caption("VOLUMES"),106,21,61,5},{caption("OF"),167,21,21,5},
			{caption("TRACKS"),188,21,53,5},{range=caption("0 - 15:"),241,21,37,5},
			track(0),track(1),track(2),track(3),track(4),track(5),track(6),track(7),
			track(8),track(9),track(10),track(11),track(12),track(13),track(14),track(15),
			{caption("MAS"),183,30,25,5},{caption("TER"),208,30,25,5},{caption("VOLUME"),183,36,50,5},
			{field("E",0,false,true,&arrows),184,42,12,8},
			{selected=framed(field("00",0,false,false,font),Recessed),20,51,20,11},
			{caption(":"),43,51,8,11},
			entry(0,52),step(TrackDown10,0,80),step(TrackDown1,1,100),
			step(TrackUp1,2,120),step(TrackUp10,3,140),
			entry(1,169),step(MasterDown10,0,197),step(MasterDown1,1,217),
			step(MasterUp1,2,237),step(MasterUp10,3,257),
			{MUI_NewObject(MUIC_Rectangle,NoFrame,MUIA_Background,MUII_FILL,TAG_DONE),279,18,2,45},
			{brand(),282,18,176,45}
		},Recessed);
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
