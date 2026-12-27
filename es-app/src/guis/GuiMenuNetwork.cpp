#include "WifiSlots.h"
#include "guis/GuiMenuInternal.h"

#include <memory>
#include <thread>

using namespace GuiMenuInternal;

// Network settings: addresses, hostname and wifi enablement. Rust gives the order of the rows
// (rust/es-utils/src/settings_page/computer.rs).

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
	auto s = new GuiSettings(mWindow, _("NETWORK SETTINGS").c_str());
	s->addPart(EsSettingsPart::Network, { .open = [this, s, selectWifiEnable](EsRowAction action)
	                                        {
		if (action == EsRowAction::NetworkState)
			addNetworkState(s);
		else if (action == EsRowAction::HostName)
			addNetworkHostName(s);
		else
			addNetworkWifi(s, selectWifiEnable); } });
	mWindow->pushGui(s);
}

void GuiMenuPages::addNetworkState(GuiSettings* s)
{
	const auto& theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;
	unsigned int color = theme->Text.color;

	auto ip = std::make_shared<TextComponent>(mWindow, ApiSystem::getInstance()->getIpAddress(), font, color);
	s->addWithLabel(_("IP ADDRESS"), ip);

	auto status = std::make_shared<TextComponent>(mWindow, "...", font, color);
	s->addWithLabel(_("INTERNET STATUS"), status);
	showInternetState(mWindow, s, status);
}

void GuiMenuPages::addNetworkHostName(GuiSettings* s)
{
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
}

void GuiMenuPages::addNetworkWifi(GuiSettings* s, bool selectWifiEnable)
{
	if (!ApiSystem::getInstance()->isScriptingSupported(ApiSystem::WIFI))
		return;

	// NetworkManager owns the radio state; the setting only mirrors it
	const bool isEnabled = SystemServices::Wifi::isEnabled();
	auto enabled = std::make_shared<SwitchComponent>(mWindow);
	enabled->setState(isEnabled);
	s->addWithLabel(_("ENABLE WI-FI"), enabled, selectWifiEnable);

	if (isEnabled)
		s->addSubMenu(_("WI-FI NETWORKS"), [this]
		    { openWifiNetworks(); });

	s->addSaveFunc([window = mWindow, isEnabled, networks = WifiSlots::state()]
	    {
		SystemConf::getInstance()->setBool("wifi.enabled", isEnabled);
		if (!isEnabled || networks == WifiSlots::state())
			return;

		SystemConf::getInstance()->saveSystemConf();
		window->pushGui(new GuiLoading<bool>(window, _("PLEASE WAIT"), [](auto /*gui*/)
		    { return ApiSystem::getInstance()->configureWifi(); })); });

	enabled->setOnChangedCallback([this, s, isEnabled, enabled]
	    {
		if (enabled->getState() != isEnabled)
			enableWifi(s, !isEnabled); });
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
