#include "DetailedContainer.h"

#include "es_rust_ui_finish.h"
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

DetailedContainerHost::DetailedContainerHost(ISimpleGameListView* parent, GuiComponent* list, Window* window, DetailedContainer::DetailedContainerType viewType)
{
	mParent = parent;
	mList = list;
	mWindow = window;
	mViewType = viewType;

	mActiveFile = nullptr;
	mContainer = new DetailedContainer(parent, list, window, viewType);
}

DetailedContainerHost::~DetailedContainerHost()
{
	mWindow->unregisterPostedFunctions(this);

	delete mContainer;
	for (auto container : mContainers)
		delete container;
}

void DetailedContainerHost::onThemeChanged(const std::shared_ptr<ThemeData>& theme)
{
	mTheme = theme;

	mContainer->onThemeChanged(theme);
	for (auto container : mContainers)
		container->onThemeChanged(theme);
}

void DetailedContainerHost::update(int deltaTime)
{
	mContainer->updateFolderViewAmbiantProperties();

	int index = mContainers.size();
	for (auto it = mContainers.begin(); it != mContainers.end();)
	{
		DetailedContainer* dc = *it;

		dc->updateFolderViewAmbiantProperties();

		if (es_details_is_over(dc->anyComponentHasStoryBoardRunning(), index - 1))
		{
			it = mContainers.erase(it);

			for (auto cp : dc->getComponents())
			{
				cp->setVisible(false);
				cp->onHide();
			}

			mWindow->postToUiThread([dc]()
			    { delete dc; }, this);
			// break;
		}
		else
			++it;

		index--;
	}
}

Vector3f DetailedContainerHost::getLaunchTarget(Vector2f* size)
{
	return mContainer->getLaunchTarget(size);
}

void DetailedContainerHost::updateForList(size_t size, int cursorIndex, int lastCursor, int scrollingVelocity, bool isScrolling, FileData* selected)
{
	const EsDetailsFollow follow = es_details_follow(size, cursorIndex, lastCursor, scrollingVelocity, isScrolling);
	updateControls(follow.showsSelected ? selected : nullptr, follow.isClearing, follow.moveBy);
}

void DetailedContainerHost::updateControls(FileData* file, bool isClearing, int moveBy)
{
	const bool isSame = mActiveFile == file;
	mActiveFile = file;
	if (file != nullptr)
		file->setSelectedGame();

	switch (es_details_select(mContainer->anyComponentHasStoryBoard(), file != nullptr, moveBy, isSame))
	{
	case EsDetailsSelected::Update:
		mContainer->updateControls(file, isClearing, moveBy);
		break;
	case EsDetailsSelected::Keep:
		break;
	case EsDetailsSelected::Replace:
		replace(moveBy);
		break;
	}
}

void DetailedContainerHost::replace(int moveBy)
{
	mWindow->postToUiThread([this, moveBy]()
	    {
		auto oldContainer = mContainer;

		mContainers.push_back(mContainer);
		mContainer = new DetailedContainer(mParent, mList, mWindow, mViewType);

		if (mTheme != nullptr)
			mContainer->onThemeChanged(mTheme);

		mContainer->updateControls(mActiveFile, false, moveBy);
		oldContainer->updateControls(nullptr, false, moveBy, true);

		for (auto cp : mContainer->getComponents())
			cp->onShow(); }, this);
}

// Images showing path: forgotten, so that setting the same path again loads the file (an image
// component ignores the path it already has, even if the file did not exist then)
static void forgetImage(GuiComponent* comp, const std::string& canonicalPath)
{
	if (comp == nullptr)
		return;

	ImageComponent* image = dynamic_cast<ImageComponent*>(comp);
	if (image != nullptr && image->getImagePath() == canonicalPath)
		image->setImage("");

	VideoComponent* video = dynamic_cast<VideoComponent*>(comp);
	if (video != nullptr && !video->getImagePath().empty() && Utils::FileSystem::getCanonicalPath(video->getImagePath()) == canonicalPath)
		video->setImage("");

	for (unsigned int i = 0; i < (unsigned int)comp->getChildCount(); i++)
		forgetImage(comp->getChild(i), canonicalPath);
}

void DetailedContainerHost::refreshMedia(FileData* file, const std::string& changedFile)
{
	if (file == nullptr || mContainer == nullptr)
		return;

	if (!changedFile.empty())
	{
		std::string canonicalPath = Utils::FileSystem::getCanonicalPath(changedFile);
		for (auto comp : mContainer->getComponents())
			forgetImage(comp, canonicalPath);
	}

	// Set again in the same frame: nothing is drawn in between
	mContainer->updateControls(file, false, 0, false, true);
}

/*
snprintf(trstring, 1024, ngettext(
    "This collection contains %i game, including: %s",
    "This collection contains %i games, including: %s", games_counter), games_counter, games_list.c_str());
*/
