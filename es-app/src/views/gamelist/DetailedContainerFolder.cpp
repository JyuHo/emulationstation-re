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
#include "es_rust_ui_views.h"
#include "views/gamelist/DetailedContainerHosts.h"

#include <algorithm>

GuiComponent* findGameMedia(GuiComponent* comp);

Vector3f DetailedContainer::getLaunchTarget(Vector2f* size)
{
	Vector3f target(Renderer::getScreenWidth() / 2.0f, Renderer::getScreenHeight() / 2.0f, 0);
	GuiComponent* media = nullptr;

	const EsLaunchMedia shown = DetailedContainerHosts::launchMedia(mVideo, mImage, mThumbnail);
	if (shown == EsLaunchMedia::Video)
		media = mVideo;
	else if (shown == EsLaunchMedia::Image)
		media = mImage;
	else if (shown == EsLaunchMedia::Thumbnail)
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

	int32_t cells[6][2];
	const size_t count = es_folder_grid_cells(thumbs.size(), cells);
	if (count == 0)
		return;

	auto gridSize = Vector2i(3, 2);
	mFolderView = new ComponentGrid(mWindow, gridSize);

	const float target[2] = { targetSize.x(), targetSize.y() };
	float cell[2];
	es_folder_grid_cell_size(target, cell);
	const auto sz = Vector2f(cell[0], cell[1]);

	for (size_t idx = 0; idx < count; idx++)
	{
		auto image = std::make_shared<ImageComponent>(mWindow);
		image->setMaxSize(sz);
		image->setOrigin(0.5f, 0.5f);   // in the middle of its cell: wide and high pictures do not fill it
		image->setIsLinear(true);
		image->setImage(thumbs[idx]);
		image->setPadding(Vector4f(GRIDPADDING, GRIDPADDING, GRIDPADDING, GRIDPADDING));
		mFolderView->setEntry(image, Vector2i(cells[idx][0], cells[idx][1]), false, false);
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
				mFolderView->getChild(i)->setOpacity(opacity);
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

	const EsFolderPicturePlan plan = DetailedContainerHosts::folderPictures(mVideo != nullptr,
	    mVideo != nullptr && mVideo->showSnapshots(), !thumbs.empty(), mViewType == DetailedContainerType::VideoView,
	    mThumbnail != nullptr, mThumbnail != nullptr && mThumbnail->hasImage());
	if (plan.usesVideo)
	{
		mVideo->setImage(":/blank.png");
		mVideo->setVideo("");

		if (plan.videoGrid)
		{
			createFolderGrid(mVideo->getTargetSize(), thumbs);
			mVideo->addChild(mFolderView);
		}
		else if (plan.videoBeforePicture)
			mVideo->setImage(GamePictures::beforeVideo(game, mVideo->getSnapshotSource()));
	}

	if (plan.setThumbnail)
		mThumbnail->setImage(game->getThumbnailPath(), false, mThumbnail->getMaxSizeInfo());

	if (mImage == nullptr || mImage->hasImage())
		return;

	if (plan.setImageMain)
		mImage->setImage(mainPicture(game), false, mImage->getMaxSizeInfo());

	if (!plan.usesVideo && !mImage->hasImage())
	{
		mImage->setImage(":/blank.png");
		createFolderGrid(mImage->getSize(), thumbs);
		if (mFolderView)
			mImage->addChild(mFolderView);
	}
}
