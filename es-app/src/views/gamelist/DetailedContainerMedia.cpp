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

void DetailedContainer::updateMedia(FileData* file)
{
	std::string imagePath = file->getImagePath().empty() ? file->getThumbnailPath() : file->getImagePath();

	if (mVideo != nullptr)
	{
		if (!mVideo->setVideo(file->getVideoPath()))
			mVideo->setDefaultVideo();

		std::string snapShot = imagePath;

		auto src = mVideo->getSnapshotSource();

		if (src == TITLESHOT && Utils::FileSystem::exists(file->getMetadata(MetaDataId::TitleShot)))
			snapShot = file->getMetadata(MetaDataId::TitleShot);
		else if (src == BOXART && Utils::FileSystem::exists(file->getMetadata(MetaDataId::BoxArt)))
			snapShot = file->getMetadata(MetaDataId::BoxArt);
		else if (src == MARQUEE && !file->getMarqueePath().empty())
			snapShot = file->getMarqueePath();
		else if ((src == THUMBNAIL || src == BOXART) && !file->getThumbnailPath().empty())
			snapShot = file->getThumbnailPath();
		else if ((src == IMAGE || src == TITLESHOT) && !file->getImagePath().empty())
			snapShot = file->getImagePath();
		else if (src == FANART && Utils::FileSystem::exists(file->getMetadata(MetaDataId::FanArt)))
			snapShot = file->getMetadata(MetaDataId::FanArt);
		else if (src == CARTRIDGE && Utils::FileSystem::exists(file->getMetadata(MetaDataId::Cartridge)))
			snapShot = file->getMetadata(MetaDataId::Cartridge);
		else if (src == MIX && Utils::FileSystem::exists(file->getMetadata(MetaDataId::Mix)))
			snapShot = file->getMetadata(MetaDataId::Mix);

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
