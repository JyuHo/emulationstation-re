// General options of the collections page: the sort order, the start system and gamelist, and the
// visibility switches. Changing one asks the page to reload either the systems or the whole list.
#include "guis/GuiCollectionSystemsOptions.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "components/OptionListComponent.h"
#include "components/SwitchComponent.h"

#include <string>

// The sort order selects how the system view is built, so changing it reloads every system. The
// start system and gamelist only affect the next boot, and the visibility switches decide which
// systems and collections take part in the lists.
void GuiCollectionSystemsOptions::addCollectionOptions()
{
	addGroup(_("OPTIONS"));

	// SORT COLLECTIONS AND SYSTEMS
	std::string sortMode = Settings::getInstance()->getString("SortSystems");

	auto sortType = std::make_shared<OptionListComponent<std::string>>(mWindow, _("SORT COLLECTIONS AND SYSTEMS"), false);
	sortType->add(_("NO"), "", sortMode.empty());
	sortType->add(_("ALPHABETICALLY"), "alpha", sortMode == "alpha");

	if (SystemData::IsManufacturerSupported)
	{
		sortType->add(_("BY MANUFACTURER"), "manufacturer", sortMode == "manufacturer");
		sortType->add(_("BY HARDWARE TYPE THEN ALPHABETICALLY"), "hardware", sortMode == "hardware");
		sortType->add(_("BY HARDWARE TYPE THEN YEAR"), "hardware-year", sortMode == "hardware-year");
		sortType->add(_("BY MANUFACTURER AND TYPE"), "subgroup", sortMode == "subgroup");
		sortType->add(_("BY RELEASE YEAR"), "releaseDate", sortMode == "releaseDate");
	}

	if (!sortType->hasSelection())
		sortType->selectFirstItem();

	addWithLabel(_("SORT SYSTEMS"), sortType);
	addSaveFunc([this, sortType]
	    {
		if (Settings::getInstance()->setString("SortSystems", sortType->getSelected()))
			setVariable("reloadAll", true); });

	// START ON SYSTEM
	std::string startupSystem = Settings::getInstance()->getString("StartupSystem");

	auto systemfocus_list = std::make_shared<OptionListComponent<std::string>>(mWindow, _("START ON SYSTEM"), false);
	systemfocus_list->add(_("NONE"), "", startupSystem == "");
	systemfocus_list->add(_("RESTORE LAST SELECTED"), "lastsystem", startupSystem == "lastsystem");

	if (SystemData::IsManufacturerSupported && (Settings::getInstance()->getString("SortSystems") == "manufacturer" || Settings::getInstance()->getString("SortSystems") == "subgroup"))
	{
		std::string man;
		for (auto system : SystemData::sSystemVector)
		{
			if (!system->isVisible())
				continue;

			if (man != system->getSystemMetadata().manufacturer)
			{
				systemfocus_list->addGroup(system->getSystemMetadata().manufacturer);
				man = system->getSystemMetadata().manufacturer;
			}

			systemfocus_list->add(system->getName(), system->getName(), startupSystem == system->getName());
		}
	}
	else
	{
		for (auto system : SystemData::sSystemVector)
			if (system->isVisible())
				systemfocus_list->add(system->getName(), system->getName(), startupSystem == system->getName());
	}

	if (!systemfocus_list->hasSelection())
		systemfocus_list->selectFirstItem();

	addWithLabel(_("START ON SYSTEM"), systemfocus_list);
	addSaveFunc([systemfocus_list]
	    { 
		Settings::getInstance()->setString("StartupSystem", systemfocus_list->getSelected()); 
		Settings::getInstance()->setString("LastSystem", ""); });

	// START ON GAMELIST
	auto startOnGamelist = std::make_shared<SwitchComponent>(mWindow);
	startOnGamelist->setState(Settings::getInstance()->getBool("StartupOnGameList"));
	addWithLabel(_("START ON GAMELIST"), startOnGamelist);
	addSaveFunc([startOnGamelist]
	    { Settings::getInstance()->setBool("StartupOnGameList", startOnGamelist->getState()); });

	auto bundleCustomCollectionsEx = std::make_shared<OptionListComponent<std::string>>(mWindow, _("GROUP CUSTOM COLLECTIONS"), false);
	bundleCustomCollectionsEx->addRange({ { _("UNTHEMED"), "" }, { "NEVER", "false" }, { "ALWAYS", "true" } }, Settings::getInstance()->getString("UseCustomCollectionsSystemEx"));
	addWithLabel(_("GROUP CUSTOM COLLECTIONS"), bundleCustomCollectionsEx);
	addSaveFunc([this, bundleCustomCollectionsEx]
	    {
		if (Settings::getInstance()->setString("UseCustomCollectionsSystemEx", bundleCustomCollectionsEx->getSelected()))
			setVariable("reloadAll", true); });

	// GROUP UNTHEMED CUSTOM COLLECTIONS
	/*
	std::shared_ptr<SwitchComponent> bundleCustomCollections = std::make_shared<SwitchComponent>(mWindow);
	bundleCustomCollections->setState(Settings::getInstance()->getBool("UseCustomCollectionsSystem"));
	addWithLabel(_("GROUP UNTHEMED CUSTOM COLLECTIONS"), bundleCustomCollections);
	addSaveFunc([this, bundleCustomCollections]
	{
	    if (Settings::getInstance()->setBool("UseCustomCollectionsSystem", bundleCustomCollections->getState()))
	        setVariable("reloadAll", true);
	});*/

	/*


	std::shared_ptr<SwitchComponent> sortAllSystemsSwitch = std::make_shared<SwitchComponent>(mWindow);
	sortAllSystemsSwitch->setState(Settings::getInstance()->getBool("SortAllSystems"));
	addWithLabel(_("SORT CUSTOM COLLECTIONS AND SYSTEMS"), sortAllSystemsSwitch);
	addSaveFunc([this, sortAllSystemsSwitch]
	{
	    if (Settings::getInstance()->setBool("SortAllSystems", sortAllSystemsSwitch->getState()))
	        setVariable("reloadAll", true);
	});
	*/
	std::shared_ptr<SwitchComponent> toggleSystemNameInCollections = std::make_shared<SwitchComponent>(mWindow);
	toggleSystemNameInCollections->setState(Settings::getInstance()->getBool("CollectionShowSystemInfo"));
	addWithLabel(_("SHOW SYSTEM NAME IN COLLECTIONS"), toggleSystemNameInCollections);
	addSaveFunc([this, toggleSystemNameInCollections]
	    {
		if (Settings::getInstance()->setBool("CollectionShowSystemInfo", toggleSystemNameInCollections->getState()))
		{
			SystemData::resetSettings();
			FileData::resetSettings();
			setVariable("reloadAll", true);
		} });

	std::shared_ptr<SwitchComponent> alsoHideGames = std::make_shared<SwitchComponent>(mWindow);
	alsoHideGames->setState(Settings::HiddenSystemsShowGames());
	addWithLabel(_("SHOW GAMES OF HIDDEN SYSTEMS IN COLLECTIONS"), alsoHideGames);
	addSaveFunc([this, alsoHideGames]
	    {
		if (Settings::setHiddenSystemsShowGames(alsoHideGames->getState()))
		{
			FileData::resetSettings();
			setVariable("reloadSystems", true);
		} });

	addSwitch(_("SHOW EMPTY SYSTEMS"), "LoadEmptySystems", true, [&]
	    { setVariable("reloadSystems", true); });
	addSwitch(_("DON'T SHOW GROUPS WITH ONLY ONE SYSTEM"), "HideUniqueGroups", true, [&]
	    { setVariable("reloadSystems", true); });
	addSwitch(_("GROUP GAME CLONES/VERSIONS"), _("Show single entry for games with clones / multiple versions"), "GroupCloneGames", true, [&]
	    { setVariable("reloadAll", true); });
	addSwitch(_("ASK WHICH VERSION TO LAUNCH"), _("Show the list of versions when launching a grouped game. When off, the default version chosen in the game options is launched."), "ShowVersionSelectorOnLaunch", true, nullptr);
}
