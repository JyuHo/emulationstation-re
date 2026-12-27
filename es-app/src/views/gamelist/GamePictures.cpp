// Finds the picture of a game that a view shows. The theme gives the source (box, fan art, marquee...)
// and Rust the pictures to try in its place, game_views.rs. The first one that the game has is used.
#include "views/gamelist/GamePictures.h"

#include "FileData.h"
#include "utils/FileSystemUtil.h"
#include "es_rust.h"

static std::string getPath(FileData* file, MetaDataId id, bool checksFile)
{
	// These ones are also looked for next to the game
	if (id == MetaDataId::Image)
		return file->getImagePath();
	if (id == MetaDataId::Thumbnail)
		return file->getThumbnailPath();
	if (id == MetaDataId::Marquee)
		return file->getMarqueePath();

	const std::string path = file->getMetadata(id);
	return checksFile && !Utils::FileSystem::exists(path) ? "" : path;
}

static std::string find(FileData* file, ImageSource source, bool isVideo)
{
	uint8_t ids[3];
	const size_t count = es_game_pictures(source, isVideo, ids);
	for (size_t i = 0; i < count; i++)
	{
		std::string path = getPath(file, static_cast<MetaDataId>(ids[i]), isVideo);
		if (!path.empty())
			return path;
	}
	return "";
}

std::string GamePictures::ofTile(FileData* file, ImageSource source)
{
	return find(file, source, false);
}

std::string GamePictures::beforeVideo(FileData* file, ImageSource source)
{
	return find(file, source, true);
}
