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
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "TextToSpeech.h"
#include "BindingManager.h"
#include "guis/GuiRetroAchievements.h"
#include "components/CarouselComponent.h"
#include "es_rust_ui_final_views.h"

std::vector<HelpPrompt> SystemView::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mCarousel.getHelpPrompts();

	prompts.push_back(HelpPrompt(BUTTON_OK, _("SELECT"), [&]
	    { ViewController::get()->goToGameList(getSelected()); }));

	const bool netPlay = SystemData::isNetplayActivated() && SystemConf::getInstance()->getBool("global.netplay");
	const bool hasAll = netPlay ? false : SystemData::getSystem("all") != nullptr;
	const bool hasGroups = SystemData::IsManufacturerSupported && mCarousel.hasGroups();
	bool files = false;
#ifdef _ENABLE_FILEMANAGER_
	files = UIModeController::getInstance()->isUIModeFull();
#endif
	const EsFinalSystemHelpPlan plan = es_final_system_help_plan(netPlay, hasAll, SystemData::IsManufacturerSupported, hasGroups, files);

	if (plan.xNetplay)
		prompts.push_back(HelpPrompt("x", _("NETPLAY"), [&]
		    { showNetplay(); }));
	else
		prompts.push_back(HelpPrompt("x", _("RANDOM")));

	if (plan.yQuickSearch)
		prompts.push_back(HelpPrompt("y", _("SEARCH") + std::string("/") + _("RANDOM"), [&]
		    { showQuickSearch(); }));   // QUICK
	else if (plan.yRandom)
		prompts.push_back(HelpPrompt("y", _("RANDOM"), [&]
		    { mCarousel.setCursor(SystemData::getRandomSystem()); }));

	if (plan.navigationBar)
		prompts.push_back(HelpPrompt("b", _("NAVIGATION BAR"), [&]
		    { showNavigationBar(); }));

#ifdef _ENABLE_FILEMANAGER_
	if (plan.files)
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
