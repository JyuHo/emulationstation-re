#include "guis/GuiRommSettings.h"

#include "guis/GuiMsgBox.h"
#include "guis/GuiRommBios.h"
#include "components/SwitchComponent.h"
#include "components/TextComponent.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "views/ViewController.h"
#include "Window.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include "romm/RommBios.h"
#include "romm/RommCatalog.h"
#include "romm/RommCollections.h"
#include "romm/RommConfig.h"
#include "romm/RommSync.h"

#include <algorithm>
#include <set>

using namespace Romm;

namespace
{
	// Number of games in a system's snapshot file (counted without a full XML parse)
	int countSnapshotGames(const std::string& path)
	{
		std::string text = Utils::FileSystem::readAllText(path);

		int count = 0;
		for (size_t pos = text.find("<rom "); pos != std::string::npos; pos = text.find("<rom ", pos + 5))
			count++;

		return count;
	}
}   // namespace

// The synced library stores one snapshot XML per system. The switches only
// control visibility; hidden systems are kept in the configuration so they
// stay hidden when they come back on the server.
void GuiRommSettings::openSystems()
{
	RommConfig config = RommConfig::load();
	std::string libraryDir = getLibraryDir(config.baseUrl());

	// Systems with RomM games, sorted by full name
	std::vector<std::pair<std::string, std::string>> systems;   // full name, system
	if (Utils::FileSystem::isDirectory(libraryDir))
	{
		for (const auto& file : Utils::FileSystem::getDirContent(libraryDir, false, false))
		{
			if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) != ".xml")
				continue;

			std::string system = Utils::FileSystem::getStem(file);
			systems.push_back(std::make_pair(RommCatalog::getSystemFullName(system), system));
		}
	}

	if (systems.empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("NO ROMM GAMES YET. SYNCHRONIZE FIRST.")));
		return;
	}

	std::sort(systems.begin(), systems.end(), [](const std::pair<std::string, std::string>& a, const std::pair<std::string, std::string>& b)
	    { return Utils::String::toLower(a.first) < Utils::String::toLower(b.first); });

	Window* window = mWindow;
	auto gui = new GuiSettings(window, _("ROMM SYSTEMS").c_str());
	auto switches = std::make_shared<std::vector<std::pair<std::string, std::shared_ptr<SwitchComponent>>>>();

	for (const auto& item : systems)
	{
		int games = countSnapshotGames(libraryDir + "/" + item.second + ".xml");

		auto sw = std::make_shared<SwitchComponent>(window);
		sw->setState(config.hiddenSystems.find(item.second) == config.hiddenSystems.cend());
		gui->addWithDescription(item.first, std::to_string(games) + " " + _("GAMES"), sw);
		switches->push_back(std::make_pair(item.second, sw));
	}

	std::set<std::string> before = config.hiddenSystems;

	gui->addSaveFunc([window, switches, before]
	    {
		// Keep hidden systems that are not in the list (no RomM games right now)
		std::set<std::string> hidden = before;
		for (const auto& item : *switches)
		{
			if (item.second->getState())
				hidden.erase(item.first);
			else
				hidden.insert(item.first);
		}

		if (hidden == before)
			return;

		saveHiddenSystems(hidden);
		SystemConf::getInstance()->saveSystemConf();
		RommSync::clearPendingChanges();
		window->postToUiThread([window] { ViewController::reloadAllGames(window, false); }); });

	window->pushGui(gui);
}

// Collections come from the same sync snapshot. Selected collections are
// persisted and drive the generated EmulationStation collections.
void GuiRommSettings::openCollections()
{
	RommConfig config = RommConfig::load();

	std::vector<RommCollection> collections;
	readCollectionsSnapshot(getCollectionsSnapshotPath(config.baseUrl()), collections);

	if (collections.empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("NO ROMM COLLECTIONS YET. SYNCHRONIZE FIRST.")));
		return;
	}

	std::sort(collections.begin(), collections.end(), [](const RommCollection& a, const RommCollection& b)
	    { return Utils::String::toLower(collectionDisplayName(a)) < Utils::String::toLower(collectionDisplayName(b)); });

	Window* window = mWindow;
	auto gui = new GuiSettings(window, _("ROMM COLLECTIONS").c_str());
	auto switches = std::make_shared<std::vector<std::pair<std::string, std::shared_ptr<SwitchComponent>>>>();

	for (const auto& c : collections)
	{
		auto sw = std::make_shared<SwitchComponent>(window);
		sw->setState(config.collections.find(c.key) != config.collections.cend());

		std::string description = std::to_string(c.games.size()) + " " + _("GAMES");
		if (c.smart)
			description += " - " + _("SMART COLLECTION");

		gui->addWithDescription(collectionDisplayName(c), description, sw);
		switches->push_back(std::make_pair(c.key, sw));
	}

	std::set<std::string> before = config.collections;

	gui->addSaveFunc([window, switches, before]
	    {
		// Keep selected collections that are not in the list (not on the server right now)
		std::set<std::string> selected = before;
		for (const auto& item : *switches)
		{
			if (item.second->getState())
				selected.insert(item.first);
			else
				selected.erase(item.first);
		}

		if (selected == before)
			return;

		saveSelectedCollections(selected);
		SystemConf::getInstance()->saveSystemConf();
		window->postToUiThread([window] { ViewController::reloadAllGames(window, false); }); });

	window->pushGui(gui);
}

// BIOS downloads are delegated to the dedicated RomM BIOS screen.
void GuiRommSettings::openBios()
{
	Window* window = mWindow;
	auto gui = new GuiSettings(window, _("BIOS").c_str());

	gui->addWithLabel(_("FIRMWARE AVAILABLE"), std::make_shared<TextComponent>(window, std::to_string(firmwareCount()), ThemeData::getMenuTheme()->Text.font, ThemeData::getMenuTheme()->Text.color));

	gui->addEntry(_("DOWNLOAD ALL ROMM FIRMWARE"), true, [window]
	    { GuiRommBios::downloadAll(window); });
	gui->addEntry(_("DOWNLOAD MISSING BIOS"), true, [window]
	    { GuiRommBios::downloadMissing(window); });

	window->pushGui(gui);
}
