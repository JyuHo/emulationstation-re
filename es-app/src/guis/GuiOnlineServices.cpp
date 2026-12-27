#include "guis/GuiOnlineServices.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "Window.h"
#include "guis/GuiChallengesSettings.h"
#include "guis/GuiMenu.h"
#include "guis/GuiNetPlaySettings.h"
#include "guis/GuiOnlineSettings.h"
#include "guis/GuiRetroAchievementsSettings.h"
#include "guis/GuiRommSettings.h"
#include "guis/GuiScraperAccounts.h"
#include "online/ServiceState.h"
#include "views/UIModeController.h"

namespace
{
	// The entries of the main menu that these pages show or hide
	std::string shownInMainMenu()
	{
		Settings* settings = Settings::getInstance();
		const bool hasAchievements = settings->getBool("RetroachievementsMenuitem") && SystemConf::getInstance()->getBool("global.retroachievements");
		return std::string(settings->getBool("OnlineMenuitem") ? "o" : "") + (hasAchievements ? SystemConf::getInstance()->get("global.retroachievements.username") : "");
	}

	void rebuildMainMenu(Window* window)
	{
		window->postToUiThread([window]
		    {
			    GuiComponent* top = window->peekGui();
			    if (dynamic_cast<GuiMenu*>(top) == nullptr)
				    return;
			    delete top;
			    window->pushGui(new GuiMenu(window, false)); });
	}
}   // namespace

bool GuiOnlineServices::isAllowed()
{
	UIModeController* mode = UIModeController::getInstance();
	return !mode->isUIModeKid() && !mode->isUIModeKiosk();
}

std::string GuiOnlineServices::icon(const std::string& name)
{
	return ThemeData::getMenuTheme()->getMenuIcon("iconNetwork").empty() ? "" : name;
}

GuiOnlineServices::GuiOnlineServices(Window* window)
    : GuiServiceList(window, _("ACCOUNTS & SERVICES"))
{
	addServices();
	onFinalize([window, before = shownInMainMenu()]
	    {
		    if (shownInMainMenu() != before)
			    rebuildMainMenu(window); });
}

void GuiOnlineServices::addServices()
{
	const auto page = [this]<typename Page>(std::type_identity<Page>)
	{
		return [this]
		{ mWindow->pushGui(new Page(mWindow)); };
	};
	ApiSystem* api = ApiSystem::getInstance();
	addService({ "ES-ONLINE", icon("iconOnline"), ServiceState::online, page(std::type_identity<GuiOnlineSettings>()) });
	addService({ _("CHALLENGES"), "iconGames", ServiceState::challenges, page(std::type_identity<GuiChallengesSettings>()) });
	if (api->isScriptingSupported(ApiSystem::RETROACHIVEMENTS))
		addService({ _("RETROACHIEVEMENTS"), "iconRetroachievements", ServiceState::achievements, page(std::type_identity<GuiRetroAchievementsSettings>()) });
	if (SystemData::isNetplayActivated() && api->isScriptingSupported(ApiSystem::NETPLAY))
		addService({ _("NETPLAY"), "iconNetwork", ServiceState::netplay, page(std::type_identity<GuiNetPlaySettings>()) });
	addService({ _("ROMM"), icon(), ServiceState::romm, page(std::type_identity<GuiRommSettings>()) });
	addService({ _("SCRAPER"), "iconScraper", GuiScraperAccounts::state, page(std::type_identity<GuiScraperAccounts>()) });
}
