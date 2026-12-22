#include "PPUIControlPanel.h"
#include "Screen.h"
#include "Container.h"
#include "Button.h"
#include "StaticText.h"
#include "Slider.h"
#include "Seperator.h"
#include "PPUIConfig.h"
#include "Font.h"
#include <cassert>

PPUIControlPanel::PPUIControlPanel(PPScreen *s,EventListenerInterface *events)
	:listener(events),root(nullptr),screen(s),panel(nullptr)
{
}

void PPUIControlPanel::create(const Item &item)
{
	const PPPoint p(item.x,item.y);
	const PPSize size(item.width,item.height);
	PPControl *control=nullptr;
	switch (item.kind) {
	case Panel: {
		auto *group=new PPContainer(item.id,screen,listener,p,size,item.style&RaisedFrame);
		if (panel) panel->addControl(group);
		else root=group;
		panel=group;
		return;
	}
	case Label: {
		auto *label=new PPStaticText(item.id,screen,nullptr,p,item.text);
		if (item.style&(Compact|Caption|Tiny)) label->setFont(PPFont::getFont(PPFont::FONT_TINY));
		control=label;
		break;
	}
	case Button: {
		auto *key=new PPButton(item.id,screen,listener,p,size,!(item.style&Flat));
		const char *text=item.text;
		switch (item.style&ArrowMask) {
		case First: text="|\x18"; break;
		case Up: text="\x18"; break;
		case Down: text="\x19"; break;
		case Last: text="|\x19"; break;
		case Left: text="\x1b"; break;
		case Right: text="\x1a"; break;
		}
		if (item.style&(Compact|Caption|Tiny)) key->setFont(PPFont::getFont(PPFont::FONT_TINY));
		key->setText(text);
		key->setPressed(item.style&Selected);
		key->setFlat(item.style&Flat);
		control=key;
		break;
	}
	case Divider:
		control=new PPSeperator(item.id,screen,p,item.width,
		                         PPUIConfig::getInstance()->getColor(PPUIConfig::ColorContainer));
		break;
	case Slider: {
		const Range &range=*item.range;
		auto *slider=new PPSlider(item.id,screen,listener,
			PPPoint(item.x,item.y+(item.height-SLIDERBUTTONHEIGHT)/2),item.width,true);
		slider->setMinValue(range.min);
		slider->setMaxValue(range.max);
		slider->setBarSize(65536/(range.max-range.min+1));
		slider->setCurrentValue(range.initial);
		control=slider;
		break;
	}
	default:
		assert(false && "Editor controls require the full PPUI backend");
		return;
	}
	if (item.style&Hidden) control->hide(true);
	panel->addControl(control);
}

void PPUIControlPanel::endPanel()
{
	if (panel==root) {
		screen->addControl(root);
		panel=nullptr;
	} else panel=static_cast<PPContainer *>(panel->getOwnerControl());
}

void PPUIControlPanel::setLabel(int id,const char *label)
{
	static_cast<PPStaticText *>(root->getControlByID(id))->setText(label);
}

void PPUIControlPanel::setButtonText(int id,const char *text)
{
	static_cast<PPButton *>(root->getControlByID(id))->setText(text);
}

void PPUIControlPanel::select(int id,bool on)
{
	static_cast<PPButton *>(root->getControlByID(id))->setPressed(on);
}

void PPUIControlPanel::setValue(int id,int n,int maximum)
{
	auto *slider=static_cast<PPSlider *>(root->getControlByID(id));
	slider->setMaxValue(maximum);
	slider->setCurrentValue(n);
}
