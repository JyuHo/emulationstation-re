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

	bool saveSort = !fromPlaceholder || mSystem == CollectionSystemManager::get()->getCustomCollectionsBundle();

	// apply sort
	if (mListSort && saveSort && mListSort->getSelected() != mSystem->getSortId())
	{
		mSystem->setSortId(mListSort->getSelected());

		FolderData* root = mSystem->getRootFolder();
		// notify that the root folder was sorted
		getGamelist()->onFileChanged(root, FILE_SORTED);
	}

	std::string viewMode = mViewMode->getSelected();

	if (mSystem->getSystemViewMode() != (viewMode == "automatic" ? "" : viewMode))
	{
		for (const auto& sm : Settings::getInstance()->getStringMap())
			if (Utils::String::startsWith(sm.first, "subset." + mSystem->getThemeFolder() + "."))
				Settings::getInstance()->setString(sm.first, "");
	}

	bool viewModeChanged = mSystem->setSystemViewMode(viewMode, mSystem->getGridSizeOverride());

	Settings::getInstance()->saveFile();

	if (mFiltersChanged || viewModeChanged)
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
