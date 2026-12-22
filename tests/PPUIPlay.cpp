// Exercise the shared PLAY page using the real PPUI controls and event loop.
#include "MEDPlayLayout.h"
#include "PPUIControlPanel.h"
#include "Graphics.h"
#include "Screen.h"
#include "Button.h"
#include "StaticText.h"
#include "Slider.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#test); std::abort(); } } while (0)

namespace {
using namespace TrackerActions;

class Display : public PPDisplayDeviceBase
{
	std::vector<pp_uint8> pixels;
	PPGraphics_BGR24 graphics;
public:
	Display():PPDisplayDeviceBase(640,256),pixels(640*256*3),graphics(640,256,640*3,pixels.data()) {}
	PPGraphicsAbstract *open() override { return &graphics; }
	void close() override {}
	void update() override {}
	void update(const PPRect &) override {}
	void shutDown() override {}
};

struct Commands : EventListenerInterface {
	MEDPlayView view={};
	MEDPlayOptions options={};
	int base=0;
	Action action=None;
	int value=0;
	pp_int32 handleEvent(PPObject *sender,PPEvent *event) override
	{
		if (event->getID()!=eCommand && event->getID()!=eValueChanged) return 0;
		auto *control=static_cast<PPControl *>(sender);
		if (event->getID()==eValueChanged) value=static_cast<PPSlider *>(control)->getCurrentValue();
		action=options.resolve(Action(control->getID()-base),value,view);
		return 0;
	}
};
}

int main()
{
	Display display;
	Commands commands;
	PPScreen screen(&display,&commands);
	PPUIControlPanel backend(&screen,&commands);
	buildMEDPlayLayout(backend);
	auto &v=commands.view;
	v.orderCount=3;
	v.orders[1]=7;
	v.bpm=125;
	v.ticks=12;
	v.playing=true;
	v.soundMode=4;
	updateMEDPlayLayout(backend,commands.options,v,nullptr);
	screen.paint();
	auto label=[&](int id) { return static_cast<PPStaticText *>(screen.getControlByID(id)); };
	auto key=[&](int id) { return static_cast<PPButton *>(screen.getControlByID(id)); };
	auto click=[&](int x,int y) {
		PPPoint point(x,y);
		PPEvent down(eLMouseDown,&point,sizeof(point)), up(eLMouseUp,&point,sizeof(point));
		screen.raiseEvent(&down);
		screen.raiseEvent(&up);
	};
	CHECK(key(Play)->isPressed() && !key(PlayBlock)->isPressed());
	CHECK(!std::strcmp(label(TempoValue)->getText(),"125"));
	CHECK(!std::strcmp(key(OrderBelow)->getText(),"07"));
	CHECK(!std::strcmp(key(OrderAbove)->getText(),""));
	const auto before=v;
	v.patternPlay=v.spd=true;
	v.bpm=260;
	updateMEDPlayLayout(backend,commands.options,v,&before);
	CHECK(!key(Play)->isPressed() && key(PlayBlock)->isPressed());
	CHECK(!std::strcmp(label(LengthValue)->getText(),"0C"));
	CHECK(static_cast<PPSlider *>(screen.getControlByID(SetBPM))->getCurrentValue()==260);
	click(198,56);
	CHECK(commands.action==Stop);
	click(26,48);
	CHECK(commands.action==SetOrder && commands.value==1);
	click(27,30);
	CHECK(commands.action==None);
	click(270,56);
	CHECK(commands.action==PlayBlock);
	click(334,56);
	CHECK(commands.action==None && commands.options.effects[FromRow-History]);
	click(270,56);
	CHECK(commands.action==ContinueBlock);
	click(284,25);
	CHECK(commands.action==SetBPM && commands.value==261);

	// Switch to the full toolbar on the same display. Its controls must
	// coexist with controls that use the same local IDs.
	screen.getControlByID(PlayPanel)->show(false);
	commands.base=0x10000;
	PPUIControlPanel full(&screen,&commands,commands.base);
	buildMEDEditorLayout(full,640,"MilkyTracker");
	updateMEDPlayLayout(full,commands.options,v,nullptr);
	screen.paint();
	CHECK(!key(Play)->isVisible() && key(commands.base+Play)->isVisible());
	click(548,39);
	CHECK(commands.action==MidiSettings);
	click(560,6);
	CHECK(commands.action==Settings);
	click(265,47);
	CHECK(commands.action==Play);
	for (int i=0;i<16;++i) {
		click(251+7*(i%8),67+6*(i/8));
		CHECK(commands.action==Mute0+i);
	}
	click(580,70);
	CHECK(commands.action==NextInstrument);
	return 0;
}
