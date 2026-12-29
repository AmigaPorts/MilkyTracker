// Intuition must deliver MENUDOWN during a take and return the menu
// strip to its previous state when the recorder releases the window.
class NativeRecorder
{
	bool restoreMenus=false;
public:
	void trap(struct Window *w,bool on)
	{
		if (!w) return;
		if (on && !(w->Flags&WFLG_RMBTRAP)) {
			restoreMenus=true;
			w->Flags|=WFLG_RMBTRAP;
		} else if (!on && restoreMenus) {
			restoreMenus=false;
			w->Flags&=~WFLG_RMBTRAP;
		}
	}
	static bool input(const IntuiMessage *event,MEDRecorder::Mode mode)
	{
		Action action=None;
		if (event->Class==IDCMP_MOUSEBUTTONS) {
			if (event->Code==SELECTDOWN || event->Code==MENUDOWN)
				action=MEDRecorder::control(mode,event->Code==SELECTDOWN ? MEDRecorder::Left : MEDRecorder::Right);
		} else if (event->Class==IDCMP_RAWKEY) {
			if (event->Code==0x45) action=MEDRecorder::control(mode,MEDRecorder::Escape);
			else if (event->Code==0x33 || event->Code==0x13)
				action=MEDRecorder::control(mode,event->Code==0x33 ? MEDRecorder::Clear : MEDRecorder::Retain);
		} else return false;
		if (action!=None) DoMethod(application,MUIM_Application_ReturnID,action);
		return true;
	}
};

// Both SMPED layouts use one MUI area for the signal. All controls
// around it remain native gadgets. Only freehand motion is a partial blit.
class NativeSampleGraph
{
	struct Plot {
		RastPort *rp;
		int left,right;
		unsigned ink,shadow,signalPen;
		void range(int a,int b)
		{
			if (a<left) a=left;
			if (b>right) b=right;
			if (a>=b) return;
			SetAPen(rp,pen(shadow));
			RectFill(rp,a,0,b-1,63);
		}
		void baseline()
		{
			SetAPen(rp,pen(ink));
			Move(rp,left,32);
			Draw(rp,right-1,32);
		}
		void marker(int i)
		{
			if (i>=left && i<right) { Move(rp,i,0); Draw(rp,i,63); }
		}
		void signal(const unsigned char *points,bool dots)
		{
			SetAPen(rp,pen(signalPen));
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
			SetAPen(rp,pen(ink));
			RectFill(rp,a,59,b,62);
		}
	};
public:
	static bool press(Object *graph,MEDSampleStroke &stroke,const IntuiMessage &event,const MEDSampleView &v,ULONG action)
	{
		const int x=event.MouseX-WORD(value(graph,MUIA_LeftEdge));
		const int y=event.MouseY-WORD(value(graph,MUIA_TopEdge));
		if (event.Code==SELECTDOWN && stroke.begin(v,x,y)) {
			MUI_Redraw(graph,MADF_DRAWUPDATE);
			return true;
		}
		if (event.Code==SELECTUP && stroke.finish(x,y)) {
			DoMethod(application,MUIM_Application_ReturnID,action);
			return true;
		}
		return false;
	}
	// The native input loop already runs once per frame. Read motion only
	// during a stroke so idle pages need no mouse-move notifications.
	static void motion(Object *graph,MEDSampleStroke &stroke,struct Window *w)
	{
		if (!stroke.active) return;
		if (!w || !(w->Flags&WFLG_WINDOWACTIVE)) {
			stroke.active=false;
			if (w) MUI_Redraw(graph,MADF_DRAWOBJECT);
			return;
		}
		int x=w->MouseX-WORD(value(graph,MUIA_LeftEdge));
		int y=w->MouseY-WORD(value(graph,MUIA_TopEdge));
		if (stroke.move(x,y)) MUI_Redraw(graph,MADF_DRAWUPDATE);
	}
	static void paint(Object *graph,BitMap *bitmap,RastPort &screen,const MEDSampleView &v,
	                  const MEDSampleStroke &stroke,bool all,unsigned paper,unsigned ink,unsigned shadow,unsigned trace)
	{
		if (!bitmap) return;
		RastPort rp;
		InitRastPort(&rp);
		rp.BitMap=bitmap;
		SetAPen(&rp,pen(paper));
		const bool partial=!all && stroke.active && stroke.preview.freehand;
		const int left=partial ? stroke.left : 0,right=partial ? stroke.right : v.columns;
		RectFill(&rp,left,0,right-1,63);
		Plot plot={&rp,left,right,ink,shadow,trace};
		(stroke.active ? stroke.preview : v).plot(plot);
		BltBitMapRastPort(bitmap,left,0,&screen,WORD(value(graph,MUIA_LeftEdge))+left,
			WORD(value(graph,MUIA_TopEdge)),right-left,64,0xc0);
	}
};
