#ifndef MILKYTRACKER_MUI_INTERFACE_H
#define MILKYTRACKER_MUI_INTERFACE_H

namespace MUIInterface
{
	enum Action { None, Open, Play, Stop, Save, Quit, Run };
	bool available();
	bool setup(char **screens, const char **drivers, const char **mixers,
	           unsigned &screen, unsigned &driver, unsigned &mixer);
	void openTransport();
	Action poll();
	void dispose();
}
#endif
