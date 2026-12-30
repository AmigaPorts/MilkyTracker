#include "PPUIControlPanel.h"
#include "VirtualKeys.h"
#include "PPUIClassicControls.h"
#include "Screen.h"
#include "Container.h"
#include "ListBox.h"
#include "Button.h"
#include "StaticText.h"
#include "Slider.h"
#include "Seperator.h"
#include "PPUIConfig.h"
#include "Font.h"
#include <cassert>

PPUIControlPanel::PPUIControlPanel(PPScreen *s,EventListenerInterface *events,int base,const PPColor *color)
	:listener(events),root(nullptr),idBase(base),panelColor(color),screen(s),panel(nullptr)
{
}

PPControl *PPUIControlPanel::messageButton(PPContainer &dialog,int key)
{
	// A three-button dialog can assign a destructive action to No.
	// Only use it for Escape when there is no explicit Cancel.
	auto &items=dialog.getControls();
	PPControl *fallback=nullptr;
	for (pp_int32 i=0;i<items.size();++i) {
		auto *item=items.get(i);
		if (key==VK_RETURN && item->getID()==PP_MESSAGEBOX_BUTTON_YES) return item;
		if (key==VK_ESCAPE && item->getID()==PP_MESSAGEBOX_BUTTON_CANCEL) return item;
		if (key==VK_ESCAPE && item->getID()==PP_MESSAGEBOX_BUTTON_NO) fallback=item;
	}
	return fallback;
}

void PPUIControlPanel::create(const Item &item)
{
	const int id=item.id+idBase;
	const PPPoint p(item.x,item.y);
	const PPSize size(item.width,item.height);
	PPFont *font=nullptr;
	if (item.style&ClassicDigits || ((item.kind==Button || item.kind==Entry) && (item.style&ClassicBevel)))
		font=PPFont::getFixedFace8x8("IDC-Topaz2.0");
	else if (item.style&(Compact|Caption|Tiny)) font=PPFont::getFont(PPFont::FONT_TINY);
	PPControl *control=nullptr;
	switch (item.kind) {
	case Panel: {
		PPContainer *group=item.style&ClassicBevel ? new PPUIClassic::Panel(id,screen,listener,item) :
			new PPContainer(id,screen,listener,p,size,item.style&RaisedFrame);
		if (panelColor) group->setColor(*panelColor);
		if (item.style&Hidden) group->hide(true);
		if (panel) panel->addControl(group);
		else root=group;
		panel=group;
		return;
	}
	case Entry: {
		PPListBox *field=item.style&ClassicBevel ? new PPUIClassic::Entry(id,screen,listener,item) :
			new PPListBox(id,screen,listener,p,size,false,true,false);
		field->setFont(font ? font : PPFont::getFont(PPFont::FONT_TINY));
		field->showSelection(false);
		field->setSingleButtonClickEdit(true);
		if (!(item.style&ClassicBevel)) field->setMaxEditSize(item.width/4);
		field->addItem(item.text);
		control=field;
		break;
	}
	case Label: {
		if (item.bitmap || (item.style&(ClassicCaption|CenterText))) {
			control=new PPUIClassic::Label(id,screen,item);
			break;
		}
		auto *label=new PPStaticText(id,screen,nullptr,p,item.text);
		if (font) label->setFont(font);
		control=label;
		break;
	}
	case Button: {
		PPButton *key=item.style&ClassicBevel ? new PPUIClassic::Button(id,screen,listener,item) :
			new PPButton(id,screen,listener,p,size,!(item.style&Flat));
		const char *text=item.text;
		if (!(item.style&ClassicBevel)) switch (item.style&ArrowMask) {
		case First: text="|\x18"; break;
		case Up: text="\x18"; break;
		case Down: text="\x19"; break;
		case Last: text="|\x19"; break;
		case Left: text="\x1b"; break;
		case Right: text="\x1a"; break;
		}
		if (font) key->setFont(font);
		key->setText(text);
		key->setPressed(item.style&Selected);
		key->setFlat(item.style&Flat);
		control=key;
		break;
	}
	case Divider:
		if (item.style&ClassicBevel) {
			auto *line=new PPUIClassic::Panel(id,screen,nullptr,item);
			line->setColor(PPUIConfig::getInstance()->getColor(PPUIConfig::ColorDefaultButtonText));
			control=line;
			break;
		}
		control=new PPSeperator(id,screen,p,item.width,
		                         PPUIConfig::getInstance()->getColor(PPUIConfig::ColorContainer));
		break;
	case Slider: {
		const Range &range=*item.range;
		PPSlider *slider=item.style&ClassicBevel ? new PPUIClassic::Slider(id,screen,listener,item) :
			new PPSlider(id,screen,listener,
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
		if (host) host->addControl(root);
		else screen->addControl(root);
		panel=nullptr;
	} else panel=static_cast<PPContainer *>(panel->getOwnerControl());
}

PPControl *PPUIControlPanel::find(int id) const
{
	return root->getControlByID(idBase+id);
}

void PPUIControlPanel::paintExposed(PPControl *control) const
{
	if (!control->isVisible()) return;
	// PPScreen repaints overlapping dialogs. Keep partially exposed
	// meters moving while skipping controls that are entirely covered.
	auto *modal=screen->getModalControl();
	if (modal && modal->isVisible()) {
		const auto cover=modal->getBoundingRect(), area=control->getBoundingRect();
		if (cover.x1<=area.x1 && cover.y1<=area.y1 && cover.x2>=area.x2 && cover.y2>=area.y2)
			return;
	}
	screen->paintControl(control);
}

void PPUIControlPanel::setLabel(int id,const char *label)
{
	static_cast<PPStaticText *>(root->getControlByID(idBase+id))->setText(label);
}

void PPUIControlPanel::setButtonText(int id,const char *text)
{
	static_cast<PPButton *>(root->getControlByID(idBase+id))->setText(text);
}

void PPUIControlPanel::select(int id,bool on)
{
	static_cast<PPButton *>(root->getControlByID(idBase+id))->setPressed(on);
}

void PPUIControlPanel::setEnabled(int id,bool enabled)
{
	find(id)->enable(enabled);
}

void PPUIControlPanel::setVisible(int id,bool visible)
{
	find(id)->show(visible);
}

void PPUIControlPanel::setValue(int id,int n,int maximum)
{
	auto *slider=static_cast<PPSlider *>(root->getControlByID(idBase+id));
	slider->setMaxValue(maximum);
	slider->setCurrentValue(n);
}
