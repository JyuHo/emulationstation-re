#include "guis/GuiGamelistOptions.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "views/gamelist/IGameListView.h"

// The list exists even when its row is not shown: the style is read again when the page closes
void GuiGamelistOptions::setupViewStyles()
{
	// GameList view style
	mViewMode = std::make_shared<OptionListComponent<std::string>>(mWindow, _("GAMELIST VIEW STYLE"), false);
	std::vector<std::pair<std::string, std::string>> styles;
	styles.push_back(std::pair<std::string, std::string>("automatic", _("automatic")));

	auto mViews = mSystem->getTheme()->getViewsOfTheme();

	for (auto it = mViews.cbegin(); it != mViews.cend(); ++it)
	{
		if (it->first == "basic" || it->first == "detailed" || it->first == "grid")
			styles.push_back(std::pair<std::string, std::string>(it->first, _(it->first.c_str())));
		else
			styles.push_back(*it);
	}

	std::string viewMode = mSystem->getSystemViewMode();

	bool found = false;
	for (auto it = styles.cbegin(); it != styles.cend(); it++)
	{
		bool sel = (viewMode.empty() && it->first == "automatic") || viewMode == it->first;
		if (sel)
			found = true;

		mViewMode->add(it->second, it->first, sel);
	}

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
