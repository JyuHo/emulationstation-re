// The games of a custom collection are written in its file, one path for each line. The old file stays whole
// until the new one is complete.
#include "CollectionSystemManager.h"

#include "FileData.h"
#include "Log.h"
#include "GamesFolder.h"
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

	std::string text;
	for (FileData* game : sys->getRootFolder()->getChildren())
		text += GamesFolder::lineOfGame(game->getKey()) + "\n";

	const std::string file = getCustomCollectionConfigPath(name);
	text = GamesFolder::keepLost(file, text);
	if (const int error = es_file_replace(Utils::RustText::view(file), Utils::RustText::view(text)))
		LOG(LogError) << "Unable to save " << file << ": " << std::strerror(error);
}
