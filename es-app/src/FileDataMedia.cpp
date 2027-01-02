// The medias of a game: Rust finds them (es-utils/src/game_media_paths.rs).
#include "FileData.h"
#include "LibraryHost.h"
#include "MameNames.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

namespace
{
	std::string mediaOf(const FileData* game, EsGameMedia media)
	{
		std::string path;
		const EsLibraryHost host = libraryHost();
		es_game_media(&host, game->getNode(), media, &path, Utils::RustText::append);
		return path;
	}
}   // namespace

const std::string FileData::getThumbnailPath(bool fallbackWithImage)
{
	return mediaOf(this, fallbackWithImage ? ES_GAME_MEDIA_THUMBNAIL_OR_IMAGE : ES_GAME_MEDIA_THUMBNAIL);
}

const std::string FileData::getVideoPath()
{
	return mediaOf(this, ES_GAME_MEDIA_VIDEO);
}

const std::string FileData::getMarqueePath()
{
	return mediaOf(this, ES_GAME_MEDIA_MARQUEE);
}

const std::string FileData::getImagePath()
{
	return mediaOf(this, ES_GAME_MEDIA_IMAGE);
}

bool FileData::hasAnyMedia()
{
	const EsLibraryHost host = libraryHost();
	return es_game_has_medias(&host, getNode());
}

std::vector<std::string> FileData::getFileMedias()
{
	std::vector<std::string> files;
	const EsLibraryHost host = libraryHost();
	es_game_field_pictures(&host, getNode(), &files, Utils::RustText::addItem);
	return files;
}

bool FileData::isArcadeAsset()
{
	return mSystem && mSystem->isArcadeAsset(getPath());
}

bool FileData::isVerticalArcadeGame()
{
	if (mSystem && mSystem->hasPlatformId(PlatformIds::ARCADE))
		return MameNames::getInstance()->isVertical(Utils::FileSystem::getStem(getPath()));

	return false;
}
