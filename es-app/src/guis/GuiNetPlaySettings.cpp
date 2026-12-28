#include "GuiNetPlaySettings.h"
#include "SystemConf.h"
#include "ThreadedHasher.h"
#include "components/OptionListComponent.h"
#include "components/SwitchComponent.h"
#include "utils/XmlDocument.h"
#include "GuiHashStart.h"
#include "resources/ResourceManager.h"
#include <unordered_map>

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
	std::string port = SystemConf::getInstance()->get("global.netplay.port");
	if (port.empty())
		SystemConf::getInstance()->set("global.netplay.port", "55435");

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

void GuiNetPlaySettings::loadCommunityRelayServers()
{
	communityRelayServers.clear();

	std::string xmlpath = ResourceManager::getInstance()->getResourcePath(":/community_relay_servers.xml");
	if (!Utils::FileSystem::exists(xmlpath))
		return;

	LOG(LogInfo) << "Parsing XML file \"" << xmlpath << "\"...";

	Utils::Xml::Document doc;
	std::string error;
	const bool isRead = doc.read(xmlpath, error);
	if (!isRead)
	{
		LOG(LogError) << "Error parsing XML file \"" << xmlpath << "\"!\n	" << error;
		return;
	}

	Utils::Xml::Node root = doc.root().child("community_relay_servers");
	if (!root)
	{
		LOG(LogError) << "Could not find <community_relay_servers> node in \"" << xmlpath << "\"!";
		return;
	}

	for (const auto& server : root.children("server"))
	{
		if (!server.hasAttribute("id"))
			continue;

		std::string id = server.attribute("id");
		if (id.empty())
			continue;

		if (!server.hasAttribute("address"))
			continue;

		std::string address = server.attribute("address");
		if (address.empty())
			continue;

		communityRelayServers.emplace_back(id, address);
		LOG(LogInfo) << "Loaded community relay server: id=\"" << id << "\", address=\"" << address << "\"";
	}
}

void GuiNetPlaySettings::addRelayServerOptions(int selectItem)
{
	if (communityRelayServers.empty())
		loadCommunityRelayServers();

	const std::string customRelayServerAddress = SystemConf::getInstance()->get("global.netplay.customserver");
	std::string selectedRelayServer = SystemConf::getInstance()->get("global.netplay.relay");
	if (selectedRelayServer == "custom")
	{
		for (const auto& kv : communityRelayServers)
		{
			if (kv.second != customRelayServerAddress)
				continue;

			selectedRelayServer = kv.first;
			break;
		}
	}

	auto relayServer = std::make_shared<OptionListComponent<std::string>>(mWindow, _("USE RELAY SERVER"), false);
	relayServer->add(_("NONE"), "", selectedRelayServer.empty());

	// Official RetroArch relay servers
	relayServer->add(_("NEW YORK"), "nyc", selectedRelayServer == "nyc");
	relayServer->add(_("MADRID"), "madrid", selectedRelayServer == "madrid");
	relayServer->add(_("MONTREAL"), "montreal", selectedRelayServer == "montreal");
	relayServer->add(_("SAO PAULO"), "saopaulo", selectedRelayServer == "saopaulo");

	// User Community relay servers
	for (auto& kv : communityRelayServers)
	{
		std::string serverName = kv.first;
		std::string upperName = Utils::String::toUpper(serverName.c_str());
		relayServer->add(_(upperName.c_str()), serverName, selectedRelayServer == serverName);
	}

	// Custom relay server
	relayServer->add(_("CUSTOM"), "custom", selectedRelayServer == "custom");

	if (!relayServer->hasSelection())
		relayServer->selectFirstItem();

	addWithLabel(_("USE RELAY SERVER"), relayServer, selectItem == 1);

	relayServer->setSelectedChangedCallback([this](const std::string& newRelayServer)
	{
		std::string originalCustomServerAddress = SystemConf::getInstance()->get("global.netplay.customserver");
		std::string backupCustomServerAddress = SystemConf::getInstance()->get("global.netplay.customserver.backup");

		auto it = std::find_if(communityRelayServers.begin(), communityRelayServers.end(), [&](const auto& kv) { return kv.first == newRelayServer; });
		if (it != communityRelayServers.end())
		{
			SystemConf::getInstance()->set("global.netplay.relay", "custom");
			SystemConf::getInstance()->set("global.netplay.customserver", it->second);

			bool foundOriginal = std::any_of(communityRelayServers.begin(), communityRelayServers.end(), [&](const auto& kv) { return kv.second == originalCustomServerAddress; });
			if (!foundOriginal)
				SystemConf::getInstance()->set("global.netplay.customserver.backup", originalCustomServerAddress);
		}
		else if (newRelayServer == "custom")
		{
			SystemConf::getInstance()->set("global.netplay.relay", newRelayServer);

			if (!backupCustomServerAddress.empty())
				SystemConf::getInstance()->set("global.netplay.customserver", backupCustomServerAddress);
			else if (std::any_of(communityRelayServers.begin(), communityRelayServers.end(), [&](const auto& kv) { return kv.second == originalCustomServerAddress; }))
				SystemConf::getInstance()->set("global.netplay.customserver", "");
		}
		else
		{
			SystemConf::getInstance()->set("global.netplay.relay", newRelayServer);
		}

		replaceWith([window = mWindow]
		    { window->pushGui(new GuiNetPlaySettings(window, 1)); });
	});

	if (selectedRelayServer == "custom" && std::find_if(communityRelayServers.begin(), communityRelayServers.end(), [&](const auto& kv) { return kv.second == customRelayServerAddress; }) == communityRelayServers.end())
		addInputTextConfigRow(_("CUSTOM RELAY SERVER"), "global.netplay.customserver", false);
}
