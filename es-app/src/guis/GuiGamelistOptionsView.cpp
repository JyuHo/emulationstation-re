#include "guis/GuiGamelistOptions.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "es_rust_ui_more.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "views/gamelist/IGameListView.h"

#include <vector>

// The list exists even when its row is not shown: the style is read again when the page closes
void GuiGamelistOptions::setupViewStyles()
{
	// GameList view style
	mViewMode = std::make_shared<OptionListComponent<std::string>>(mWindow, _("GAMELIST VIEW STYLE"), false);

	const auto mViews = mSystem->getTheme()->getViewsOfTheme();
	std::vector<EsGameListViewText> views;
	views.reserve(mViews.size());
	for (const auto& [name, label] : mViews)
		views.push_back({ Utils::RustText::view(name), Utils::RustText::view(label) });

	const std::string viewMode = mSystem->getSystemViewMode();
	const bool found = es_game_list_styles(views.data(), views.size(), Utils::RustText::view(viewMode), mViewMode.get(),
	    [](void* out, const EsGameListStyle* style)
	    { static_cast<OptionListComponent<std::string>*>(out)->add(settingsRowText(style->label), Utils::RustText::text(style->value), style->isChosen); });

	if (!found)
		mViewMode->selectFirstItem();
}

// The system whose emulators have the options: the one of the game in a collection or in a group
SystemData* GuiGamelistOptions::getOptionsSystem()
{
	if (mSystem->isGameSystem() && !mSystem->isGroupSystem())
		return mSystem;
	return mCursor->getSourceFileData()->getSystem();
}
