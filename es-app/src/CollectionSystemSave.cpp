// The games of a custom collection are written in its file, one path for each line. The old file stays whole
// until the new one is complete.
#include "CollectionSystemManager.h"

#include "FileData.h"
#include "Log.h"
#include "Paths.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <cstring>
#include <string>

void CollectionSystemManager::saveCustomCollection(SystemData* sys)
{
	const std::string& name = sys->getName();
	const auto collection = mCustomCollectionSystemsData.find(name);
	if (collection == mCustomCollectionSystemsData.cend())
	{
		LOG(LogError) << "Couldn't find collection to save! " << name;
		return;
	}

	if (!collection->second.needsSave)
		return;

	// The paths are relative to home: the collection can be used on another computer
	std::string text;
	for (FileData* game : sys->getRootFolder()->getChildren())
		text += Utils::FileSystem::createRelativePath(game->getKey(), Paths::getRootPath(), true) + "\n";

	const std::string file = getCustomCollectionConfigPath(name);
	if (const int error = es_file_replace(Utils::RustText::view(file), Utils::RustText::view(text)))
		LOG(LogError) << "Unable to save " << file << ": " << std::strerror(error);
}
