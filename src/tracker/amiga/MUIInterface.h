#ifndef MILKYTRACKER_MUI_INTERFACE_H
#define MILKYTRACKER_MUI_INTERFACE_H

struct Screen;
struct Window;
namespace MUIInterface
{
	enum Action {
		None, Play, Stop, PlayBlock, ContinueSong, ContinueBlock,
		PrevOrder, NextOrder, PrevInstrument, NextInstrument, Slower, Faster,
		FewerTicks, MoreTicks, PrevTracks, NextTracks, InsertOrder, DeleteOrder,
		IncBlock, DecBlock, Channels4, Channels5, Channels6, Channels7, Channels8, Mute0, Mute1, Mute2, Mute3,
		Hex, Decimal, Open, Save, Instruments, Settings, Samples, Transpose, Advanced,
		SynthEditor, Volume, Quick, SampleFilter,
		Disk, Editor, SwitchMode, Quit, Run, Hit
	};
	struct View {
		char title[24], instrument[24], rows[12][4][10];
		int firstTrack, tracks, block, row, levels[4], orders[5];
		int order, orderCount, blockCount, bpm, ticks, ins, seconds;
		bool playing, muted[4];
	};

	void configure(bool standard, bool octamed);
	bool enabled();
	bool setup(char **screens, const char **drivers, const char **mixers,
	           unsigned &screen, unsigned &driver, unsigned &mixer);
	struct Window *openEditor(struct Screen *screen, int width, int height);
	bool closeEditor(struct Window *w);
	void openInterface();
	void menu();
	Action poll();
	bool needsUpdate();
	void draw(const View &view);
	void dispose();
}
#endif
