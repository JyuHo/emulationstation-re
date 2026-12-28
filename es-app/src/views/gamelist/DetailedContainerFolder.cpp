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
#include "utils/RustTexts.h"
#include "views/gamelist/GamePictures.h"

#include <algorithm>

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
	const auto games = folder->getChildrenListToDisplay();
	if (games.empty())
		return;

	if (folder->getMetadata(MetaDataId::Desc).empty())
		showFolderDescription(games);
	showFolderPictures(games);

	mReleaseDate.setValue(folder->getMetadata(MetaDataId::ReleaseDate));
	mDeveloper.setValue(folder->getMetadata(MetaDataId::Developer));
	mPublisher.setValue(folder->getMetadata(MetaDataId::Publisher));
	mGenre.setValue(folder->getGenre());
	mLastPlayed.setValue("");
	mPlayCount.setValue("");
	mGameTime.setValue("");
}

void DetailedContainer::showFolderDescription(const std::vector<FileData*>& games)
{
	std::vector<std::string> names;
	for (FileData* game : games)
		names.push_back(game->getName());
	const auto views = Utils::RustText::views(names);

	std::string list;
	es_folder_games({ views.data(), views.size() }, &list, Utils::RustText::append);

	const int count = games.size();
	char text[2048];
	snprintf(text, sizeof(text), ngettext("This folder contains %i game, including: %s", "This folder contains %i games, including: %s", count), count, list.c_str());
	mDescription.setText(text);
}

// The pictures of the first game that has one, where the folder has none. The main place shows several games
void DetailedContainer::showFolderPictures(const std::vector<FileData*>& games)
{
	const auto first = std::find_if(games.cbegin(), games.cend(), [](FileData* game)
	    { return !game->getImagePath().empty(); });
	if (first == games.cend())
		return;

	FileData* game = *first;
	std::vector<std::string> thumbs;
	for (FileData* child : games)
		if (!child->getThumbnailPath().empty())
			thumbs.push_back(child->getThumbnailPath());

	const bool usesVideo = mVideo != nullptr && mVideo->showSnapshots();
	if (usesVideo)
	{
		mVideo->setImage(":/blank.png");
		mVideo->setVideo("");

		createFolderGrid(mVideo->getTargetSize(), thumbs);
		if (mFolderView)
			mVideo->addChild(mFolderView);
		else
			mVideo->setImage(GamePictures::beforeVideo(game, mVideo->getSnapshotSource()));
	}

	if (mThumbnail != nullptr && !mThumbnail->hasImage())
		mThumbnail->setImage(game->getThumbnailPath(), false, mThumbnail->getMaxSizeInfo());

	if (mImage == nullptr || mImage->hasImage())
		return;

	const bool isBesideThumbnail = mViewType == DetailedContainerType::VideoView && mThumbnail != nullptr;
	if (usesVideo || isBesideThumbnail)
		mImage->setImage(mainPicture(game), false, mImage->getMaxSizeInfo());

	if (!usesVideo && !mImage->hasImage())
	{
		mImage->setImage(":/blank.png");
		createFolderGrid(mImage->getSize(), thumbs);
		if (mFolderView)
			mImage->addChild(mFolderView);
	}
}
