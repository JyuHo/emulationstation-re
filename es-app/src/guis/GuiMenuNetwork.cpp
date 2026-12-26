#include "guis/GuiMenuInternal.h"

using namespace GuiMenuInternal;

// Network settings: addresses, hostname and wifi enablement.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::openNetworkSettings(bool selectWifiEnable)
{
	// NetworkManager owns the radio state; the setting only mirrors it
	const bool hasWifi = ApiSystem::getInstance()->isScriptingSupported(ApiSystem::WIFI);
	bool baseWifiEnabled = hasWifi && SystemServices::Wifi::isEnabled();

	const auto& theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;
	unsigned int color = theme->Text.color;

	Window* window = mWindow;

	auto s = new GuiSettings(mWindow, _("NETWORK SETTINGS").c_str());
	s->addGroup(_("INFORMATION"));

	auto ip = std::make_shared<TextComponent>(mWindow, ApiSystem::getInstance()->getIpAddress(), font, color);
	s->addWithLabel(_("IP ADDRESS"), ip);

	auto status = std::make_shared<TextComponent>(mWindow, ApiSystem::getInstance()->ping() ? _("CONNECTED") : _("NOT CONNECTED"), font, color);
	s->addWithLabel(_("INTERNET STATUS"), status);

	// Network Indicator
	auto networkIndicator = std::make_shared<SwitchComponent>(mWindow);
	networkIndicator->setState(Settings::getInstance()->getBool("ShowNetworkIndicator"));
	s->addWithLabel(_("SHOW NETWORK INDICATOR"), networkIndicator);
	s->addSaveFunc([networkIndicator]
	    { Settings::getInstance()->setBool("ShowNetworkIndicator", networkIndicator->getState()); });

	s->addGroup(_("SETTINGS"));

	// Hostname
	if (SystemServices::hasCommand("hostnamectl"))
	{
		const std::string baseHostname = SystemConf::getInstance()->get("system.hostname");
		s->addInputTextConfigRow(_("HOSTNAME"), "system.hostname", false);
		s->addSaveFunc([baseHostname]
		    {
			const std::string hostname = SystemConf::getInstance()->get("system.hostname");
			if (!hostname.empty() && hostname != baseHostname)
				SystemServices::run({ "hostnamectl", "set-hostname", hostname }); });
	}

	if (!hasWifi)
	{
		mWindow->pushGui(s);
		return;
	}

	// Wifi enable
	auto enable_wifi = std::make_shared<SwitchComponent>(mWindow);
	enable_wifi->setState(baseWifiEnabled);
	s->addWithLabel(_("ENABLE WI-FI"), enable_wifi, selectWifiEnable);

	// window, title, settingstring,
	const std::string baseSSID = SystemConf::getInstance()->get("wifi.ssid");
	const std::string baseKEY = SystemConf::getInstance()->get("wifi.key");
	const std::string baseOthers = getOtherWifiNetworksState();
	const std::string baseCountry = SystemConf::getInstance()->get("wifi.country");

	if (baseWifiEnabled)
		s->addSubMenu(_("WI-FI NETWORKS"), [this]
		    { openWifiNetworks(); });

	s->addSaveFunc([baseWifiEnabled, baseSSID, baseKEY,
	                   baseOthers, baseCountry,
	                   enable_wifi, window]
	    {
		bool wifienabled = enable_wifi->getState();

		SystemConf::getInstance()->setBool("wifi.enabled", wifienabled);

		if (wifienabled)
		{
			std::string newSSID = SystemConf::getInstance()->get("wifi.ssid");
			std::string newKey = SystemConf::getInstance()->get("wifi.key");
			std::string newCountry = SystemConf::getInstance()->get("wifi.country");

			const bool primaryChanged = baseSSID != newSSID || baseKEY != newKey;
			const bool countryChanged = baseCountry != newCountry;

			if (!baseWifiEnabled || countryChanged)
			{
				SystemConf::getInstance()->saveSystemConf();

				if (ApiSystem::getInstance()->enableWifi(newSSID, newKey, newCountry))
					window->pushGui(new GuiMsgBox(window, _("WI-FI ENABLED")));
				else
					window->pushGui(new GuiMsgBox(window, _("WI-FI CONFIGURATION ERROR")));
			}
			else if (primaryChanged || baseOthers != getOtherWifiNetworksState())
			{
				SystemConf::getInstance()->saveSystemConf();
				ApiSystem::getInstance()->configureWifi();
			}
		}
		else if (baseWifiEnabled)
			ApiSystem::getInstance()->disableWifi(); });

	enable_wifi->setOnChangedCallback([this, s, baseWifiEnabled, enable_wifi]()
	    {
		bool wifienabled = enable_wifi->getState();
		if (baseWifiEnabled != wifienabled)
		{
			SystemConf::getInstance()->setBool("wifi.enabled", wifienabled);

			if (wifienabled)
			{
				std::string country = SystemConf::getInstance()->get("wifi.country");
				ApiSystem::getInstance()->enableWifi(SystemConf::getInstance()->get("wifi.ssid"), SystemConf::getInstance()->get("wifi.key"), country);
			}
			else
				ApiSystem::getInstance()->disableWifi();

			// The state of the wifi is already written: the page must not do it a second time
			s->setSave(false);
			s->replaceWith([this]
			    { openNetworkSettings(true); });
		} });

	mWindow->pushGui(s);
}
