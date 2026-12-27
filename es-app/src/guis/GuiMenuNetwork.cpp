#include "guis/GuiMenuInternal.h"

#include <memory>
#include <thread>

using namespace GuiMenuInternal;

// Network settings: addresses, hostname and wifi enablement.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

// Without internet the answer takes some seconds: the page does not wait for it
static void showInternetState(Window* window, GuiSettings* page, const std::weak_ptr<TextComponent>& status)
{
	std::thread([window, page, status]
	    {
		const bool isConnected = ApiSystem::getInstance()->ping();
		window->postToUiThread([page, status, isConnected]
		    {
			// the text goes away with its page
			const auto text = status.lock();
			if (text == nullptr)
				return;

			text->setText(isConnected ? _("CONNECTED") : _("NOT CONNECTED"));
			page->getMenu().updateSize(); }); })
	    .detach();
}

void GuiMenuPages::openNetworkSettings(bool selectWifiEnable)
{
	// NetworkManager owns the radio state; the setting only mirrors it
	const bool hasWifi = ApiSystem::getInstance()->isScriptingSupported(ApiSystem::WIFI);
	const bool isWifiEnabled = hasWifi && SystemServices::Wifi::isEnabled();

	const auto& theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;
	unsigned int color = theme->Text.color;

	auto s = new GuiSettings(mWindow, _("NETWORK SETTINGS").c_str());
	s->addGroup(_("INFORMATION"));

	auto ip = std::make_shared<TextComponent>(mWindow, ApiSystem::getInstance()->getIpAddress(), font, color);
	s->addWithLabel(_("IP ADDRESS"), ip);

	auto status = std::make_shared<TextComponent>(mWindow, "...", font, color);
	s->addWithLabel(_("INTERNET STATUS"), status);
	showInternetState(mWindow, s, status);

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

	auto enabled = std::make_shared<SwitchComponent>(mWindow);
	enabled->setState(isWifiEnabled);
	s->addWithLabel(_("ENABLE WI-FI"), enabled, selectWifiEnable);

	if (isWifiEnabled)
		s->addSubMenu(_("WI-FI NETWORKS"), [this]
		    { openWifiNetworks(); });

	s->addSaveFunc([window = mWindow, isWifiEnabled, networks = getWifiNetworksState()]
	    {
		SystemConf::getInstance()->setBool("wifi.enabled", isWifiEnabled);
		if (!isWifiEnabled || networks == getWifiNetworksState())
			return;

		SystemConf::getInstance()->saveSystemConf();
		window->pushGui(new GuiLoading<bool>(window, _("PLEASE WAIT"), [](auto /*gui*/)
		    { return ApiSystem::getInstance()->configureWifi(); })); });

	enabled->setOnChangedCallback([this, s, isWifiEnabled, enabled]
	    {
		if (enabled->getState() != isWifiEnabled)
			enableWifi(s, !isWifiEnabled); });

	mWindow->pushGui(s);
}

// A connection can take a minute. The page is then made again, with or without the networks
void GuiMenuPages::enableWifi(GuiSettings* s, bool isEnabled)
{
	auto* conf = SystemConf::getInstance();
	conf->setBool("wifi.enabled", isEnabled);
	const std::string ssid = conf->get("wifi.ssid");
	const std::string key = conf->get("wifi.key");
	const std::string country = conf->get("wifi.country");

	// it is done here: the page must not do it a second time
	s->setSave(false);
	mWindow->pushGui(new GuiLoading<bool>(
	    mWindow, _("PLEASE WAIT"), [isEnabled, ssid, key, country](auto /*gui*/)
	    { return isEnabled ? ApiSystem::getInstance()->enableWifi(ssid, key, country) : ApiSystem::getInstance()->disableWifi(); },
	    [this, s](bool /*isDone*/)
	    { s->replaceWith([this]
		      { openNetworkSettings(true); }); }));
}
