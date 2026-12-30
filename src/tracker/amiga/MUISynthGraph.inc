// The 128-point signal is the only graphical part of the synth editor.
// Build the grid and signal in chip memory, then blit the whole field once.
namespace {
struct NativeSynthGraph
{
	static void paint(Object *obj,RastPort &screen,BitMap *bitmap,PLANEPTR mask,
	                  const SynthView &s,int side,unsigned paper,unsigned ink,
	                  unsigned highlight,unsigned signalMask,unsigned endMask)
	{
		if (!bitmap || !mask) return;
		const int x=WORD(value(obj,MUIA_LeftEdge)),y=WORD(value(obj,MUIA_TopEdge));
		RastPort rp;
		InitRastPort(&rp);
		rp.BitMap=bitmap;
		WaitBlit();
		memset(mask,0,64*32);
		auto point=[&](int i,int j) { mask[32*j+i/4]|=0xc0>>((i&3)*2); };
		SynthView::grid(side,point);
		SetAPen(&rp,pen(ink));
		SetBPen(&rp,pen(paper));
		SetDrMd(&rp,JAM2);
		BltTemplate(mask,0,32,&rp,0,0,256,64);
		auto &w=s.waves[side];
		if ((s.count || side) && w.size) {
			// Hunk 18+$e8e XORs the third plane at y=110-(v>>2).
			// Workbench shares its pens so use its contrasting pair.
			WaitBlit();
			memset(mask,0,64*32);
			for (int i=0;i<w.size;++i) point(i,31-(w.points[i]>>2));
			SetDrMd(&rp,COMPLEMENT);
			SetWriteMask(&rp,signalMask);
			BltTemplate(mask,0,32,&rp,0,0,256,64);
			if (w.size<128) {
				SetWriteMask(&rp,endMask);
				Move(&rp,2*w.size,0);
				Draw(&rp,2*w.size,63);
			}
			if (s.count && side==int(s.right) && (s.start || s.end<w.size-1)) {
				SetWriteMask(&rp,pen(paper)^pen(highlight));
				RectFill(&rp,2*s.start,0,2*s.end+1,63);
			}
		}
		BltBitMapRastPort(bitmap,0,0,&screen,x,y,256,64,0xc0);
	}
};
}
