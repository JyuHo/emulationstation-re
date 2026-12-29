// The folders of the theme and the files that the collections use.
#include "CollectionSystemInternal.h"
#include "CollectionSystemManager.h"
#include "FileData.h"
#include "Log.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "es_rust_collection_systems.h"
#include "utils/RustText.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <string>
#include <vector>

// the theme folders of the systems
std::vector<std::string> CollectionSystemManager::getSystemsFromConfig()
{
	std::vector<std::string> systems;
	es_system_themes(Utils::RustText::view(SystemData::getConfigPath()), &systems, Utils::RustText::addItem);
	return systems;
}

// gets all folders from the current theme path
void CollectionSystemManager::updateSystemsFromTheme()
{
	mSystemsFromTheme.clear();

	const auto themeSets = ThemeData::getThemeSets();
	if (themeSets.empty())
		return;

	auto set = themeSets.find(Settings::getInstance()->getString("ThemeSet"));
	if (set == themeSets.cend())
	{
		// currently selected theme set is missing, so just pick the first available set
		set = themeSets.cbegin();
		Settings::getInstance()->setString("ThemeSet", set->first);
	}

	es_collections_of_theme(Utils::RustText::view(set->second.path), Settings::UseFileCache(), &mSystemsFromTheme, Utils::RustText::addItem);
}

// returns the unused folders from current theme path
std::vector<std::string> CollectionSystemManager::getUnusedSystemsFromTheme()
{
	std::set<std::string> used;
	for (const auto& folders : { getSystemsFromConfig(), getCollectionThemeFolders(false), getCollectionThemeFolders(true), getUserCollectionThemeFolders() })
		used.insert(folders.cbegin(), folders.cend());

	std::vector<std::string> unused;
	std::ranges::copy_if(mSystemsFromTheme, std::back_inserter(unused), [&used](const std::string& name)
	    { return !used.contains(name); });
	return unused;
}

// returns which collection config files exist in the user folder
std::vector<std::string> CollectionSystemManager::getCollectionsFromConfigFolder()
{
	std::vector<std::string> names;
	es_collections_of_user(Utils::RustText::view(getCollectionsFolder()), Settings::UseFileCache(), &names, [](void* out, EsText file, EsText name) noexcept
	    {
		if (name.length > 0)
			static_cast<std::vector<std::string>*>(out)->push_back(Utils::RustText::text(name));
		else
			LOG(LogInfo) << "Found non-collection config file in collections folder: " << Utils::RustText::text(file); });
	return names;
}

// returns the theme folders for Automatic Collections (All, Favorites, Last Played) or generic Custom Collections folder
std::vector<std::string> CollectionSystemManager::getCollectionThemeFolders(bool custom)
{
	std::vector<std::string> systems;

	for (auto& item : mCollectionSystemDeclsIndex)
		if (item.second.isCustom == custom)
			systems.push_back(item.second.themeFolder);

	return systems;
}

// returns the theme folders in use for the user-defined Custom Collections
std::vector<std::string> CollectionSystemManager::getUserCollectionThemeFolders()
{
	std::vector<std::string> systems;
	systems.reserve(mCustomCollectionSystemsData.size());

	for (auto& item : mCustomCollectionSystemsData)
		systems.push_back(item.second.decl.themeFolder);

	return systems;
}

// returns whether a specific folder exists in the theme
bool CollectionSystemManager::themeFolderExists(const std::string& folder)
{
	return std::find(mSystemsFromTheme.cbegin(), mSystemsFromTheme.cend(), folder) != mSystemsFromTheme.cend();
}

bool CollectionSystemManager::includeFileInAutoCollections(FileData* file)
{
	// we exclude non-game files from collections (i.e. "kodi", entries from non-game systems)
	// if/when there are more in the future, maybe this can be a more complex method, with a proper list
	// but for now a simple string comparison is more performant
	if (file->getName() != "kodi" && file->getSystem()->isGameSystem() && !file->getSystem()->hasPlatformId(PlatformIds::PLATFORM_IGNORE))
		return true;

	return false;
}
