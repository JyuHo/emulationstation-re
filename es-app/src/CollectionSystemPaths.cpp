#include "CollectionSystemManager.h"
#include "CollectionSystemInternal.h"

#include "Paths.h"
#include "es_rust_collection_systems.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

std::string getFilteredCollectionPath(const std::string& collectionName)
{
	std::string path;
	es_collection_filtered_path(view(Paths::getDataPath()), view(collectionName), &path, append);
	return path;
}

std::string getCustomCollectionConfigPath(const std::string& collectionName)
{
	std::string path;
	es_collection_custom_config_path(view(Paths::getDataPath()), view(collectionName), &path, append);
	return path;
}

std::string getCollectionsFolder()
{
	std::string path;
	es_collections_folder(view(Paths::getDataPath()), &path, append);
	return path;
}

bool CollectionSystemManager::isCustomCollection(const std::string& collectionName)
{
	auto data = mCustomCollectionSystemsData.find(collectionName);
	if (data == mCustomCollectionSystemsData.cend())
		return false;

	return data->second.decl.isCustom;
}
