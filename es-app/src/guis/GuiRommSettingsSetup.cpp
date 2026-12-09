#include "guis/GuiRommSettings.h"
#include "romm/RommUrl.h"

#include "guis/GuiMenu.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiLoading.h"
#include "components/SwitchComponent.h"
#include "components/TextComponent.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "views/ViewController.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include "guis/GuiRommSettingsText.h"
#include "romm/RommConfig.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommSync.h"

#include <chrono>
#include <thread>

using namespace Romm;

// The integration switch is saved by GuiSettings; the finalize callback uses it
// to rebuild the main menu when the RomM entry must appear or disappear.
void GuiRommSettings::setupIntegration()
{
	addGroup(_("INTEGRATION"));

	mEnabled = addSwitch(_("ENABLE ROMM INTEGRATION"),
	    _("Show RomM in the main menu and use the server as a game source."),
	    CONF_ENABLED, false, [this]
	    { mNeedsMenuReload = true; });
}

// Changing the server invalidates the token issued by the previous one: editing the address of a
// paired device asks first, then switchServer() unpairs, drops the old library and pairs again.
void GuiRommSettings::setupServer()
{
	RommConfig config = RommConfig::load();

	addGroup(_("SERVER"));

	addInputTextRow(
	    _("SERVER ADDRESS"), config.url, false,
	    [this](Window*, std::string title, std::string value, const std::function<void(std::string)>& save)
	    { editServerAddress(title, value, save); },
	    [this](const std::string& value)
	    {
		    SystemConf::getInstance()->set(CONF_URL, normalizeUrl(value));
		    SystemConf::getInstance()->saveSystemConf();

		    // A token belongs to the server that issued it: a token left for another address is dropped.
		    RommConfig after = RommConfig::load();
		    if (!after.token.empty() && !after.isPaired())
			    RommConfig::clearCredentials(true);

		    if (mStatus != nullptr)
		    {
			    mStatus->setText(rommAccountText(RommConfig::load()));
			    mMenu.updateSize();
		    }
	    });

	mInsecure = addSwitch(_("ALLOW SELF-SIGNED CERTIFICATE"),
	    _("Only for HTTPS servers using a certificate you created yourself."),
	    CONF_INSECURE, false, nullptr);
}

// Account status and the actions that pair, test or remove the device.

// The same server written differently (a trailing slash...), or a device not paired yet: the address
// is saved as is. Another server for a paired device needs a confirmation first.
void GuiRommSettings::editServerAddress(const std::string& title, const std::string& value, const std::function<void(std::string)>& save)
{
	Window* window = mWindow;

	auto onEdited = [this, window, save](const std::string& newValue)
	{
		RommConfig config = RommConfig::load();
		if (!config.isPaired() || normalizeUrl(newValue) == config.pairedUrl)
		{
			save(newValue);
			return;
		}

		const std::string previousUrl = config.pairedUrl;
		window->pushGui(new GuiMsgBox(window, _("CHANGE THE ROMM SERVER?") + "\n" + Utils::String::format(_("This device will be unpaired from %s and its library removed from the game lists. Downloaded games and saves are kept.").c_str(), previousUrl.c_str()), _("CHANGE AND PAIR"), [this, save, newValue, previousUrl]
		    {
			    save(newValue);
			    switchServer(previousUrl); }, _("CANCEL"), nullptr));
	};

	const std::string current = SystemConf::getInstance()->get(CONF_URL);
	const std::string& shown = current.empty() ? value : current;
	if (Settings::getInstance()->getBool("UseOSK"))
		window->pushGui(new GuiTextEditPopupKeyboard(window, title, shown, onEdited, false));
	else
		window->pushGui(new GuiTextEditPopup(window, title, shown, onEdited, false));
}

// Stops the sync still writing to the previous server's cache, removes that cache (library snapshot,
// media, collections, firmware list), reloads the game lists without its games, then pairs again.
// Downloaded games live in the system folders and saves in their emulators' folders: both are kept.
void GuiRommSettings::switchServer(const std::string& previousUrl)
{
	Window* window = mWindow;

	RommSync::cancel();
	RommConfig::clearCredentials(true);
	close();

	window->pushGui(new GuiLoading<bool>(
	    window, _("REMOVING THE PREVIOUS LIBRARY..."),
	    [previousUrl](IGuiLoadingHandler*)
	    {
		    for (int i = 0; i < 100 && RommSync::isRunning(); i++)
			    std::this_thread::sleep_for(std::chrono::milliseconds(100));

		    const std::string cacheDir = getServerCacheDir(previousUrl);
		    if (Utils::FileSystem::isDirectory(cacheDir))
			    Utils::FileSystem::deleteDirectoryFiles(cacheDir, true);
		    return true;
	    },
	    [window](const bool&)
	    {
		    window->postToUiThread([window]
		        {
			        ViewController::reloadAllGames(window, false);

			        auto settings = new GuiRommSettings(window);
			        window->pushGui(settings);
			        settings->pairDevice(); });
	    }));
}
