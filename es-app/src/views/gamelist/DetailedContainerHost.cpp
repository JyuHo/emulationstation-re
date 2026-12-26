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

		if (!dc->anyComponentHasStoryBoardRunning() || index > 4)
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

void DetailedContainerHost::updateControls(FileData* file, bool isClearing, int moveBy)
{
	if (!mContainer->anyComponentHasStoryBoard() || file == nullptr || isClearing || moveBy == 0)
	{
		if (file != nullptr && !isClearing)
			file->setSelectedGame();

		mActiveFile = file;
		mContainer->updateControls(file, isClearing, moveBy);
		return;
	}

	if (mActiveFile == file)
		return;

	if (file == nullptr || isClearing)
	{
		mContainer->updateControls(nullptr, isClearing, moveBy, true);
		return;
	}

	mActiveFile = file;
	mActiveFile->setSelectedGame();
	bool clear = isClearing;
	int by = moveBy;

	mWindow->postToUiThread([this, clear, by]()
	    { 		
		auto oldContainer = mContainer;

		mContainers.push_back(mContainer);
		mContainer = new DetailedContainer(mParent, mList, mWindow, mViewType);
	
		if (mTheme != nullptr)
			mContainer->onThemeChanged(mTheme);

		mContainer->updateControls(mActiveFile, clear, by);
		oldContainer->updateControls(nullptr, clear, by, true);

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
