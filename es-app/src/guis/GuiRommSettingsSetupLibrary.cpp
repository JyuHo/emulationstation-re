#include "guis/GuiRommSettings.h"

#include "guis/GuiMenu.h"
#include "guis/GuiMsgBox.h"
#include "components/TextComponent.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "views/ViewController.h"

#include "romm/RommConfig.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommSync.h"

using namespace Romm;

void GuiRommSettings::setupLibrary()
{
	const auto& theme = ThemeData::getMenuTheme();

	addGroup(_("LIBRARY"));

	std::string syncStatus = RommSync::getStatus();
	addWithLabel(_("SYNC STATUS"), std::make_shared<TextComponent>(mWindow, syncStatus.empty() ? _("NOT SYNCHRONIZED") : syncStatus, theme->Text.font, theme->Text.color));

	addEntry(_("SYNCHRONIZE NOW"), true, [this]
	    {
		if (RommSync::requestSync(true))
			mWindow->displayNotificationMessage(_("ROMM SYNCHRONIZATION STARTED"));
		else
			mWindow->displayNotificationMessage(_("ROMM SYNCHRONIZATION ALREADY RUNNING")); });

	addEntry(_("APPLY LIBRARY CHANGES"), true, [this]
	    {
		Window* window = mWindow;
		close(); // saves the switches

		RommSync::clearPendingChanges();
		window->postToUiThread([window] { ViewController::reloadAllGames(window, false); }); });

	addEntry(_("SYSTEMS"), true, [this]
	    { openSystems(); });
	addEntry(_("COLLECTIONS"), true, [this]
	    { openCollections(); });
	addEntry(_("BIOS"), true, [this]
	    { openBios(); });
}

void GuiRommSettings::setupSettings()
{
	RommConfig config = RommConfig::load();
	const auto& theme = ThemeData::getMenuTheme();

	addGroup(_("SETTINGS"));

	addEntry(_("MEDIA"), true, [this]
	    { openMedia(); });

	addSwitch(_("SYNC FAVORITES"), _("Games in your RomM favorites are EmulationStation favorites."),
	    CONF_FAVORITES, false, [this]
	    {
			Window* window = mWindow;
			window->postToUiThread([window] { ViewController::reloadAllGames(window, false); }); });

	std::string playDescription = _("Send the play time of RomM games to RomM.");
	if (!config.scopes.empty() && !config.hasScope("roms.user.write"))
		playDescription = _("Pair this device again to allow it.");
	else if (RommPlaySessions::missingPermission())
		playDescription = _("Refused by RomM: pair this device again.");

	addSwitch(_("SYNC PLAY TIME"), playDescription, CONF_PLAYSESSIONS, false, []
	    {
		if (SystemConf::getInstance()->getBool(CONF_PLAYSESSIONS, false))
			RommPlaySessions::flushAsync(); });

	std::string saveDescription = _("Save files and save states follow you between devices.");
	if (!config.scopes.empty() && (!config.hasScope("assets.write") || !config.hasScope("devices.read") || !config.hasScope("devices.write")))
		saveDescription = _("Pair this device again to allow it.");

	addSwitch(_("SYNC SAVES"), saveDescription, CONF_SYNCSAVES, false, []
	    {
		if (SystemConf::getInstance()->getBool(CONF_SYNCSAVES, false))
			RommSaves::syncAllAsync(); });

	std::string saveStatus = RommSaves::getStatus();
	addWithLabel(_("SAVE SYNC STATUS"), std::make_shared<TextComponent>(mWindow, saveStatus.empty() ? _("NOT SYNCHRONIZED") : saveStatus, theme->Text.font, theme->Text.color));

	addEntry(_("SYNC SAVES NOW"), true, [this]
	    {
		if (!SystemConf::getInstance()->getBool(CONF_SYNCSAVES, false))
			mWindow->pushGui(new GuiMsgBox(mWindow, _("ENABLE THE SAVE SYNC FIRST.")));
		else
		{
			RommSaves::syncAllAsync();
			mWindow->displayNotificationMessage(_("SAVE SYNCHRONIZATION STARTED"));
		} });
}

void GuiRommSettings::setupFinalize()
{
	onFinalize([this]
	    {
		bool reload = mNeedsMenuReload || SystemConf::getInstance()->getBool(CONF_ENABLED, false) != mWasEnabled;
		if (!reload)
			return;

		Window* window = mWindow;
		window->postToUiThread([window]
		{
			// Rebuild the menu behind the settings screen so the RomM entry appears or disappears.
			GuiComponent* top = window->peekGui();
			if (dynamic_cast<GuiMenu*>(top) != nullptr)
			{
				delete top;
				window->pushGui(new GuiMenu(window, false));
			}
		}); });
}
