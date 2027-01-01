// Media paths for a game.
//
// Resolves images, thumbnails, marquees and videos from the metadata and the
// local media folders, with the legacy naming conventions kept as fallbacks.
#include "FileData.h"
#include "MameNames.h"
#include "SystemData.h"
#include "es_rust_game_media_paths.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using Utils::RustText::view;

const EsGameMediaPathsHost& gameMediaPathsHost();

std::string FileData::findLocalArt(const std::string& type)
{
	std::string path;
	es_game_local_art(&gameMediaPathsHost(), this, view(type), &path, Utils::RustText::append);
	return path;
}

// Thumbnail path, falling back to the main image when requested.
const std::string FileData::getThumbnailPath(bool fallbackWithImage)
{
	std::string thumbnail;
	es_game_thumbnail_path(&gameMediaPathsHost(), this, fallbackWithImage, &thumbnail, Utils::RustText::append);
	return thumbnail;
}

bool FileData::hasAnyMedia()
{
	return es_game_has_any_media(&gameMediaPathsHost(), this);
}

std::vector<std::string> FileData::getFileMedias()
{
	std::vector<std::string> files;
	es_game_file_medias(&gameMediaPathsHost(), this, &files, Utils::RustText::addItem);
	return files;
}

// Preview video path from the metadata or the local media folders.
const std::string FileData::getVideoPath()
{
	std::string video;
	es_game_video_path(&gameMediaPathsHost(), this, &video, Utils::RustText::append);
	return video;
}

// Marquee/wheel image path.
const std::string FileData::getMarqueePath()
{
	std::string marquee;
	es_game_marquee_path(&gameMediaPathsHost(), this, &marquee, Utils::RustText::append);
	return marquee;
}

const std::string FileData::getImagePath()
{
	std::string image;
	es_game_image_path(&gameMediaPathsHost(), this, &image, Utils::RustText::append);
	return image;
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
