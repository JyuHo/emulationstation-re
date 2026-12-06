#include "guis/GuiGamelistOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "Settings.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

GuiGamelistOptions::~GuiGamelistOptions()
{
	if (mSystem == nullptr)
		return;

	for (const auto& saveFunc : mSaveFuncs)
		saveFunc();

	bool saveSort = !fromPlaceholder || mSystem == CollectionSystemManager::get()->getCustomCollectionsBundle();

	// apply sort
	if (mListSort && saveSort && mListSort->getSelected() != mSystem->getSortId())
	{
		mSystem->setSortId(mListSort->getSelected());

		FolderData* root = mSystem->getRootFolder();
		// notify that the root folder was sorted
		getGamelist()->onFileChanged(root, FILE_SORTED);
	}

	Vector2f gridSizeOverride(0, 0);

	if (mGridSize != nullptr)
	{
		auto str = mGridSize->getSelected();

		size_t divider = str.find('x');
		if (divider != std::string::npos)
		{
			std::string first = str.substr(0, divider);
			std::string second = str.substr(divider + 1, std::string::npos);

			gridSizeOverride = Vector2f((float)Utils::String::toDouble(first), (float)Utils::String::toDouble(second));
		}
		else
			gridSizeOverride = mSystem->getGridSizeOverride();
	}
	else
		gridSizeOverride = mSystem->getGridSizeOverride();

	std::string viewMode = mViewMode->getSelected();

	if (mSystem->getSystemViewMode() != (viewMode == "automatic" ? "" : viewMode))
	{
		for (const auto& sm : Settings::getInstance()->getStringMap())
			if (Utils::String::startsWith(sm.first, "subset." + mSystem->getThemeFolder() + "."))
				Settings::getInstance()->setString(sm.first, "");
	}

	bool viewModeChanged = mSystem->setSystemViewMode(viewMode, gridSizeOverride);

	Settings::getInstance()->saveFile();

	if (mReloadAll)
	{
		mWindow->renderSplashScreen(_("Loading..."));
		ViewController::get()->reloadAll(mWindow);
		mWindow->closeSplashScreen();
	}
	else if (mFiltersChanged || viewModeChanged)
	{
		if (viewModeChanged)
		{
			mSystem->loadTheme();
			ViewController::get()->reloadSystemListViewTheme(mSystem);
		}

		if (!viewModeChanged && mSystem->isCollection() && mSystem != CollectionSystemManager::get()->getCustomCollectionsBundle())
			CollectionSystemManager::get()->reloadCollection(getCustomCollectionName());
		else
			ViewController::get()->reloadGameListView(mSystem);
	}
}
