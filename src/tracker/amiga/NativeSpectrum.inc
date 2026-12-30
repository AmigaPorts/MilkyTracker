static void drawSpectrumScale(RastPort &rp,int x,int y)
{
	// v4 uses unequal scales, with a 16-pixel gap between them.
	const int bottom=y+40;
	for (int edge : {14,264,278,624}) RectFill(&rp,x+edge,y+8,x+edge+1,bottom);
	for (int t=y+8;t<bottom;t+=4) {
		RectFill(&rp,x+8,t,x+13,t);
		RectFill(&rp,x+264,t,x+279,t);
		RectFill(&rp,x+626,t,x+631,t);
	}
	RectFill(&rp,x+14,bottom,x+265,bottom);
	RectFill(&rp,x+278,bottom,x+625,bottom);
	for (int i=16;i<620;i+=8) {
		if (i==264 || i==272) continue;
		RectFill(&rp,x+i,bottom+1,x+i,bottom+(i>=280 && (i-280)%96==0 ? 5 : 3));
		RectFill(&rp,x+i+7,bottom+1,x+i+7,bottom+3);
	}
}
