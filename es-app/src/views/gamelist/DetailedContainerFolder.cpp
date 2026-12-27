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

GuiComponent* findGameMedia(GuiComponent* comp);

Vector3f DetailedContainer::getLaunchTarget(Vector2f* size)
{
	Vector3f target(Renderer::getScreenWidth() / 2.0f, Renderer::getScreenHeight() / 2.0f, 0);
	GuiComponent* media = nullptr;

	if (mVideo != nullptr && mVideo->isVisible())
		media = mVideo;
	else if (mImage != nullptr && mImage->isVisible() && mImage->hasImage())
		media = mImage;
	else if (mThumbnail != nullptr && mThumbnail->isVisible() && mThumbnail->hasImage())
		media = mThumbnail;

	if (media != nullptr)
	{
		auto center = VideoComponent::getShownMedia(media)->getCenter();
		target = Vector3f(center.x(), center.y(), 0);
	}
	else
	{
		// themes that hide the md_ elements show the game media through extras
		std::vector<GuiComponent*> extras = mThemeExtras;
		extras.insert(extras.end(), mParent->getThemeExtras().cbegin(), mParent->getThemeExtras().cend());

		for (auto extra : extras)
		{
			if ((media = findGameMedia(extra)) != nullptr)
			{
				auto center = VideoComponent::getShownMedia(media)->getCenter();
				for (auto parent = media->getParent(); parent != nullptr && parent != mParent; parent = parent->getParent())
					center += parent->getPosition().v2() - parent->getSize() * parent->getOrigin();

				target = Vector3f(center.x(), center.y(), 0);
				break;
			}
		}
	}

	if (size != nullptr && media != nullptr)
		*size = VideoComponent::getShownMedia(media)->getSize();

	return target;
}

#define GRIDPADDING Renderer::getScreenHeight() * 0.004f

void DetailedContainer::createFolderGrid(Vector2f targetSize, std::vector<std::string> thumbs)
{
	if (thumbs.size() == 0)
		return;

	auto gridSize = Vector2i(3, 2);
	mFolderView = new ComponentGrid(mWindow, gridSize);

	auto sz = Vector2f(targetSize.x() / (float)gridSize.x(), targetSize.y() / (float)gridSize.y());

	int idx = 0;
	for (int x = 0; x < gridSize.x(); x++)
	{
		for (int y = 0; y < gridSize.y(); y++)
		{
			if (idx >= (int)thumbs.size())
				break;

			auto image = std::make_shared<ImageComponent>(mWindow);
			image->setMaxSize(sz);
			image->setOrigin(0.5f, 0.5f);   // in the middle of its cell: wide and high pictures do not fill it
			image->setIsLinear(true);
			image->setImage(thumbs[idx]);
			image->setPadding(Vector4f(GRIDPADDING, GRIDPADDING, GRIDPADDING, GRIDPADDING));
			mFolderView->setEntry(image, Vector2i(x, y), false, false);
			idx++;
		}
	}

	mFolderView->setSize(targetSize);
}

void DetailedContainer::updateFolderViewAmbiantProperties()
{
	if (mFolderView != nullptr)
	{
		auto parent = mFolderView->getParent();
		if (parent != nullptr)
		{
			auto opacity = parent->getOpacity();

			for (int i = 0; i < (int)mFolderView->getChildCount(); i++)
				mFolderView->setOpacity(opacity);
		}
	}
}

void DetailedContainer::updateDetailsForFolder(FolderData* folder)
{
	auto games = folder->getChildrenListToDisplay();
	if (games.size() == 0)
		return;

	auto desc = folder->getMetadata(MetaDataId::Desc);
	if (desc.empty())
	{
		std::vector<std::string> gamesList;

		for (auto child : games)
		{
			gamesList.push_back("- " + child->getName());
			if (gamesList.size() == 6)
				break;
		}

		desc = "\n" + Utils::String::join(gamesList, "\n");

		int count = games.size();

		char trstring[2048];
		snprintf(trstring, 2048, ngettext("This folder contains %i game, including: %s", "This folder contains %i games, including: %s", count), count, desc.c_str());

		mDescription.setText(trstring);
	}

	FileData* firstGameWithImage = nullptr;

	std::vector<std::string> thumbs;
	for (auto child : games)
	{
		if (!child->getThumbnailPath().empty())
			thumbs.push_back(child->getThumbnailPath());

		if (firstGameWithImage == nullptr && !child->getImagePath().empty())
			firstGameWithImage = child;
	}

	if (firstGameWithImage != nullptr)
	{
		std::string imagePath = firstGameWithImage->getImagePath().empty() ? firstGameWithImage->getThumbnailPath() : firstGameWithImage->getImagePath();

		if (mVideo != nullptr && mVideo->showSnapshots())
		{
			mVideo->setImage(":/blank.png");
			mVideo->setVideo("");

			createFolderGrid(mVideo->getTargetSize(), thumbs);
			if (mFolderView)
				mVideo->addChild(mFolderView);
			else
			{
				std::string snapShot = imagePath;

				auto src = mVideo->getSnapshotSource();

				if (src == TITLESHOT && Utils::FileSystem::exists(firstGameWithImage->getMetadata(MetaDataId::TitleShot)))
					snapShot = firstGameWithImage->getMetadata(MetaDataId::TitleShot);
				else if (src == BOXART && Utils::FileSystem::exists(firstGameWithImage->getMetadata(MetaDataId::BoxArt)))
					snapShot = firstGameWithImage->getMetadata(MetaDataId::BoxArt);
				else if (src == MARQUEE && !firstGameWithImage->getMarqueePath().empty())
					snapShot = firstGameWithImage->getMarqueePath();
				else if ((src == THUMBNAIL || src == BOXART) && !firstGameWithImage->getThumbnailPath().empty())
					snapShot = firstGameWithImage->getThumbnailPath();
				else if ((src == IMAGE || src == TITLESHOT) && !firstGameWithImage->getImagePath().empty())
					snapShot = firstGameWithImage->getImagePath();
				else if (src == FANART && Utils::FileSystem::exists(firstGameWithImage->getMetadata(MetaDataId::FanArt)))
					snapShot = firstGameWithImage->getMetadata(MetaDataId::FanArt);
				else if (src == CARTRIDGE && Utils::FileSystem::exists(firstGameWithImage->getMetadata(MetaDataId::Cartridge)))
					snapShot = firstGameWithImage->getMetadata(MetaDataId::Cartridge);
				else if (src == MIX && Utils::FileSystem::exists(firstGameWithImage->getMetadata(MetaDataId::Mix)))
					snapShot = firstGameWithImage->getMetadata(MetaDataId::Mix);

				mVideo->setImage(snapShot);
			}
		}

		if (mThumbnail != nullptr)
		{
			if (mViewType == DetailedContainerType::VideoView && mImage != nullptr && !mImage->hasImage())
				mImage->setImage(firstGameWithImage->getImagePath(), false, mImage->getMaxSizeInfo());

			if (!mThumbnail->hasImage())
				mThumbnail->setImage(firstGameWithImage->getThumbnailPath(), false, mThumbnail->getMaxSizeInfo());
		}

		if (mImage != nullptr && !mImage->hasImage())
		{
			if (mVideo == nullptr || !mVideo->showSnapshots())
			{
				mImage->setImage(":/blank.png");

				createFolderGrid(mImage->getSize(), thumbs);
				if (mFolderView)
					mImage->addChild(mFolderView);
			}
			else
			{
				if (mViewType == DetailedContainerType::VideoView && mThumbnail == nullptr)
					mImage->setImage(firstGameWithImage->getThumbnailPath(), false, mImage->getMaxSizeInfo());
				else if (mViewType != DetailedContainerType::VideoView)
					mImage->setImage(imagePath, false, mImage->getMaxSizeInfo());
			}
		}
	}

	mReleaseDate.setValue(folder->getMetadata(MetaDataId::ReleaseDate));
	mDeveloper.setValue(folder->getMetadata(MetaDataId::Developer));
	mPublisher.setValue(folder->getMetadata(MetaDataId::Publisher));
	mGenre.setValue(folder->getGenre());
	mLastPlayed.setValue("");
	mPlayCount.setValue("");
	mGameTime.setValue("");
}
