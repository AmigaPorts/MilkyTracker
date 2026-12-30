#include "PPUIControlPanel.h"
#include "Tracker.h"
#include "TrackerConfig.h"
#include "ControlIDs.h"
#include "Screen.h"
#include "Container.h"
#include "Button.h"
#include "ListBox.h"
#include "StaticText.h"
#include "PeakLevelControl.h"
#include "ScopesControl.h"
#include "TabHeaderControl.h"
#include "PatternEditorControl.h"
#include "PlayerController.h"
#include "ModuleEditor.h"
#include "SectionInstruments.h"
#include "SectionSamples.h"
#include "PPUIConfig.h"
#include "InputControlListener.h"
#include "PianoControl.h"
#include "TrackerPiano.h"

static_assert(int(TrackerPiano::Notes)==int(ModuleEditor::MAX_NOTE),"Piano range must match the editor");

class PPUIBackend : public PPUIControlPanel
{
	Tracker &tracker;

	PPButton *button(const Item &item)
	{
		EventListenerInterface *listener=&tracker;
		if ((panel->getID()==CONTAINER_INPUTDEFAULT && item.id!=MAINMENU_HELP) ||
		    panel->getID()==CONTAINER_INPUTEXTENDED) listener=tracker.inputControlListener;
		switch (item.id) {
		case INPUT_BUTTON_INS: case INPUT_BUTTON_DEL: case INPUT_BUTTON_BACK: case INPUT_BUTTON_KEYOFF:
			listener=tracker.inputControlListener;
			break;
		case BUTTON_INSTRUMENT_MAGIC: case BUTTON_INSTRUMENTEDITOR_CLEAR:
		case BUTTON_INSTRUMENTEDITOR_LOAD: case BUTTON_INSTRUMENTEDITOR_SAVE:
			listener=tracker.sectionInstruments;
			break;
		case BUTTON_SAMPLE_EDIT_CLEAR: case BUTTON_SAMPLE_LOAD: case BUTTON_SAMPLE_SAVE:
			listener=tracker.sectionSamples;
			break;
		}
		auto *b=new PPButton(item.id,screen,listener,PPPoint(item.x,item.y),
			PPSize(item.width,item.height),!(item.style&Flat),true,!(item.style&Toggle));
		const char *label=item.text;
		if (panel->getID()==CONTAINER_MENU && !screen->getClassic()) {
			switch (item.id) {
			case BUTTON_ABOUT_FOLLOWSONG: label="\x19"; break;
			case MAINMENU_PLAY_SONG: label="\x10"; break;
			case MAINMENU_PLAY_PATTERN: label="\x10|"; break;
			case MAINMENU_STOP: label="\xa7"; break;
			case MAINMENU_EDIT: label="\x07"; break;
			}
		}
		if (item.id==MAINMENU_SAVEAS) label="As" PPSTR_PERIODS;
		b->setText(label);
		if (item.style&Caption) {
			b->setColor(TrackerConfig::colorThemeMain);
			b->setTextColor(PPUIConfig::getInstance()->getColor(PPUIConfig::ColorStaticText));
		}
		if (item.style&Accent) b->setColor(TrackerConfig::colorHighLight_1);
		if (item.style&Tiny) b->setFont(PPFont::getFont(PPFont::FONT_TINY));
		if (item.style&Compact) b->setXOffset(-1);
		if (item.style&Vertical) b->setVerticalText(true);
		if (item.style&Selected) b->setPressed(true);
		if (item.id==BUTTON_INSTRUMENT_MAGIC) tracker.magicButton=b;
		return b;
	}

	PPListBox *list(const Item &item)
	{
		bool scroll=item.id!=LISTBOX_SONGTITLE;
		auto *l=new PPListBox(item.id,screen,&tracker,PPPoint(item.x,item.y),PPSize(item.width,item.height),
			true,item.id!=LISTBOX_ORDERLIST,scroll,scroll);
		l->setBorderColor(TrackerConfig::colorThemeMain);
		switch (item.id) {
		case LISTBOX_SONGTITLE: {
			char title[MP_MAXTEXT+1];
			tracker.moduleEditor->getTitle(title,ModuleEditor::MAX_TITLETEXT);
			l->showSelection(false);
			l->setSingleButtonClickEdit(true);
			l->addItem(title);
			l->setMaxEditSize(ModuleEditor::MAX_TITLETEXT);
			break;
		}
		case LISTBOX_ORDERLIST:
			tracker.listBoxOrderList=l;
			l->setAutoHideVScroll(false);
			l->setCenterSelection(true);
			l->setSelectOnScroll(true);
			l->setHexIndex(true);
			if (!screen->getClassic()) l->setTextColor(TrackerConfig::colorPatternEditorEffect);
			break;
		case LISTBOX_INSTRUMENTS:
			tracker.listBoxInstruments=l;
			l->setShowIndex(true);
			l->setMaxEditSize(ModuleEditor::MAX_INSTEXT);
			if (!screen->getClassic()) l->setIndexColor(TrackerConfig::colorPatternEditorInstrument);
			tracker.fillInstrumentListBox(l);
			break;
		case LISTBOX_SAMPLES:
			tracker.listBoxSamples=l;
			l->setShowIndex(true);
			l->setMaxEditSize(ModuleEditor::MAX_SMPTEXT);
			l->setIndexBaseCount(0);
			break;
		}
		return l;
	}
public:
	explicit PPUIBackend(Tracker &t):PPUIControlPanel(t.screen,&t),tracker(t) {}
	void create(const Item &item) override
	{
		const PPPoint p(item.x,item.y);
		const PPSize size(item.width,item.height);
		PPControl *control=NULL;
		switch (item.kind) {
		case Panel:
			PPUIControlPanel::create(item);
			panel->setColor(TrackerConfig::colorThemeMain);
			return;
		case Slider: case Divider: PPUIControlPanel::create(item); return;
		case Label: {
			auto *t=new PPStaticText(item.id,screen,item.id==STATICTEXT_ABOUT_TIME?&tracker:NULL,
				p,item.text,(item.style&Caption)!=0);
			if (item.id==STATICTEXT_ABOUT_TIME) tracker.playTimeText=t;
			if (item.style&Tiny) t->setFont(PPFont::getFont(PPFont::FONT_TINY));
			if (item.style&Highlight) t->setColor(TrackerConfig::colorPatternEditorEffect);
			control=t;
			break;
		}
		case List: control=list(item); break;
		case Button: control=button(item); break;
		case Peak:
			control=tracker.peakLevelControl=new PeakLevelControl(item.id,screen,&tracker,p,size);
			tracker.peakLevelControl->setBorderColor(TrackerConfig::colorThemeMain);
			break;
		case Scopes: {
			auto *s=tracker.scopesControl=new ScopesControl(item.id,screen,&tracker,p,size);
			s->setBorderColor(TrackerConfig::colorThemeMain);
			for (int c=0;c<TrackerConfig::MAXCHANNELS;c++)
				s->recordChannel(c,tracker.playerController->isChannelRecording(c));
			screen->addControl(s);
			if (tracker.isSmall()) s->show(false);
			else screen->paintControl(s,false);
			return;
		}
		case Tabs: {
			auto *tabs=new TabHeaderControl(item.id,screen,&tracker,p,size);
			tabs->setColor(TrackerConfig::colorThemeMain);
			screen->addControl(tabs);
			return;
		}
		case Piano: {
			auto *piano=new PianoControl(item.id,screen,tracker.inputControlListener,p,size,ModuleEditor::MAX_NOTE);
			piano->setBorderColor(TrackerConfig::colorThemeMain);
			piano->setMode(PianoControl::ModePlay);
			if (panel->getID()==CONTAINER_LOWRES_JAMMENU) {
				piano->setxScale(TrackerPiano::xScale(true));
				piano->setyScale(TrackerPiano::yScale(true));
			}
			piano->assureNoteVisible(TrackerPiano::FirstOctave*12);
			control=piano;
			break;
		}
		case Pattern:
			tracker.patternEditorControl=new PatternEditorControl(item.id,screen,&tracker,p,size);
			return;
		}
		if (item.style&Hidden) control->hide(true);
		panel->addControl(control);
	}
	void endPanel() override
	{
		const int id=panel->getID();
		if (id==CONTAINER_INPUTDEFAULT)
			tracker.inputContainerDefault=tracker.inputContainerCurrent=panel;
		if (id==CONTAINER_INPUTEXTENDED) {
			panel->hide(true);
			tracker.inputContainerExtended=panel;
		}
		PPUIControlPanel::endPanel();
		if (id==CONTAINER_ORDERLIST) tracker.expandOrderlist(false);
	}
};

void Tracker::initMainEditor()
{
	PPUIBackend backend(*this);
	buildTrackerLayout(backend,screen->getWidth(),screen->getHeight(),screen->getClassic(),SCOPESHEIGHT());
}

// Apply the same alternate positions and visibility as MUI without
// replacing any live controls, list contents or selections.
namespace {
class PanelUpdate final : public TrackerUI
{
	PPContainer &panel;
	TrackerPanelState state;
	PPPoint offset;
public:
	PanelUpdate(PPContainer &container,bool expanded,bool flipped,bool samples=false) : panel(container)
	{
		state.extendedOrders=expanded;
		state.flippedSpeed=flipped;
		state.samples=samples;
	}
	void create(const Item &item) override
	{
		if (item.kind==Panel) {
			offset=panel.getLocation();
			offset.x-=item.x;
			offset.y-=item.y;
			return;
		}
		const auto layout=state.resolve(panel.getID(),item);
		auto *control=panel.getControlByID(item.id);
		control->hide((layout.style&Hidden)!=0);
		control->setLocation(PPPoint(offset.x+layout.x,offset.y+layout.y));
		if (item.kind==List && control->getSize().height!=layout.height)
			control->setSize(PPSize(layout.width,layout.height));
	}
	void endPanel() override {}
};
}

void Tracker::expandOrderlist(bool expanded)
{
	extendedOrderlist=expanded;
	auto *panel=static_cast<PPContainer *>(screen->getControlByID(CONTAINER_ORDERLIST));
	PanelUpdate update(*panel,expanded,false);
	TrackerPanelState::describe(update,panel->getID(),screen->getWidth(),screen->getClassic());
	static_cast<PPButton *>(panel->getControlByID(BUTTON_ORDERLIST_EXTENT))->setText(
		expanded ? TrackerConfig::stringButtonExtended : TrackerConfig::stringButtonCollapsed);
}

void Tracker::flipInstrumentListBoxes()
{
	auto *panel=static_cast<PPContainer *>(screen->getControlByID(CONTAINER_INSTRUMENTLIST));
	PanelUpdate update(*panel,false,false,listBoxSamples->isHidden());
	TrackerPanelState::describe(update,panel->getID(),screen->getWidth(),screen->getClassic());
	screen->paintControl(panel);
}

void Tracker::flipSpeedSection()
{
	if (!screen->getClassic()) return;
	auto *panel=static_cast<PPContainer *>(screen->getControlByID(CONTAINER_SPEED));
	PanelUpdate update(*panel,false,panel->getControlByID(STATICTEXT_SPEED_OCTAVE)->isHidden());
	TrackerPanelState::describe(update,panel->getID(),screen->getWidth(),screen->getClassic());
}
