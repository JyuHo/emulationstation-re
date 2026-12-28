// Media paths for a game.
//
// Resolves images, thumbnails, marquees and videos from the metadata and the
// local media folders, with the legacy naming conventions kept as fallbacks.
#include "FileData.h"
#include "GameVersions.h"
#include "MameNames.h"
#include "Settings.h"
#include "SystemData.h"
#include "es_rust_game_medias.h"
#include "resources/ResourceManager.h"
#include "resources/TextureData.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

namespace
{
	std::vector<EsText> views(const std::vector<std::string>& paths)
	{
		std::vector<EsText> texts;
		texts.reserve(paths.size());
		for (const auto& path : paths)
			texts.push_back(Utils::RustText::view(path));
		return texts;
	}

	// What the image viewer shows for this file
	std::string viewedFile(const std::string& path, bool isThumbnail)
	{
		static const char* const PICTURES[] = { "", ":/pdf.jpg", ":/mp3.jpg" };
		const EsViewed viewed = es_game_viewed(Utils::RustText::view(path), TextureData::PdfHandler != nullptr);
		if (viewed == ES_VIEWED_ITSELF || (viewed == ES_VIEWED_SONG && isThumbnail) || !ResourceManager::getInstance()->fileExists(PICTURES[viewed]))
			return path;
		return PICTURES[viewed];
	}
}   // namespace

// The file beside the games that goes with this one: "image", "thumb", "marquee", "video", or nothing
std::string FileData::findLocalArt(const std::string& type)
{
	std::string path;
	if (Settings::getInstance()->getBool("LocalArt"))
	{
		const std::string name = getDisplayName();
		es_game_media_beside(Utils::RustText::view(getSystemEnvData()->mStartPath), Utils::RustText::view(name), Utils::RustText::view(type),
		    Settings::UseFileCache(), &path, Utils::RustText::append);
	}
	return path;
}

// Thumbnail path, falling back to the main image when requested.
const std::string FileData::getThumbnailPath(bool fallbackWithImage)
{
	std::string thumbnail = getMetadata(MetaDataId::Thumbnail);

	// no thumbnail, try image
	if (thumbnail.empty())
	{
		thumbnail = findLocalArt("thumb");
		if (!thumbnail.empty())
			setMetadata(MetaDataId::Thumbnail, thumbnail);

		// no image, try to use local image
		if (fallbackWithImage)
		{
			if (thumbnail.empty())
				thumbnail = getMetadata(MetaDataId::Image);

			if (thumbnail.empty())
				thumbnail = findLocalArt("image");

			if (thumbnail.empty())
				thumbnail = findLocalArt();
		}

		if (thumbnail.empty() && getType() == GAME && getSourceFileData()->getSystem()->hasPlatformId(PlatformIds::IMAGEVIEWER))
			thumbnail = viewedFile(getPath(), true);
	}

	if (thumbnail.empty() && getMediaParentGame() != nullptr)
		return getMediaParentGame()->getThumbnailPath(fallbackWithImage);

	return thumbnail;
}

bool FileData::hasAnyMedia()
{
	if (Utils::FileSystem::exists(getImagePath()) || Utils::FileSystem::exists(getThumbnailPath(false)) || Utils::FileSystem::exists(getVideoPath()))
		return true;

	std::vector<std::string> others;
	for (const auto& mdd : mMetadata.getMDD())
	{
		if (mdd.type != MetaDataType::MD_PATH || GameVersions::isGameLink(mdd.id) || mdd.id == MetaDataId::Image || mdd.id == MetaDataId::Thumbnail)
			continue;

		std::string path = mMetadata.get(mdd.key);
		if (path.empty())
			continue;

		if (mdd.id != MetaDataId::Manual && mdd.id != MetaDataId::Magazine)
			others.push_back(std::move(path));
		else if (Utils::FileSystem::exists(path))
			return true;
	}

	const std::vector<EsText> paths = views(others);
	return es_game_has_other_media({ paths.data(), paths.size() }, Settings::UseFileCache());
}

std::vector<std::string> FileData::getFileMedias()
{
	std::vector<std::string> files;
	for (const auto& mdd : mMetadata.getMDD())
		if (mdd.type == MetaDataType::MD_PATH && mdd.id != MetaDataId::Video && mdd.id != MetaDataId::Manual && mdd.id != MetaDataId::Magazine)
			files.push_back(mMetadata.get(mdd.key));

	std::vector<std::string> pictures;
	const std::vector<EsText> paths = views(files);
	es_game_media_pictures({ paths.data(), paths.size() }, Settings::UseFileCache(), &pictures, Utils::RustText::addItem);
	return pictures;
}

// Preview video path from the metadata or the local media folders.
const std::string FileData::getVideoPath()
{
	std::string video = getMetadata(MetaDataId::Video);

	// no video, try to use local video
	if (video.empty())
	{
		video = findLocalArt("video");
		if (!video.empty())
			setMetadata(MetaDataId::Video, video);
	}

	if (video.empty() && getSourceFileData()->getSystem()->hasPlatformId(PlatformIds::IMAGEVIEWER))
	{
		if (getType() == FOLDER && ((FolderData*)this)->getChildCount())
			return ((FolderData*)this)->getChildren()[0]->getVideoPath();
		else if (getType() == GAME)
		{
			if (Utils::FileSystem::isVideo(getPath()))
				return getPath();

			if (Utils::FileSystem::isAudio(getPath()))
				return getPath();
		}
	}

	if (video.empty() && getMediaParentGame() != nullptr)
		return getMediaParentGame()->getVideoPath();

	return video;
}

// Marquee/wheel image path.
const std::string FileData::getMarqueePath()
{
	std::string marquee = getMetadata(MetaDataId::Marquee);

	// no marquee, try to use local marquee
	if (marquee.empty())
	{
		marquee = findLocalArt("marquee");
		if (!marquee.empty())
			setMetadata(MetaDataId::Marquee, marquee);
	}

	if (marquee.empty() && getMediaParentGame() != nullptr)
		return getMediaParentGame()->getMarqueePath();

	return marquee;
}

const std::string FileData::getImagePath()
{
	std::string image = getMetadata(MetaDataId::Image);

	// no image, try to use local image
	if (image.empty())
	{
		if (es_game_is_own_picture(Utils::RustText::view(getPath()), getSystemName() == "pico8"))
			return getPath();

		image = findLocalArt("image");

		if (image.empty())
			image = findLocalArt();

		if (!image.empty())
			setMetadata(MetaDataId::Image, image);

		if (image.empty() && getSourceFileData()->getSystem()->hasPlatformId(PlatformIds::IMAGEVIEWER))
		{
			if (getType() == FOLDER && ((FolderData*)this)->getChildCount())
				return ((FolderData*)this)->getChildren()[0]->getImagePath();
			if (getType() == GAME)
				image = viewedFile(getPath(), false);
		}
	}

	if (image.empty() && getMediaParentGame() != nullptr)
		return getMediaParentGame()->getImagePath();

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
