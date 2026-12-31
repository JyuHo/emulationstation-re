#include "guis/GuiGamelistOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "Settings.h"
#include "es_rust_ui_more.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

GuiGamelistOptions::~GuiGamelistOptions()
{
	if (mSystem == nullptr)
		return;

	const bool isBundle = mSystem == CollectionSystemManager::get()->getCustomCollectionsBundle();
	const bool saveSort = es_gamelist_save_sort(fromPlaceholder, isBundle);

	// apply sort
	if (mListSort && saveSort && mListSort->getSelected() != mSystem->getSortId())
	{
		mSystem->setSortId(mListSort->getSelected());

		FolderData* root = mSystem->getRootFolder();
		// notify that the root folder was sorted
		getGamelist()->onFileChanged(root, FILE_SORTED);
	}

	std::string viewMode = mViewMode->getSelected();

	if (es_gamelist_view_clears_subsets(Utils::RustText::view(mSystem->getSystemViewMode()), Utils::RustText::view(viewMode)))
	{
		std::string prefix;
		es_gamelist_subset_prefix(Utils::RustText::view(mSystem->getThemeFolder()), &prefix, Utils::RustText::append);
		for (const auto& name : Settings::getInstance()->getTextNames())
			if (Utils::String::startsWith(name, prefix))
				Settings::getInstance()->setString(name, "");
	}

	bool viewModeChanged = mSystem->setSystemViewMode(viewMode, mSystem->getGridSizeOverride());

	Settings::getInstance()->saveFile();

	const EsGamelistCloseEffects effects = es_gamelist_close_effects(viewModeChanged, mFiltersChanged, mSystem->isCollection(), isBundle);
	if (effects.reloadTheme)
	{
		mSystem->loadTheme();
		ViewController::get()->reloadSystemListViewTheme(mSystem);
	}

	if (effects.reloadCollection)
		CollectionSystemManager::get()->reloadCollection(getCustomCollectionName());
	else if (effects.reloadGameList)
		ViewController::get()->reloadGameListView(mSystem);
}
