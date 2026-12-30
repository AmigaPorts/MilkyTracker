// Draw sample data into a private RastPort, never over the gadgets.
struct NativeSamplePlot {
	RastPort *rp;
	int left,right;
	unsigned ink,shadow,signalPen;
	void range(int a,int b)
	{
		if (a<left) a=left;
		if (b>right) b=right;
		if (a>=b) return;
		SetAPen(rp,shadow);
		RectFill(rp,a,0,b-1,63);
	}
	void baseline()
	{
		SetAPen(rp,ink);
		Move(rp,left,32);
		Draw(rp,right-1,32);
	}
	void marker(int i)
	{
		if (i>=left && i<right) { Move(rp,i,0); Draw(rp,i,63); }
	}
	void signal(const unsigned char *points,bool dots)
	{
		SetAPen(rp,signalPen);
		if (dots) {
			for (int i=left;i<right;++i) WritePixel(rp,i,points[i]);
		} else {
			Move(rp,0,points[0]);
			for (int i=1;i<right;++i) Draw(rp,i,points[i]);
		}
	}
	void overview(int a,int b)
	{
		if (a<left) a=left;
		if (b>=right) b=right-1;
		if (b<a) return;
		SetAPen(rp,ink);
		RectFill(rp,a,59,b,62);
	}
};
