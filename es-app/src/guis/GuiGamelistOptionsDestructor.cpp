#include "guis/GuiGamelistOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "Settings.h"
#include "es_rust_ui_more.h"
#include "es_rust_ui_theme_meta.h"
#include "utils/RustText.h"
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

	std::vector<EsText> settingViews;
	const auto settingNames = Settings::getInstance()->getTextNames();
	settingViews.reserve(settingNames.size());
	for (const auto& name : settingNames)
		settingViews.push_back(Utils::RustText::view(name));
	es_ui_gamelist_clear_subsets(Utils::RustText::view(mSystem->getSystemViewMode()), Utils::RustText::view(viewMode), Utils::RustText::view(mSystem->getThemeFolder()),
	    { settingViews.data(), settingViews.size() }, nullptr, [](void*, EsText name)
	    { Settings::getInstance()->setString(Utils::RustText::text(name), ""); });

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
