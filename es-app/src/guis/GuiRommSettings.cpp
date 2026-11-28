#include "guis/GuiRommSettings.h"

#include "guis/GuiLoading.h"
#include "guis/GuiMenu.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiRommPairing.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"

#include "components/SwitchComponent.h"
#include "components/TextComponent.h"

#include "romm/RommAuth.h"
#include "romm/RommSync.h"

#include "LocaleES.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "views/ViewController.h"
#include "Window.h"
#include "utils/StringUtil.h"

#include <string>

using namespace Romm;

static std::string accountText(const RommConfig& config)
{
	if (!config.isPaired())
		return _("NOT PAIRED");

	return config.username.empty() ? _("PAIRED") : _("PAIRED AS") + " " + config.username;
}

GuiRommSettings::GuiRommSettings(Window* window) : GuiSettings(window, _("ROMM").c_str())
{
	RommConfig config = RommConfig::load();
	mWasEnabled = config.enabled;
	mNeedsMenuReload = false;

	auto theme = ThemeData::getMenuTheme();

	addGroup(_("INTEGRATION"));

	mEnabled = addSwitch(_("ENABLE ROMM INTEGRATION"),
		_("Show RomM in the main menu and use the server as a game source."),
		CONF_ENABLED, false, [this] { mNeedsMenuReload = true; });

	addGroup(_("SERVER"));

	addInputTextRow(_("SERVER ADDRESS"), config.url, false, nullptr, [this](const std::string& value)
	{
		bool wasPaired = RommConfig::load().isPaired();

		SystemConf::getInstance()->set(CONF_URL, normalizeUrl(value));
		SystemConf::getInstance()->saveSystemConf();

		// A token belongs to the server that issued it: changing the address unpairs.
		RommConfig after = RommConfig::load();
		if (!after.token.empty() && !after.isPaired())
		{
			RommConfig::clearCredentials(true);
			if (wasPaired)
				mWindow->displayNotificationMessage(_("ROMM SERVER CHANGED; THIS DEVICE IS NOW UNPAIRED"));
		}

		if (mStatus != nullptr)
		{
			mStatus->setText(accountText(RommConfig::load()));
			mMenu.updateSize();
		}
	});

	mInsecure = addSwitch(_("ALLOW SELF-SIGNED CERTIFICATE"),
		_("Only for HTTPS servers using a certificate you created yourself."),
		CONF_INSECURE, false, nullptr);

	addGroup(_("ACCOUNT"));

	mStatus = std::make_shared<TextComponent>(window, accountText(config), theme->Text.font, theme->Text.color);
	addWithLabel(_("STATUS"), mStatus);

	addEntry(_("TEST CONNECTION"), true, [this] { testConnection(); });
	addEntry(_("PAIR THIS DEVICE"), true, [this] { pairDevice(); });
	addEntry(_("ENTER A PAIRING CODE"), true, [this] { enterPairingCode(); });

	if (config.isPaired())
		addEntry(_("UNPAIR THIS DEVICE"), true, [this] { unpair(); });

	addGroup(_("LIBRARY"));

	std::string syncStatus = RommSync::getStatus();
	addWithLabel(_("SYNC STATUS"), std::make_shared<TextComponent>(window, syncStatus.empty() ? _("NOT SYNCHRONIZED") : syncStatus, theme->Text.font, theme->Text.color));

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
		});
	});
}

void GuiRommSettings::open(Window* window)
{
	window->pushGui(new GuiRommSettings(window));
}

RommConfig GuiRommSettings::currentConfig()
{
	RommConfig config = RommConfig::load();

	// Values being edited are not saved before the screen closes.
	config.url = SystemConf::getInstance()->get(CONF_URL);
	if (mEnabled != nullptr)
		config.enabled = mEnabled->getState();
	if (mInsecure != nullptr)
		config.allowSelfSigned = mInsecure->getState();

	return config;
}

void GuiRommSettings::reopen()
{
	Window* window = mWindow;
	close();
	window->pushGui(new GuiRommSettings(window));
}

void GuiRommSettings::testConnection()
{
	RommConfig config = currentConfig();
	if (config.baseUrl().empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ENTER THE SERVER ADDRESS FIRST.")));
		return;
	}

	Window* window = mWindow;
	window->pushGui(new GuiLoading<ServerInfo>(window, _("CONTACTING THE SERVER..."),
		[config](IGuiLoadingHandler*)
		{
			return probeServer(config.baseUrl(), config.allowSelfSigned);
		},
		[window](ServerInfo info)
		{
			if (!info.reachable)
			{
				window->pushGui(new GuiMsgBox(window, _("UNABLE TO REACH THE ROMM SERVER") + "\n" + info.error,
					_("OK"), nullptr, ICON_ERROR));
				return;
			}

			std::string message = _("ROMM SERVER REACHABLE") + "\n" +
				_("VERSION") + ": " + (info.version.empty() ? _("UNKNOWN") : info.version);

			message += "\n";
			message += info.supportsDevicePairing
				? _("DEVICE PAIRING IS AVAILABLE")
				: _("USE A PAIRING CODE CREATED IN THE ROMM WEB INTERFACE");

			window->pushGui(new GuiMsgBox(window, message));
		}));
}

void GuiRommSettings::pairDevice()
{
	RommConfig config = currentConfig();
	if (config.baseUrl().empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ENTER THE SERVER ADDRESS FIRST.")));
		return;
	}

	Window* window = mWindow;
	std::string url = config.baseUrl();
	bool insecure = config.allowSelfSigned;

	window->pushGui(new GuiLoading<ServerInfo>(window, _("CONTACTING THE SERVER..."),
		[url, insecure](IGuiLoadingHandler*)
		{
			return probeServer(url, insecure);
		},
		[this, window, config](ServerInfo info)
		{
			if (!info.reachable)
			{
				window->pushGui(new GuiMsgBox(window, _("UNABLE TO REACH THE ROMM SERVER") + "\n" + info.error,
					_("OK"), nullptr, ICON_ERROR));
				return;
			}

			if (!info.supportsDevicePairing)
			{
				enterPairingCode();
				return;
			}

			window->pushGui(new GuiRommPairing(window, config, [this](bool paired)
			{
				if (paired)
			    {
				    RommSync::requestSync(true);
				    reopen();
			    }
			}));
		}));
}

void GuiRommSettings::enterPairingCode()
{
	RommConfig config = currentConfig();
	if (config.baseUrl().empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ENTER THE SERVER ADDRESS FIRST.")));
		return;
	}

	Window* window = mWindow;
	auto onCode = [this, window, config](const std::string& code)
	{
		window->pushGui(new GuiLoading<std::string>(window, _("PAIRING..."),
			[config, code](IGuiLoadingHandler*)
			{
				RommConfig cfg = config;
				std::string error;
				return exchangePairingCode(cfg, code, error) ? std::string() : error;
			},
			[this, window](std::string error)
			{
				if (!error.empty())
				{
					window->pushGui(new GuiMsgBox(window, _("PAIRING FAILED") + "\n" + error,
						_("OK"), nullptr, ICON_ERROR));
					return;
				}

				window->displayNotificationMessage(_("PAIRED WITH ROMM"));
			    RommSync::requestSync(true);
			    reopen();
			}));
	};

	if (Settings::getInstance()->getBool("UseOSK"))
		window->pushGui(new GuiTextEditPopupKeyboard(window, _("ROMM PAIRING CODE"), "", onCode, false));
	else
		window->pushGui(new GuiTextEditPopup(window, _("ROMM PAIRING CODE"), "", onCode, false));
}

void GuiRommSettings::unpair()
{
	Window* window = mWindow;

	window->pushGui(new GuiMsgBox(window, _("UNPAIR THIS DEVICE FROM ROMM?"),
		_("YES"), [this]
		{
			RommConfig::clearCredentials(true);
			reopen();
		},
		_("NO"), nullptr));
}
