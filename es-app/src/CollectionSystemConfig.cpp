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
#include "utils/RustTexts.h"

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
	std::vector<std::string> used;
	for (const auto& folders : { getSystemsFromConfig(), getCollectionThemeFolders(false), getCollectionThemeFolders(true), getUserCollectionThemeFolders() })
		used.insert(used.cend(), folders.cbegin(), folders.cend());

	std::vector<std::string> unused;
	const std::vector<EsText> themeViews = Utils::RustText::views(mSystemsFromTheme);
	const std::vector<EsText> usedViews = Utils::RustText::views(used);
	es_collection_unused_theme_folders({ themeViews.data(), themeViews.size() }, { usedViews.data(), usedViews.size() }, &unused, Utils::RustText::addItem);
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
	std::vector<EsCollectionThemeDecl> decls;
	decls.reserve(mCollectionSystemDeclsIndex.size());
	for (auto& item : mCollectionSystemDeclsIndex)
		decls.push_back({ item.second.isCustom, Utils::RustText::view(item.second.themeFolder) });

	std::vector<std::string> systems;
	es_collection_theme_folders(decls.data(), decls.size(), custom ? 1 : 0, &systems, Utils::RustText::addItem);
	return systems;
}

// returns the theme folders in use for the user-defined Custom Collections
std::vector<std::string> CollectionSystemManager::getUserCollectionThemeFolders()
{
	std::vector<EsCollectionThemeDecl> decls;
	decls.reserve(mCustomCollectionSystemsData.size());
	for (auto& item : mCustomCollectionSystemsData)
		decls.push_back({ item.second.decl.isCustom, Utils::RustText::view(item.second.decl.themeFolder) });

	std::vector<std::string> systems;
	es_collection_theme_folders(decls.data(), decls.size(), -1, &systems, Utils::RustText::addItem);
	return systems;
}

// returns whether a specific folder exists in the theme
bool CollectionSystemManager::themeFolderExists(const std::string& folder)
{
	const std::vector<EsText> folders = Utils::RustText::views(mSystemsFromTheme);
	return es_collection_theme_folder_exists({ folders.data(), folders.size() }, Utils::RustText::view(folder));
}

bool CollectionSystemManager::includeFileInAutoCollections(FileData* file)
{
	return es_collection_in_auto_collections(Utils::RustText::view(file->getName()), file->getSystem()->isGameSystem(),
	    file->getSystem()->hasPlatformId(PlatformIds::PLATFORM_IGNORE));
}
