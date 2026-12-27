// Collection lists of the collections page: the automatic and custom collections, grouped by kind,
// with the entry that enables each one. The save callback of the page reads both lists.
#include "guis/GuiCollectionSystemsOptions.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "components/OptionListComponent.h"

#include <map>
#include <string>

void GuiCollectionSystemsOptions::addSystemsToMenu()
{
	std::map<std::string, CollectionSystemData>& autoSystems = CollectionSystemManager::get()->getAutoCollectionSystems();

	autoOptionList = std::make_shared<OptionListComponent<std::string>>(mWindow, _("SELECT COLLECTIONS"), true);
	autoOptionList->addGroup(_("AUTOMATIC COLLECTIONS"));

	const auto addAutomatic = [this](const CollectionSystemData& collection)
	{
		autoOptionList->add(collection.decl.longName, collection.decl.name, collection.isEnabled, false);
		mAutomaticNames.push_back(collection.decl.name);
	};

	bool hasGroup = false;
	bool hasGenreGroup = false;

	auto arcadeGames = CollectionSystemManager::get()->getArcadeCollection()->getRootFolder()->getFilesRecursive(GAME);

	// add Auto Systems && preserve order
	for (const auto& systemDecl : CollectionSystemManager::getSystemDecls())
	{
		auto it = autoSystems.find(systemDecl.name);
		if (it == autoSystems.cend())
			continue;

		if (it->second.decl.displayIfEmpty)
			addAutomatic(it->second);
		else if (it->second.decl.isGenreCollection())   // Genre collections
		{
			if (!hasGenreGroup)
			{
				autoOptionList->addGroup(_("PER GENRE"));
				hasGenreGroup = true;
			}

			addAutomatic(it->second);
		}
		else if (it->second.decl.isArcadeSubSystem())   // Arcade collections
		{
			bool hasGames = false;

			if (it->second.isPopulated)
				hasGames = it->second.system->getRootFolder()->getChildren().size() > 0;
			else
			{
				for (auto file : arcadeGames)
				{
					if (file->getMetadata(MetaDataId::ArcadeSystemName) == systemDecl.themeFolder)
					{
						hasGames = true;
						break;
					}
				}
			}

			if (!hasGames)
				continue;

			if (!hasGroup)
			{
				autoOptionList->addGroup(_("ARCADE SYSTEMS"));
				hasGroup = true;
			}

			addAutomatic(it->second);
		}
	}
	addWithLabel(_("AUTOMATIC GAME COLLECTIONS"), autoOptionList);

	std::map<std::string, CollectionSystemData> customSystems = CollectionSystemManager::get()->getCustomCollectionSystems();

	customOptionList = std::make_shared<OptionListComponent<std::string>>(mWindow, _("SELECT COLLECTIONS"), true);

	customOptionList->addGroup(_("EDITABLE COLLECTIONS"));

	for (const auto& sys : customSystems)
		if (sys.second.filteredIndex == nullptr)
			customOptionList->add(sys.second.decl.longName, sys.second.decl.name, sys.second.isEnabled);

	customOptionList->addGroup(_("DYNAMIC COLLECTIONS"));

	for (const auto& sys : customSystems)
		if (sys.second.filteredIndex != nullptr)
			customOptionList->add(sys.second.decl.longName, sys.second.decl.name, sys.second.isEnabled);

	if (customOptionList->size() > 0)
		addWithLabel(_("CUSTOM GAME COLLECTIONS"), customOptionList);
}
