// Applies the media paths for the selected game: video, thumbnail, main
// image and every themed metadata image, falling back to the next available
// metadata id when a file is missing.
#include "DetailedContainer.h"

#include "animations/LambdaAnimation.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "LangParser.h"
#include "SaveStateRepository.h"
#include "SystemConf.h"
#include "Window.h"
#include "components/ComponentGrid.h"
#include "components/ImageComponent.h"
#include "components/VideoComponent.h"
#include "utils/FileSystemUtil.h"
#include <set>
#include "BindingManager.h"

#include "components/VideoVlcComponent.h"
#include "views/gamelist/GamePictures.h"

void DetailedContainer::updateMedia(FileData* file)
{
	if (mVideo != nullptr)
	{
		if (!mVideo->setVideo(file->getVideoPath()))
			mVideo->setDefaultVideo();

		const std::string snapShot = GamePictures::beforeVideo(file, mVideo->getSnapshotSource());
		mVideo->setImage(snapShot, false, mVideo->getMaxSizeInfo());
	}

	if (mThumbnail != nullptr)
		mThumbnail->setImage(file->getThumbnailPath(), false, mThumbnail->getMaxSizeInfo());

	if (mImage != nullptr)
		mImage->setImage(mainPicture(file), false, mImage->getMaxSizeInfo());

	for (const auto& picture : mPictures)
	{
		if (picture.component == nullptr)
			continue;

		const std::string path = picture.find(file);
		if (path.empty())
			picture.component->setImage("");
		else
			picture.component->setImage(path, false, picture.component->getMaxSizeInfo());
	}
}

std::string DetailedContainer::mainPicture(FileData* file) const
{
	const EsGameMainPicture kind = es_game_main_picture(mViewType == DetailedContainerType::VideoView, mThumbnail != nullptr);
	const std::string image = kind == EsGameMainPicture::Thumbnail ? "" : file->getImagePath();
	return image.empty() && kind != EsGameMainPicture::Image ? file->getThumbnailPath() : image;
}

std::vector<GamePicture> GamePicture::all()
{
	std::vector<GamePicture> pictures;
	GamePicture picture = {};
	while (es_game_picture(pictures.size(), &picture.kind))
		pictures.push_back(picture);
	return pictures;
}

std::string GamePicture::find(FileData* game) const
{
	for (size_t i = 0; i < kind.count; i++)
	{
		const auto id = static_cast<MetaDataId>(kind.ids[i]);
		const std::string path = id == MetaDataId::Marquee ? game->getMarqueePath() : game->getMetadata(id);
		if (Utils::FileSystem::exists(path))
			return path;
	}
	return "";
}
