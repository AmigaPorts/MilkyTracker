/*
 *  tracker/TrackerInit.cpp
 *
 *  Copyright 2009 Peter Barth
 *
 *  This file is part of Milkytracker.
 *
 *  Milkytracker is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  Milkytracker is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with Milkytracker.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "Tracker.h"
#include "TrackerConfig.h"
#include "TabManager.h"
#include "PlayerController.h"
#include "ModuleEditor.h"
#include "PatternTools.h"
#include "Tools.h"

#include "PPUIConfig.h"
#include "ListBox.h"
#include "StaticText.h"
#include "Seperator.h"
#include "MessageBoxContainer.h"
#include "PatternEditorControl.h"
#include "TransparentContainer.h"
#include "PianoControl.h"
#include "PeakLevelControl.h"
#include "ScopesControl.h"
#include "TabHeaderControl.h"
#include "TitlePageManager.h"
#include "TrackerSettingsDatabase.h"

// Sections
#include "SectionSwitcher.h"
#include "SectionTranspose.h"
#include "SectionAdvancedEdit.h"
#include "SectionDiskMenu.h"
#include "SectionHDRecorder.h"
#include "SectionSettings.h"
#include "SectionInstruments.h"
#include "SectionSamples.h"
#include "SectionQuickOptions.h"
#include "SectionOptimize.h"
#include "SectionAbout.h"

#include "InputControlListener.h"

#include "ControlIDs.h"
#include "SIPButtons.h"

void Tracker::initUI()
{
	pp_int32 c;

	// ---------- initialise sections --------
	for (pp_int32 i = 0; i < sections->size(); i++)
		sections->get(i)->init();

	initMainEditor();
	if (smallLayout)
	{
		sectionSwitcher->updateSubMenusButtons(false);
		sectionSwitcher->showCurrentSubMenu(false);
	}
	// first thing to do is, attach pattern editor
	patternEditorControl->attachPatternEditor(moduleEditor->getPatternEditor());
	patternEditorControl->setColor(TrackerConfig::colorPatternEditorBackground);
	patternEditorControl->setOrderlistIndex(getOrderListBoxIndex());

	screen->addControl(patternEditorControl);

	// ---------- update fields --------------
	updateSamplesListBox(false);
	updateSongLength(false);
	updateSongRepeat(false);

	//updateBPM(false);
	updateSpeed(false);
	updatePatternAddAndOctave(false);

	updatePatternIndex(false);
	updatePatternLength(false);

	updatePatternEditorControl(false);

	switchEditMode(smallLayout ? EditModeMilkyTracker : EditModeFastTracker);

	screen->setFocus(patternEditorControl);

	if (smallLayout)
	{
		setInputControl(SIPDefault);
		updateJamMenuOrder(false);
	}

	TitlePageManager titlePageManager(*screen);
	titlePageManager.showSongTitleEditField(false);

	setFollowSong(true, false);
	setProspectiveMode(false, false);
	setCursorWrapAround(true, false);
	setAdvancedDnd(true, false);

	for (c = 0; c < TrackerConfig::MAXCHANNELS; c++)
	{
		scopesControl->recordChannel(c, playerController->isChannelRecording(c));
		getPatternEditorControl()->recordChannel(c, playerController->isChannelRecording(c));
	}

	patternEditorControl->setScrollMode(ScrollModeStayInCenter);

	scopesControl->attachSource(this->playerController);

	tabManager->openNewTab(this->playerController, this->moduleEditor);
}

void Tracker::showMessageBox(pp_int32 id, const PPString& caption, MessageBoxTypes type, bool update/* = true*/)
{
	showMessageBoxSized(id, caption, type, 290, 74, update);
}

void Tracker::showMessageBoxSized(pp_int32 id, const PPString& caption, MessageBoxTypes type, pp_int32 width/* = -1*/, pp_int32 height/* = -1*/, bool update/* = true*/)
{
	if (messageBoxContainerGeneric)
	{
		delete messageBoxContainerGeneric;
		messageBoxContainerGeneric = NULL;
	}

	PPSimpleVector<PPString>* stringList = PPTools::extractStringList(caption);

	if (height == -1)
		height = 62 + stringList->size()*12;

	if (width == -1)
		width = 290;
			
	pp_int32 x = screen->getWidth() / 2 - width/2;
	pp_int32 y = screen->getHeight() / 2 - height/2;

	PPMessageBoxContainer* container = new PPMessageBoxContainer(id, screen, this, PPPoint(x, y), PPSize(width,height), "System request");

	pp_int32 x2;
	pp_int32 y2; 
	
	y2 = y + 28;

	for (pp_int32 i = 0; i < stringList->size(); i++)
	{
		PPString* str = stringList->get(i);
	
		x2 = x + width / 2 - (PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(*str) / 2);

		container->addControl(new PPStaticText(1 + i, screen, this, PPPoint(x2, y2), *str, true));
	
		y2+=12;
	}

	delete stringList;

	y2 = y + height - 46;

	if (type == MessageBox_OK)
	{
		PPButton* button = new PPButton(PP_MESSAGEBOX_BUTTON_YES, screen, this, PPPoint(x+width/2-30, y2 + 20), PPSize(60, 11));
		button->setText("Okay");
		container->addControl(button);
	}
	else if (type == MessageBox_YESNO)
	{
		PPButton* button = new PPButton(PP_MESSAGEBOX_BUTTON_YES, screen, this, PPPoint(x+width/2-65, y2 + 20), PPSize(60, 11));
		button->setText("Yes");
		container->addControl(button);
		
		button = new PPButton(PP_MESSAGEBOX_BUTTON_NO, screen, this, PPPoint(x+width/2+5, y2 + 20), PPSize(60, 11));
		button->setText("No");
		container->addControl(button);
	}
	else if (type == MessageBox_YESNOCANCEL)
	{
		PPButton* button = new PPButton(PP_MESSAGEBOX_BUTTON_YES, screen, this, PPPoint(x+width/2-100, y2 + 20), PPSize(60, 11));
		button->setText("Yes");
		container->addControl(button);
		
		button = new PPButton(PP_MESSAGEBOX_BUTTON_NO, screen, this, PPPoint(x+width/2-30, y2 + 20), PPSize(60, 11));
		button->setText("No");
		container->addControl(button);

		button = new PPButton(PP_MESSAGEBOX_BUTTON_CANCEL, screen, this, PPPoint(x+width/2+40, y2 + 20), PPSize(60, 11));
		button->setText("Cancel");
		container->addControl(button);
	}

	messageBoxContainerGeneric = container;

	screen->setModalControl(messageBoxContainerGeneric, update);
}

void Tracker::showQuitMessageBox(const char* caption, const char* captionOk, const char* captionCancel)
{
	showMessageBoxSized(MESSAGEBOX_REALLYQUIT, caption, MessageBox_YESNO, -1, -1, false);
	
	if (captionOk)
	{
		PPButton* button = static_cast<PPButton*>(messageBoxContainerGeneric->getControlByID(PP_MESSAGEBOX_BUTTON_YES));
		button->setText(captionOk);
	}

	if (captionCancel)
	{
		PPButton* button = static_cast<PPButton*>(messageBoxContainerGeneric->getControlByID(PP_MESSAGEBOX_BUTTON_NO));
		button->setText(captionCancel);
	}
	
	screen->paint();
}

void Tracker::initInstrumentChooser(pp_int32 id, const PPString& buttonText1, const PPString& buttonText2, const PPString& caption, 
									const PPString& userString1, const PPString& userString2, 
									pp_int32 srcSelection/* = -1*/, pp_int32 srcSelection2/* = -1*/, pp_int32 srcSelection3/* = -1*/)
{
	if (instrumentChooser)
	{
		delete instrumentChooser;
		instrumentChooser = NULL;
	}

	const pp_uint32 spacer = 10;

	PPString buttonText1_2 = buttonText1;
	buttonText1_2.append("++");

	PPString buttonText2_2 = buttonText2;
	buttonText2_2.append("++");

	const pp_int32 height = (screen->getHeight() >= 480) ? 380 : screen->getHeight();
	const pp_int32 width = (screen->getWidth()-10) > 480 ? 480 : screen->getWidth();

	pp_int32 x = screen->getWidth() / 2 - width/2;
	pp_int32 y = screen->getHeight() / 2 - height/2;

	PPMessageBoxContainer* container = new PPMessageBoxContainer(id, screen, this, PPPoint(x, y), PPSize(width,height), caption);

	// ------------- source listboxes ---------------------------------
	pp_int32 x2 = x + 5;
	pp_int32 y2 = y + 18;

	pp_int32 lBoxHeight = ((height-100)/2) & ~1;

	PPString str;
	PPListBox* listBoxInstrumentsSrc = NULL;
	PPListBox* listBoxSamplesSrc = NULL;
	PPListBox* listBoxModulesSrc = NULL;
	PPListBox* listBoxInstrumentsDst = NULL;
	PPListBox* listBoxSamplesDst = NULL;
	PPListBox* listBoxModulesDst = NULL;

	if (tabManager->getNumTabs() > 1)
	{
		listBoxModulesSrc = new PPListBox(INSTRUMENT_CHOOSER_LIST_SRC3, screen, this, 
													 PPPoint(x2-2, y2 + 10), PPSize((width-10)/2,lBoxHeight), true, false, true, true);
		listBoxModulesSrc->setShowIndex(true);

		fillModuleListBox(listBoxModulesSrc);

		if (srcSelection3 >= 0)
			listBoxModulesSrc->setSelectedIndex(srcSelection3, false);

		container->addControl(listBoxModulesSrc);

		str = "From Module:";
	
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));

		PPButton* button = new PPButton(PP_MESSAGEBOX_BUTTON_USER5, screen, this, 
										PPPoint(x2 - 2 + (width-10) / 2 - 50 - 1, y2-1),
										PPSize(50, 10));

		button->setText("From<->To");
		container->addControl(button);

		x2+=3+(width-10)/2+2;
		
		pp_int32 temp = lBoxHeight;
		lBoxHeight = lBoxHeight / 2 - 6;

		str = "From Ins:";
		
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));
		
		button = new PPButton(PP_MESSAGEBOX_BUTTON_USER10, screen, this, 
							  PPPoint(x2 + 9*8+4, y2-1),
							  PPSize(14, 10));
		
		button->setText("+");
		container->addControl(button);		
		
		button = new PPButton(PP_MESSAGEBOX_BUTTON_USER11, screen, this, 
							  PPPoint(x2 + 9*8+4 + 14 + 1, y2-1),
							  PPSize(14, 10));
		
		button->setText("-");
		container->addControl(button);		

		listBoxInstrumentsSrc = new PPListBox(INSTRUMENT_CHOOSER_LIST_SRC, screen, this, 
											  PPPoint(x2-2, y2 + 10), PPSize((width-10)/2-1,lBoxHeight), true, false, true, true);
		listBoxInstrumentsSrc->setShowIndex(true);
		
		fillInstrumentListBox(listBoxInstrumentsSrc, 
							  tabManager->getModuleEditorFromTabIndex(listBoxModulesSrc->getSelectedIndex()));
		
		if (srcSelection >= 0)
			listBoxInstrumentsSrc->setSelectedIndex(srcSelection, false);
		
		container->addControl(listBoxInstrumentsSrc);
		
		y2+=listBoxInstrumentsSrc->getSize().height+12;
		
		str = "From Smp:";
		
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));
		
		button = new PPButton(PP_MESSAGEBOX_BUTTON_USER6, screen, this, 
							  PPPoint(x2 + 9*8+4, y2-1),
							  PPSize(24, 10));
		
		button->setText("Play");
		container->addControl(button);		

		
		listBoxSamplesSrc = new PPListBox(INSTRUMENT_CHOOSER_LIST_SRC2, screen, this, 
													 PPPoint(x2-2, y2 + 10), PPSize((width-10)/2-1,lBoxHeight), true, false, true, true);
		listBoxSamplesSrc->setShowIndex(true);
		listBoxSamplesSrc->setIndexBaseCount(0);
		
		fillSampleListBox(listBoxSamplesSrc, listBoxInstrumentsSrc->getSelectedIndex(), 
						  tabManager->getModuleEditorFromTabIndex(listBoxModulesSrc->getSelectedIndex()));
		
		if (srcSelection2 >= 0)
			listBoxSamplesSrc->setSelectedIndex(srcSelection2, false);
		
		container->addControl(listBoxSamplesSrc);
		
		lBoxHeight = temp;
	}
	else
	{
		str = "From Ins:";
		
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));

		PPButton* button = new PPButton(PP_MESSAGEBOX_BUTTON_USER10, screen, this, 
										PPPoint(x2 + 9*8+4, y2-1),
										PPSize(14, 10));

		button->setText("+");
		container->addControl(button);		

		button = new PPButton(PP_MESSAGEBOX_BUTTON_USER11, screen, this, 
										PPPoint(x2 + 9*8+4 + 14 + 1, y2-1),
										PPSize(14, 10));

		button->setText("-");
		container->addControl(button);		
		
		listBoxInstrumentsSrc = new PPListBox(INSTRUMENT_CHOOSER_LIST_SRC, screen, this, 
														 PPPoint(x+3, y2 + 10), PPSize((width-10)/2,lBoxHeight), true, false, true, true);
		listBoxInstrumentsSrc->setShowIndex(true);
		
		fillInstrumentListBox(listBoxInstrumentsSrc);
		
		if (srcSelection >= 0)
			listBoxInstrumentsSrc->setSelectedIndex(srcSelection, false);
		
		container->addControl(listBoxInstrumentsSrc);
		
		y2 = y+18;
		lBoxHeight = ((height-100)/2) & ~1;
		
		str = "From Smp:";
		
		x2+=3+(width-10)/2+2;
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));
		
		button = new PPButton(PP_MESSAGEBOX_BUTTON_USER6, screen, this, 
							  PPPoint(x2 + 9*8+4, y2-1),
							  PPSize(24, 10));
		
		button->setText("Play");
		container->addControl(button);		

		listBoxSamplesSrc = new PPListBox(INSTRUMENT_CHOOSER_LIST_SRC2, screen, this, 
													 PPPoint(x+3+(width-10)/2+4, y2 + 10), PPSize((width-10)/2-1,lBoxHeight), true, false, true, true);
		listBoxSamplesSrc->setShowIndex(true);
		listBoxSamplesSrc->setIndexBaseCount(0);
		
		fillSampleListBox(listBoxSamplesSrc, listBoxInstrumentsSrc->getSelectedIndex());
		
		if (srcSelection2 >= 0)
			listBoxSamplesSrc->setSelectedIndex(srcSelection2, false);
		
		container->addControl(listBoxSamplesSrc);
	}
	
	y2+=listBoxSamplesSrc->getSize().height+12 + 3;

	pp_int32 temp = PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(userString1) + 10 +
		PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(buttonText1) + 4 + spacer +
		PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(buttonText1_2) + 4 + spacer;
	x2 = x + width / 2 - (temp / 2);
	pp_int32 y3 = y2;
	
	PPStaticText* text = new PPStaticText(INSTRUMENT_CHOOSER_USERSTR1, screen, this, PPPoint(x2, y2), userString1, true);
	container->addControl(text);

	PPButton* button = new PPButton(PP_MESSAGEBOX_BUTTON_USER1, screen, this, 
									PPPoint(text->getLocation().x + text->getSize().width+spacer+10, y2-2), 
									PPSize(PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(buttonText1) + 4, 11));
	button->setText(buttonText1);
	container->addControl(button);

	button = new PPButton(PP_MESSAGEBOX_BUTTON_USER3, screen, this, 
									PPPoint(button->getLocation().x + button->getSize().width+spacer, y2-2), 
									PPSize(PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(buttonText1_2) + 4, 11));
	button->setText(buttonText1_2);
	container->addControl(button);
	
	// ------------- destination listboxes ---------------------------------
	y2+=12;
	
	container->addControl(new PPSeperator(0, screen, PPPoint(x+4, y2), width-8, container->getColor(), true));
	
	y2+=4;
	temp = y2;
	pp_int32 temp2 = lBoxHeight;

	x2 = x + 5;

	if (tabManager->getNumTabs() > 1)
	{
		listBoxModulesDst = new PPListBox(INSTRUMENT_CHOOSER_LIST_DST3, screen, this, 
													 PPPoint(x2-2, y2 + 10), PPSize((width-10)/2,lBoxHeight), true, false, true, true);
		listBoxModulesDst->setShowIndex(true);
		fillModuleListBox(listBoxModulesDst);
		container->addControl(listBoxModulesDst);

		str = "To Module:";
	
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));

		PPButton* button = new PPButton(PP_MESSAGEBOX_BUTTON_USER5, screen, this, 
										PPPoint(x2 - 2 + (width-10) / 2 - 50 - 1, y2-1),
										PPSize(50, 10));

		button->setText("To<->From");
		container->addControl(button);

		x2+=3+(width-10)/2+2;
		
		lBoxHeight = lBoxHeight / 2 - 6;

		str = "To Ins:";
		
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));

		button = new PPButton(PP_MESSAGEBOX_BUTTON_USER12, screen, this, 
										PPPoint(x2 + 7*8+4, y2-1),
										PPSize(14, 10));

		button->setText("+");
		container->addControl(button);		

		button = new PPButton(PP_MESSAGEBOX_BUTTON_USER13, screen, this, 
										PPPoint(x2 + 7*8+4 + 14 + 1, y2-1),
										PPSize(14, 10));

		button->setText("-");
		container->addControl(button);		
		
		listBoxInstrumentsDst = new PPListBox(INSTRUMENT_CHOOSER_LIST_DST, screen, this, 
														 PPPoint(x2-2, y2 + 10), PPSize((width-10)/2-1,lBoxHeight), true, false, true, true);
		listBoxInstrumentsDst->setShowIndex(true);
		
		fillInstrumentListBox(listBoxInstrumentsDst, 
							  tabManager->getModuleEditorFromTabIndex(listBoxModulesDst->getSelectedIndex()));
		
		container->addControl(listBoxInstrumentsDst);
		
		y2+=listBoxInstrumentsDst->getSize().height+12;
		
		str = "To Smp:";
		
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));
		
		button = new PPButton(PP_MESSAGEBOX_BUTTON_USER7, screen, this, 
							  PPPoint(x2 + 7*8+4, y2-1),
							  PPSize(24, 10));
		
		button->setText("Play");
		container->addControl(button);		

		listBoxSamplesDst = new PPListBox(INSTRUMENT_CHOOSER_LIST_DST2, screen, this, 
													 PPPoint(x2-2, y2 + 10), PPSize((width-10)/2-1,lBoxHeight), true, false, true, true);
		listBoxSamplesDst->setShowIndex(true);
		listBoxSamplesDst->setIndexBaseCount(0);
		
		fillSampleListBox(listBoxSamplesDst, listBoxInstrumentsDst->getSelectedIndex(),
						  tabManager->getModuleEditorFromTabIndex(listBoxModulesDst->getSelectedIndex()));
		
		container->addControl(listBoxSamplesDst);
	}
	else
	{
		str = "To Ins:";
		
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));

		PPButton* button = new PPButton(PP_MESSAGEBOX_BUTTON_USER12, screen, this, 
										PPPoint(x2 + 7*8+4, y2-1),
										PPSize(14, 10));

		button->setText("+");
		container->addControl(button);		

		button = new PPButton(PP_MESSAGEBOX_BUTTON_USER13, screen, this, 
										PPPoint(x2 + 7*8+4 + 14 + 1, y2-1),
										PPSize(14, 10));

		button->setText("-");
		container->addControl(button);		
		
		// put in here
		listBoxInstrumentsDst = new PPListBox(INSTRUMENT_CHOOSER_LIST_DST, screen, this, 
														 PPPoint(x+3, y2 + 10), PPSize((width-10)/2,lBoxHeight), true, false, true, true);
		listBoxInstrumentsDst->setShowIndex(true);
		
		fillInstrumentListBox(listBoxInstrumentsDst);
		
		container->addControl(listBoxInstrumentsDst);
		
		y2 = temp;
		lBoxHeight = temp2;
		
		str = "To Smp:";
		
		//x2 = x + width / 2 - (PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(str2) / 2);
		//y2+=listBoxInstruments->getSize().height+16;
		
		x2+=3+(width-10)/2+2;
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));
		
		button = new PPButton(PP_MESSAGEBOX_BUTTON_USER7, screen, this, 
							  PPPoint(x2 + 7*8+4, y2-1),
							  PPSize(24, 10));
		
		button->setText("Play");
		container->addControl(button);		

		listBoxSamplesDst = new PPListBox(INSTRUMENT_CHOOSER_LIST_DST2, screen, this, 
													 PPPoint(x+3+(width-10)/2+4, y2 + 10), PPSize((width-10)/2-1,lBoxHeight), true, false, true, true);
		listBoxSamplesDst->setShowIndex(true);
		listBoxSamplesDst->setIndexBaseCount(0);
		
		fillSampleListBox(listBoxSamplesDst, listBoxInstrumentsDst->getSelectedIndex());
		
		container->addControl(listBoxSamplesDst);
	}
	
	y2+=listBoxSamplesDst->getSize().height+12 + 3;

	temp = PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(userString2) + 10 +
		PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(buttonText2) + 4 + spacer +
		PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(buttonText2_2) + 4 + spacer;
	x2 = x + width / 2 - (temp / 2);
	y3 = y2;
	
	text = new PPStaticText(INSTRUMENT_CHOOSER_USERSTR2, screen, this, PPPoint(x2, y2), userString2, true);
	container->addControl(text);
	
	button = new PPButton(PP_MESSAGEBOX_BUTTON_USER2, screen, this, 
						  PPPoint(text->getLocation().x + text->getSize().width+spacer+10, y2-2), 
						  PPSize(PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(buttonText2) + 4, 11));
	button->setText(buttonText2);
	container->addControl(button);

	button = new PPButton(PP_MESSAGEBOX_BUTTON_USER4, screen, this, 
									PPPoint(button->getLocation().x + button->getSize().width+spacer, y2-2), 
									PPSize(PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(buttonText2_2) + 4, 11));
	button->setText(buttonText2_2);
	container->addControl(button);

	// Buttons
	y2+=12;
	
	container->addControl(new PPSeperator(0, screen, PPPoint(x+4, y2), width-8, container->getColor(), true));

	y2+=7;

	//PPButton* button = new PPButton(MESSAGEBOX_BUTTON_USER1, screen, this, PPPoint(x+width/2-75-35, y2), PPSize(70, 11));
	//button->setText(buttonText1);
	//container->addControl(button);

	//button = new PPButton(MESSAGEBOX_BUTTON_USER2, screen, this, PPPoint(x+width/2-35, y2), PPSize(70, 11));
	//button->setText(buttonText2);
	//container->addControl(button);
	
	button = new PPButton(PP_MESSAGEBOX_BUTTON_CANCEL, screen, this, PPPoint(x+width/2-35, y2), PPSize(70, 11));
	button->setText("Cancel");
	container->addControl(button);
		
	instrumentChooser = container;
}

void Tracker::initAdvEdit()
{	
	const pp_int32 buttonIDs[4] =  {PP_MESSAGEBOX_BUTTON_USER1, 
									PP_MESSAGEBOX_BUTTON_USER2, 
									PP_MESSAGEBOX_BUTTON_USER3, 
									PP_MESSAGEBOX_BUTTON_USER4};

	const char* buttonTexts[4] =  {"Track",
								   "Pattern",
								   "Song",
								   "Block"};
									   

	char buffer[100];

	sprintf(buffer, "Remap ins. %x to %x", listBoxInstruments->getSelectedIndex()+1, 1);

	//initInstrumentChooser(MESSAGEBOX_INSREMAP, "", "Instrument remapping", "",buffer, "",listBoxInstruments->getSelectedIndex());
	// old instrument chooser / just inserted ;)
	{
		PPString userString = buffer;
		pp_int32 srcSelection = listBoxInstruments->getSelectedIndex();

		if (instrumentChooser)
		{
			delete instrumentChooser;
			instrumentChooser = NULL;
		}
		
		const pp_int32 height = 222;
		const pp_int32 width = (screen->getWidth()-10) > 480 ? 480 : (screen->getWidth()-10);
		
		pp_int32 x = screen->getWidth() / 2 - width/2;
		pp_int32 y = screen->getHeight() / 2 - height/2;
		
		PPMessageBoxContainer* container = new PPMessageBoxContainer(MESSAGEBOX_INSREMAP, screen, this, PPPoint(x, y), PPSize(width,height), "Instrument remapping");
		
		const PPString str = "From:";
		
		pp_int32 x2 = x + 5;
		pp_int32 y2 = y + 20;
		
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str, true));
		
		const pp_int32 lBoxHeight = height-90;
		
		PPListBox* listBoxInstruments = new PPListBox(INSTRUMENT_CHOOSER_LIST_SRC, screen, this, PPPoint(x+3, y2 + 12), PPSize((width-10)/2,lBoxHeight), true, false, true, true);
		listBoxInstruments->setShowIndex(true);
		
		fillInstrumentListBox(listBoxInstruments);
		
		if (srcSelection >= 0)
			listBoxInstruments->setSelectedIndex(srcSelection, false);
		
		container->addControl(listBoxInstruments);
		
		PPString str2 = "To:";
		
		x2+=3+(width-10)/2+2;
		container->addControl(new PPStaticText(0, screen, this, PPPoint(x2, y2), str2, true));
		
		listBoxInstruments = new PPListBox(INSTRUMENT_CHOOSER_LIST_DST, screen, this, PPPoint(x+3+(width-10)/2+4, y2 + 12), PPSize((width-10)/2,lBoxHeight), true, false, true, true);
		listBoxInstruments->setShowIndex(true);
		
		fillInstrumentListBox(listBoxInstruments);
		
		container->addControl(listBoxInstruments);
		
		y2+=listBoxInstruments->getSize().height+12 + 6 + 30;
		
		PPButton* button = new PPButton(PP_MESSAGEBOX_BUTTON_USER1, screen, this, PPPoint(x+width/2-65, y2), PPSize(60, 11));
		button->setText("");
		container->addControl(button);
		
		button = new PPButton(PP_MESSAGEBOX_BUTTON_CANCEL, screen, this, PPPoint(x+width/2+5, y2), PPSize(60, 11));
		button->setText("Cancel");
		container->addControl(button);
		
		x2 = x + width / 2 - (PPFont::getFont(PPFont::FONT_SYSTEM)->getStrWidth(userString) / 2);
		
		container->addControl(new PPStaticText(INSTRUMENT_CHOOSER_USERSTR1, screen, this, PPPoint(x2, y2 - 21), userString, true));
		
		instrumentChooser = container;
	}

	// modify current instrument chooser dialog
	if (instrumentChooser)
	{
		const pp_int32 spacer = 10;
	
		PPControl* ctrl = instrumentChooser->getControlByID(PP_MESSAGEBOX_BUTTON_USER1);
		pp_int32 y2 = ctrl->getLocation().y - 16;

		pp_int32 buttonWidth = ctrl->getSize().width;		
		pp_int32 buttonHeight = ctrl->getSize().height;		 
		pp_int32 cx = ((buttonWidth) * 4 + spacer*3)/2;
	
		bool b = instrumentChooser->removeControl(ctrl);
		ASSERT(b);
		b = instrumentChooser->removeControl(instrumentChooser->getControlByID(PP_MESSAGEBOX_BUTTON_CANCEL));
		ASSERT(b);
		
		pp_int32 width = instrumentChooser->getSize().width;
	
		pp_int32 x = instrumentChooser->getLocation().x + width/2 - cx;
		
		for (pp_int32 i = 0; i < 4; i++)
		{
			PPButton* button = new PPButton(buttonIDs[i], screen, this, PPPoint(x, y2), PPSize(buttonWidth, buttonHeight));
			button->setText(buttonTexts[i]);
			instrumentChooser->addControl(button);
			
			x+= buttonWidth + spacer;
		}
		
		x-=buttonWidth + spacer;
		y2+=6 + buttonHeight;
		
		PPButton* button = new PPButton(PP_MESSAGEBOX_BUTTON_CANCEL, screen, this, PPPoint(x, y2), PPSize(buttonWidth, buttonHeight));
		button->setText("Cancel");
		instrumentChooser->addControl(button);
		
		ctrl = instrumentChooser->getControlByID(INSTRUMENT_CHOOSER_USERSTR1);
		y2 = ctrl->getLocation().y - 11;
		x = ctrl->getLocation().x;
		ctrl->setLocation(PPPoint(x, y2));
	
	}
	
	screen->setModalControl(instrumentChooser);				
}

void Tracker::initInputContainerDefault(pp_int32 x, pp_int32 y)
{
	PPContainer* container = new PPContainer(CONTAINER_INPUTDEFAULT, screen, this, PPPoint(0, y), PPSize(screen->getWidth(),INPUTCONTAINERHEIGHT_DEFAULT), false);
	container->setColor(TrackerConfig::colorThemeMain);

	PPButton* button;

	pp_int32 bWidth = 11;
	pp_int32 bHeight = 12;
	pp_int32 j,i;
	for (j = 0; j < 2; j++)
		for (i = 0; i < 8; i++)
		{
			char buffer[4];
			PPTools::convertToHex(buffer, j*8+i, 1);
			button = new PPButton(INPUT_BUTTON_0 + j*8+i, screen, inputControlListener, PPPoint(x+2 + i*(bWidth), y + 2 + j*(bHeight)), PPSize(bWidth, bHeight), false, true, true);
			button->setText(buffer);
			
			container->addControl(button);
		}
	
	pp_int32 y2 = y + /*2*(bHeight+1)+*/2;
	pp_int32 x2 = x + 3 + 8*(bWidth);
				
	bWidth = 22;

	pp_int32 x3 = x2-1;
	button = new PPButton(INPUT_BUTTON_DEL, screen, inputControlListener, PPPoint(x3, y2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Del");
	container->addControl(button);
	y2+=button->getSize().height;

	button = new PPButton(INPUT_BUTTON_INS, screen, inputControlListener, PPPoint(x3, y2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Ins");
	container->addControl(button);
	y2+=button->getSize().height;

	button = new PPButton(INPUT_BUTTON_BACK, screen, inputControlListener, PPPoint(x3, y2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Back");
	container->addControl(button);

	x2+=button->getSize().width;

	x3+=button->getSize().width;

	x3 = x+2;
	
	bWidth = 44;
	button = new PPButton(INPUT_BUTTON_INSLINE, screen, inputControlListener, PPPoint(x3, y2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Insline");
	container->addControl(button);	

	x3+=button->getSize().width;
	button = new PPButton(INPUT_BUTTON_BACKLINE, screen, inputControlListener, PPPoint(x3, y2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Backline");
	container->addControl(button);	

	// piano test
	PianoControl* pianoControl = new PianoControl(PIANO_CONTROL, screen, inputControlListener, 
												  PPPoint(x2, y+1), PPSize(screen->getWidth() - 2 - x2 - (21+2), 25+12), ModuleEditor::MAX_NOTE); 
	// show C-3
	pianoControl->assureNoteVisible(12*4);
	pianoControl->setBorderColor(TrackerConfig::colorThemeMain);
	pianoControl->setMode(PianoControl::ModePlay);
	
	container->addControl(pianoControl);
	
	x2+=1+pianoControl->getSize().width;
	
	button = new PPButton(INPUT_BUTTON_KEYOFF, screen, inputControlListener, PPPoint(x2, y+2), PPSize(22, 18), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Off");
	container->addControl(button);

	button = new PPButton(INPUT_BUTTON_EXPAND, screen, inputControlListener, PPPoint(x2, y+2+18), PPSize(22, 17), false, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setColor(TrackerConfig::colorThemeMain);
	button->setTextColor(PPUIConfig::getInstance()->getColor(PPUIConfig::ColorStaticText));
	button->setText("Exp.");
	container->addControl(button);

	inputContainerDefault = inputContainerCurrent = container;
	
	screen->addControl(container);
}

void Tracker::initInputContainerExtended(pp_int32 x, pp_int32 y)
{
	PPContainer* container = new PPContainer(CONTAINER_INPUTEXTENDED, screen, this, PPPoint(0, y), PPSize(screen->getWidth(),INPUTCONTAINERHEIGHT_EXTENDED), false);
	container->setColor(TrackerConfig::colorThemeMain);

	// First line of keys
	PPButton* button;

	pp_int32 bWidth = 11;
	pp_int32 bHeight = 12;
	pp_int32 j,i, offset = 0;
	for (i = 0; i < (signed)sizeof(keyLine_0_lowerCase); i++)
	{
		button = new PPButton(keyLineIDs_0[i], screen, inputControlListener, PPPoint(x+2 + i*(bWidth)+offset, y + 2), PPSize(bWidth, bHeight), false, true, true);
		button->setText(keyLine_0_lowerCase[i]);
		container->addControl(button);
	}

	offset = bWidth+(bWidth>>1)-1;
	pp_int32 y2 = y+bHeight;
	j = x + 2 + offset;
	for (i = 0; i < (signed)sizeof(keyLine_1_lowerCase); i++)
	{
		button = new PPButton(keyLineIDs_1[i], screen, inputControlListener, PPPoint(j, y2 + 2), PPSize(keyLineSizes_1[i], bHeight), false, true, true);
		button->setText(keyLine_1_lowerCase[i]);
		container->addControl(button);
		j+=keyLineSizes_1[i];
	}
	y2+=bHeight;

	bHeight++;
	offset = (bWidth*2)-4;
	for (i = 0; i < (signed)sizeof(keyLine_2_lowerCase); i++)
	{
		button = new PPButton(keyLineIDs_2[i], screen, inputControlListener, PPPoint(x+2 + i*(bWidth)+offset, y2 + 2), PPSize(bWidth, bHeight), false, true, true);
		button->setText(keyLine_2_lowerCase[i]);
		container->addControl(button);
	}

	y2+=bHeight;

	bHeight--;
	offset = (bWidth+2)+1;
	for (i = 0; i < (signed)sizeof(keyLine_3_lowerCase); i++)
	{
		button = new PPButton(keyLineIDs_3[i], screen, inputControlListener, PPPoint(x+2 + i*(bWidth)+offset, y2 + 2), PPSize(bWidth, bHeight), false, true, true);
		button->setText(keyLine_3_lowerCase[i]);
		container->addControl(button);
	}

	y2 = y + bHeight;
	bWidth = 15;
	offset = 0;
	button = new PPButton(INPUT_BUTTON_TAB, screen, inputControlListener, PPPoint(x+2 + offset, y2 + 2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("->");
	container->addControl(button);

	y2 += bHeight;
	bHeight++;
	bWidth = 18;
	offset = 0;
	button = new PPButton(INPUT_BUTTON_CAPSLOCK, screen, inputControlListener, PPPoint(x+2 + offset, y2 + 2), PPSize(bWidth, bHeight), false, true, false);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Cap");
	container->addControl(button);
	y2 += bHeight;
	bHeight--;

	bWidth = 14;
	offset = 0;
	button = new PPButton(INPUT_BUTTON_LSHIFT, screen, inputControlListener, PPPoint(x+2 + offset, y2 + 2), PPSize(bWidth, bHeight), false, true, false);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Sh");
	container->addControl(button);

	bWidth = 23;
	pp_int32 x3 = x + 145;
	y2 = y;
	button = new PPButton(INPUT_BUTTON_BACK, screen, inputControlListener, PPPoint(x3, y2+2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Back");
	container->addControl(button);

	y2+=bHeight;

	x3+=7;
	bWidth = 16;
	bHeight*=2;
	bHeight+=1;

	button = new PPButton(INPUT_BUTTON_ENTER, screen, inputControlListener, PPPoint(x3, y2+2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Ret");
	container->addControl(button);

	y2+=bHeight;
	bHeight = 12;
	bWidth = 31;
	x3 = x + 135;
	button = new PPButton(INPUT_BUTTON_SPACE, screen, inputControlListener, PPPoint(x3+2 + offset, y2 + 2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Space");
	container->addControl(button);

	x3 += bWidth+2;

	PianoControl* pianoControl = new PianoControl(PIANO_CONTROL, screen, inputControlListener, 
												  PPPoint(x3+2, y+1), PPSize(screen->getWidth() - 3 - x3, 25+12), ModuleEditor::MAX_NOTE); 
	// show C-3
	pianoControl->assureNoteVisible(12*4);
	pianoControl->setBorderColor(TrackerConfig::colorThemeMain);
	pianoControl->setMode(PianoControl::ModePlay);
	
	container->addControl(pianoControl);

	// more stuff
	bWidth = 18;

	button = new PPButton(INPUT_BUTTON_DEL, screen, inputControlListener, PPPoint(x3+2, y2+2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Del");
	container->addControl(button);
	x3+=button->getSize().width;

	button = new PPButton(INPUT_BUTTON_INS, screen, inputControlListener, PPPoint(x3+2, y2+2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Ins");
	container->addControl(button);
	x3+=button->getSize().width;

	bWidth = 37;
	button = new PPButton(INPUT_BUTTON_INSLINE, screen, inputControlListener, PPPoint(x3+2, y2+2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Insline");
	container->addControl(button);	

	bWidth = 41;
	x3+=button->getSize().width;
	button = new PPButton(INPUT_BUTTON_BACKLINE, screen, inputControlListener, PPPoint(x3+2, y2+2), PPSize(bWidth, bHeight), false, true, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Backline");
	container->addControl(button);		

	x3+=button->getSize().width+1;
	bWidth = 33;
	button = new PPButton(INPUT_BUTTON_SHRINK, screen, inputControlListener, PPPoint(x3+2, y2+2), PPSize(bWidth, bHeight), false, true);
	button->setFont(PPFont::getFont(PPFont::FONT_TINY));
	button->setText("Shrink");
	button->setColor(TrackerConfig::colorThemeMain);
	button->setTextColor(PPUIConfig::getInstance()->getColor(PPUIConfig::ColorStaticText));
	container->addControl(button);		

	container->hide(true);

	inputContainerExtended = container;
	
	screen->addControl(container);
}

void Tracker::moveInputControls(pp_uint32 deltay)
{
	PPContainer* container = static_cast<PPContainer*>(screen->getControlByID(CONTAINER_INPUTDEFAULT));
	ASSERT(container);
	
	PPPoint p(0, deltay);
	container->move(p);

	container = static_cast<PPContainer*>(screen->getControlByID(CONTAINER_INPUTEXTENDED));
	ASSERT(container);

	container->move(p);

	rearrangePatternEditorControlOrInstrumentContainer();
}

void Tracker::hideInputControl(bool bHide/* = true*/)
{
	if (inputContainerCurrent && bHide)
	{
		inputContainerCurrent->show(false);
	}
	else if (inputContainerCurrent)
	{
		inputContainerCurrent->show(true);
	}
}
