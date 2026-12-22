#include "views/SystemView.h"

#include "animations/LambdaAnimation.h"
#include "guis/GuiMsgBox.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "Log.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "LocaleES.h"
#include "ApiSystem.h"
#include "SystemConf.h"
#include "guis/GuiMenu.h"
#include "AudioManager.h"
#include "Log.h"
#include "components/VideoComponent.h"
#include "components/VideoVlcComponent.h"
#include "guis/GuiNetPlay.h"
#include "SystemRandomPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "CollectionSystemManager.h"
#include "resources/TextureDataManager.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "TextToSpeech.h"
#include "BindingManager.h"
#include "guis/GuiRetroAchievements.h"
#include "components/CarouselComponent.h"

std::vector<HelpPrompt> SystemView::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mCarousel.getHelpPrompts();

	prompts.push_back(HelpPrompt(BUTTON_OK, _("SELECT"), [&]
	    { ViewController::get()->goToGameList(getSelected()); }));

	bool netPlay = SystemData::isNetplayActivated() && SystemConf::getInstance()->getBool("global.netplay");

	if (netPlay)
	{
		prompts.push_back(HelpPrompt("x", _("NETPLAY"), [&]
		    { showNetplay(); }));
		prompts.push_back(HelpPrompt("y", _("SEARCH") + std::string("/") + _("RANDOM"), [&]
		    { showQuickSearch(); }));   // QUICK
	}
	else
	{
		prompts.push_back(HelpPrompt("x", _("RANDOM")));
		if (SystemData::getSystem("all") != nullptr)
			prompts.push_back(HelpPrompt("y", _("SEARCH") + std::string("/") + _("RANDOM"), [&]
			    { showQuickSearch(); }));   // QUICK
		else
			prompts.push_back(HelpPrompt("y", _("RANDOM"), [&]
			    { mCarousel.setCursor(SystemData::getRandomSystem()); }));
	}

	if (SystemData::IsManufacturerSupported && !mCarousel.hasGroups())
		prompts.push_back(HelpPrompt("b", _("NAVIGATION BAR"), [&]
		    { showNavigationBar(); }));

#ifdef _ENABLE_FILEMANAGER_
	if (UIModeController::getInstance()->isUIModeFull())
	{
		prompts.push_back(HelpPrompt("F1", _("FILES")));
	}
#endif

	return prompts;
}

HelpStyle SystemView::getHelpStyle()
{
	int mCursor = mCarousel.getCursorIndex();

	HelpStyle style;

	if (mEntries.size())
		style.applyTheme(mEntries.at(mCursor).object->getTheme(), "system");

	return style;
}
