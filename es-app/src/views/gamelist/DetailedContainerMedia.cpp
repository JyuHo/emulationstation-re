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
	std::string imagePath = file->getImagePath().empty() ? file->getThumbnailPath() : file->getImagePath();

	if (mVideo != nullptr)
	{
		if (!mVideo->setVideo(file->getVideoPath()))
			mVideo->setDefaultVideo();

		const std::string snapShot = GamePictures::beforeVideo(file, mVideo->getSnapshotSource());
		mVideo->setImage(snapShot, false, mVideo->getMaxSizeInfo());
	}

	if (mThumbnail != nullptr)
	{
		if (mViewType == DetailedContainerType::VideoView && mImage != nullptr)
			mImage->setImage(file->getImagePath(), false, mImage->getMaxSizeInfo());

		mThumbnail->setImage(file->getThumbnailPath(), false, mThumbnail->getMaxSizeInfo());
	}

	if (mImage != nullptr)
	{
		if (mViewType == DetailedContainerType::VideoView && mThumbnail == nullptr)
			mImage->setImage(file->getThumbnailPath(), false, mImage->getMaxSizeInfo());
		else if (mViewType != DetailedContainerType::VideoView)
			mImage->setImage(imagePath, false, mImage->getMaxSizeInfo());
	}

	for (auto& md : mdImages)
	{
		if (md.component != nullptr)
		{
			std::string image;

			for (auto& id : md.metaDataIds)
			{
				if (id == MetaDataId::Marquee)
				{
					if (Utils::FileSystem::exists(file->getMarqueePath()))
					{
						image = file->getMarqueePath();
						break;
					}

					continue;
				}

				std::string path = file->getMetadata(id);
				if (Utils::FileSystem::exists(path))
				{
					image = path;
					break;
				}
			}

			if (!image.empty())
				md.component->setImage(image, false, md.component->getMaxSizeInfo());
			else
				md.component->setImage("");
		}
	}
}
