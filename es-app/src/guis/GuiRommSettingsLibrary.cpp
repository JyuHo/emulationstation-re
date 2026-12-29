#include "guis/GuiRommSettings.h"
#include "guis/GuiRommSettingsSwitches.h"

#include "LocaleES.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/TextComponent.h"
#include "es_rust.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiRommBios.h"
#include "guis/RommPageText.h"
#include "romm/RommBios.h"
#include "romm/RommCatalog.h"
#include "romm/RommCollections.h"
#include "romm/RommSync.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

using namespace Romm;

namespace
{
	std::string gamesText(size_t count)
	{
		std::string text;
		es_romm_games_text(count, &text, appendRommText);
		return text;
	}

	// The synced library stores one snapshot XML per system
	std::vector<RommSwitches::Item> systemItems(const RommConfig& config)
	{
		const std::string folder = getLibraryDir(config.baseUrl());
		std::vector<RommSwitches::Item> items;
		if (!Utils::FileSystem::isDirectory(folder))
			return items;

		for (const auto& file : Utils::FileSystem::getDirContent(folder, false, false))
		{
			if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) != ".xml")
				continue;
			const std::string system = Utils::FileSystem::getStem(file);
			const std::string library = Utils::FileSystem::readAllText(file);
			items.push_back({ system, RommCatalog::getSystemFullName(system), gamesText(es_romm_count_games(Utils::RustText::view(library))), !config.hiddenSystems.contains(system) });
		}
		RommSwitches::sort(items);
		return items;
	}

	std::vector<RommSwitches::Item> collectionItems(const RommConfig& config)
	{
		std::vector<RommCollection> collections;
		readCollectionsSnapshot(getCollectionsSnapshotPath(config.baseUrl()), collections);

		std::vector<RommSwitches::Item> items;
		for (const auto& collection : collections)
		{
			std::string description;
			es_romm_switch_description(collection.games.size(), collection.smart, &description, appendRommText);
			items.push_back({ collection.key, collectionDisplayName(collection), description, config.collections.contains(collection.key) });
		}
		RommSwitches::sort(items);
		return items;
	}

	void reloadGames(Window* window)
	{
		window->postToUiThread([window]
		    { ViewController::reloadAllGames(window, false); });
	}
}   // namespace

// The switches only control visibility; hidden systems are kept in the configuration so they
// stay hidden when they come back on the server.
void GuiRommSettings::openSystems()
{
	const RommConfig config = RommConfig::load();
	const auto items = systemItems(config);
	if (items.empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("NO ROMM GAMES YET. SYNCHRONIZE FIRST.")));
		return;
	}

	RommSwitches::open(mWindow, _("ROMM SYSTEMS"), items, [window = mWindow, before = config.hiddenSystems](const RommSwitches::States& states)
	    {
		const auto hidden = RommSwitches::withState(before, states, false);
		if (hidden == before)
			return;
		saveHiddenSystems(hidden);
		RommSync::clearPendingChanges();
		reloadGames(window); });
}

// Collections come from the same sync snapshot. Selected collections are
// persisted and drive the generated EmulationStation collections.
void GuiRommSettings::openCollections()
{
	const RommConfig config = RommConfig::load();
	const auto items = collectionItems(config);
	if (items.empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("NO ROMM COLLECTIONS YET. SYNCHRONIZE FIRST.")));
		return;
	}

	RommSwitches::open(mWindow, _("ROMM COLLECTIONS"), items, [window = mWindow, before = config.collections](const RommSwitches::States& states)
	    {
		const auto selected = RommSwitches::withState(before, states, true);
		if (selected == before)
			return;
		saveSelectedCollections(selected);
		reloadGames(window); });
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
