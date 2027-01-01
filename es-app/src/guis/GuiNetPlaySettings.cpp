#include "GuiNetPlaySettings.h"
#include "SystemConf.h"
#include "ThreadedHasher.h"
#include "components/OptionListComponent.h"
#include "components/SwitchComponent.h"
#include "es_rust_netplay_page.h"
#include "guis/SettingsRow.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "GuiHashStart.h"
#include "resources/ResourceManager.h"
#include <unordered_map>

using Utils::RustText::text;
using Utils::RustText::view;

#define fake_gettext_paris _("PARIS")
#define fake_gettext_osaka _("OSAKA")
#define fake_gettext_seoul _("SEOUL")

static std::vector<std::pair<std::string, std::string>> communityRelayServers;

// The games are indexed at once when NetPlay is switched on
static void addNetplayState(Window* window, GuiSettings* page)
{
	auto enableNetplay = std::make_shared<SwitchComponent>(window, SystemConf::getInstance()->getBool("global.netplay"));
	page->addWithLabel(_("ENABLE NETPLAY"), enableNetplay);
	page->addSaveFunc([window, enableNetplay]
	    {
		const bool isOn = enableNetplay->getState();
		if (SystemConf::getInstance()->setBool("global.netplay", isOn) && isOn && !ThreadedHasher::isRunning())
			ThreadedHasher::start(window, ThreadedHasher::HASH_NETPLAY_CRC, false, true); });
}

GuiNetPlaySettings::GuiNetPlaySettings(Window* window, int selectItem) : GuiSettings(window, _("NETPLAY SETTINGS").c_str())
{
	const std::string port = SystemConf::getInstance()->get("global.netplay.port");
	const EsText defaultPort = es_netplay_default_port(view(port));
	if (defaultPort.length != 0)
		SystemConf::getInstance()->set("global.netplay.port", text(defaultPort));

	addPart(EsSettingsPart::Netplay, { .open = [this, selectItem](EsRowAction action)
	                                     {
		if (action == EsRowAction::AccountState)
			addNetplayState(mWindow, this);
		else if (action == EsRowAction::AccountName)
			addInputTextConfigRow(_("NICKNAME"), "global.netplay.nickname", false);
		else if (action == EsRowAction::NetplayPort)
			addInputTextConfigRow(_("PORT"), "global.netplay.port", false);
		else if (action == EsRowAction::RelayServer)
			addRelayServerOptions(selectItem);
		else if (ThreadedHasher::checkCloseIfRunning(mWindow))
			mWindow->pushGui(new GuiHashStart(mWindow, ThreadedHasher::HASH_NETPLAY_CRC)); } });
}

namespace
{
	std::vector<EsNetplayRelayServer> relayServerViews(const std::vector<std::pair<std::string, std::string>>& servers)
	{
		std::vector<EsNetplayRelayServer> views;
		views.reserve(servers.size());
		for (const auto& [id, address] : servers)
			views.push_back({ view(id), view(address) });
		return views;
	}
}   // namespace

void GuiNetPlaySettings::loadCommunityRelayServers()
{
	communityRelayServers.clear();

	std::string xmlpath = ResourceManager::getInstance()->getResourcePath(":/community_relay_servers.xml");
	if (!Utils::FileSystem::exists(xmlpath))
		return;

	LOG(LogInfo) << "Parsing XML file \"" << xmlpath << "\"...";

	const std::string xml = Utils::FileSystem::readAllText(xmlpath);
	es_netplay_relay_servers(view(xml), &communityRelayServers, [](void* out, EsText id, EsText address)
	    {
		    auto* servers = static_cast<std::vector<std::pair<std::string, std::string>>*>(out);
		    servers->emplace_back(text(id), text(address));
		    LOG(LogInfo) << "Loaded community relay server: id=\"" << servers->back().first << "\", address=\"" << servers->back().second << "\""; });
}

void GuiNetPlaySettings::addRelayServerOptions(int selectItem)
{
	if (communityRelayServers.empty())
		loadCommunityRelayServers();

	const std::string customRelayServerAddress = SystemConf::getInstance()->get("global.netplay.customserver");
	const std::string selectedRelayServer = SystemConf::getInstance()->get("global.netplay.relay");
	const auto servers = relayServerViews(communityRelayServers);

	auto relayServer = std::make_shared<OptionListComponent<std::string>>(mWindow, _("USE RELAY SERVER"), false);
	const bool showsCustom = es_netplay_relay_menu(view(selectedRelayServer), servers.data(), servers.size(), view(customRelayServerAddress), relayServer.get(), [](void* out, const EsNetplayRelayChoice* choice)
	    {
		    auto* list = static_cast<OptionListComponent<std::string>*>(out);
		    list->add(settingsRowText(choice->label), text(choice->value), choice->selected); });

	addWithLabel(_("USE RELAY SERVER"), relayServer, selectItem == 1);

	relayServer->setSelectedChangedCallback([this](const std::string& newRelayServer)
	    {
		const std::string originalCustomServerAddress = SystemConf::getInstance()->get("global.netplay.customserver");
		const std::string backupCustomServerAddress = SystemConf::getInstance()->get("global.netplay.customserver.backup");
		const auto servers = relayServerViews(communityRelayServers);

		es_netplay_relay_change(view(newRelayServer), view(originalCustomServerAddress), view(backupCustomServerAddress), servers.data(), servers.size(), nullptr, [](void*, EsText key, EsText value)
		    { SystemConf::getInstance()->set(text(key), text(value)); });

		replaceWith([window = mWindow]
		    { window->pushGui(new GuiNetPlaySettings(window, 1)); }); });

	if (showsCustom)
		addInputTextConfigRow(_("CUSTOM RELAY SERVER"), "global.netplay.customserver", false);
}
