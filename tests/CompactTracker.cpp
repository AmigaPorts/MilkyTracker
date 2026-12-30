#include "CompactTracker.h"
#include "CompactPaula.h"
#include "ControlIDs.h"
#include <cstdio>
#include <vector>

using namespace TrackerActions;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#test); return 1; } } while (0)

struct Layout : TrackerUI {
	bool valid=true;
	int buttons=0,labels=0;
	void create(const Item &i) override
	{
		if (i.x<0 || i.y<0 || i.width<=0 || i.height<=0 ||
		    i.x+i.width>CompactTracker::Width || i.y+i.height>CompactTracker::Height) valid=false;
		if (i.kind==Button) {
			++buttons;
			if (CompactTracker::command(i.id)==None) valid=false;
		}
		if (i.kind==Label) ++labels;
	}
	void endPanel() override {}
};

int main()
{
	Layout ui;
	CompactTracker::layout(ui);
	CHECK(ui.valid && ui.buttons==25 && ui.labels==9);
	CHECK(CompactTracker::command(MAINMENU_PLAY_SONG)==Play);
	CHECK(CompactTracker::command(MAINMENU_PLAY_PATTERN)==PlayBlock);
	CHECK(CompactTracker::command(BUTTON_JAMMENU_NEXTINSTRUMENT)==NextInstrument);
	for (int n=0;n<36;n++) CHECK(CompactMOD::pitch(CompactMOD::period(n))==n);
	for (int channels=4;channels<=8;channels++) {
		CompactTracker e;
		std::vector<unsigned char> data(1084+channels*256*2+8);
		data[950]=2;
		data[953]=1;
		std::memcpy(&data[1080],"4CHN",4);
		data[1080]='0'+channels;
		data[43]=4;
		data[45]=64;
		data[47]=2;
		data[49]=2;
		CHECK(!e.song.attach(data.data(),data.size()-1));
		data[49]=3;
		CHECK(!e.song.attach(data.data(),data.size()));
		data[49]=2;
		data[953]=128;
		CHECK(!e.song.attach(data.data(),data.size()));
		data[953]=1;
		CHECK(e.song.attach(data.data(),data.size()));
		CHECK(e.song.channels==channels && e.song.sample(1).data==data.data()+data.size()-8);
		CHECK(e.action(NextOrder) && e.order==1);
		CHECK(e.action(CursorUp) && e.row==63);
		CHECK(!e.point(e.Left+channels*e.Column,e.PatternTop));
		CHECK(e.point(e.Left+(channels-1)*e.Column,e.PatternTop+127));
		CHECK(e.channel==channels-1 && e.row==63);
		auto cell=e.song.cell(1,63,channels-1);
		CHECK(cell.data==data.data()+data.size()-12);
		cell.data[2]=12;
		cell.data[3]=32;
		e.input(0);
		CHECK(!e.dirty && cell.period()==0);
		e.action(ToggleEntry);
		e.action(PrevInstrument);
		e.input(0);
		CHECK(e.dirty && cell.instrument()==31 && cell.period()==856);
		CHECK(cell.effect()==12 && cell.param()==32 && e.row==0);
		char line[81];
		e.format(63,line);
		CHECK(!std::memcmp(line+4+9*e.channel,"C-11FC20",8));
		e.action(PlayBlock);
		e.row=63;
		e.advance();
		CHECK(e.row==0 && e.order==1 && !e.action(DeleteCell));
		e.action(Play);
		CHECK(e.order==0 && e.row==0);
		e.effect(15,150);
		e.effect(15,5);
		CHECK(e.speed==5 && e.bpm==150);
		e.effect(13,0x10);
		e.advance();
		CHECK(e.row==10 && e.order==1);
		e.effect(11,0);
		e.advance();
		CHECK(e.order==0 && e.row==0);
		e.effect(15,0);
		CHECK(!e.playing);
		e.action(Mute0);
		CHECK(e.muted==1);
		CHECK(e.action(Mute7)==(channels==8));
		auto *pcm=e.song.sample(1).data;
		for (int i=0;i<8;i++) pcm[i]=i%2 ? 127 : 128;
		CompactVoice voice;
		voice.instrument=1;
		voice.volume=64;
		voice.trigger(e.song,124);
		CHECK(CompactVoice::mixPeriod(channels)==(channels<=5 ? 227u : channels==6 ? 454u : 681u));
		signed char dst[312]={};
		voice.add(dst,312,false);
		unsigned step=(CompactVoice::mixPeriod(channels)<<16)/124;
		for (unsigned i=0;i<312;i++) CHECK(dst[i]==(((step*i)>>16)&1 ? 63 : -64));
		voice.add(dst,312,true);
		voice.add(dst,312,false);
		for (unsigned i=0;i<312;i++) {
			int expected=(((step*i)>>16)&1 ? 63 : -64)+(((step*(i+624))>>16)&1 ? 63 : -64);
			CHECK(dst[i]==expected);
		}
		data[49]=1;
		CHECK(e.song.attach(data.data(),data.size()));
		voice.trigger(e.song,214);
		voice.add(dst,312,false);
		CHECK(!voice.sample);
	}
}
