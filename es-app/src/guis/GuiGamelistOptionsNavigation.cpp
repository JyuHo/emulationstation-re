#include "guis/GuiGamelistOptions.h"

#include "LocaleES.h"
#include "Settings.h"
#include "ThemeData.h"
#include "views/gamelist/ISimpleGameListView.h"

void GuiGamelistOptions::setupNavigation(bool isInRelevancyMode)
{
	if (isInRelevancyMode)
		return;

	mMenu.addGroup(_("NAVIGATION"));

	// Text and index filters share the same section; the second entry only gets
	// a description when the index reports active filters.
	if (!Settings::getInstance()->getBool("ForceDisableFilters"))
	{
		addTextFilterToMenu();

		std::string filterInfo;

		auto idx = mSystem->getIndex(false);
		if (idx != nullptr && idx->isFiltered())
			filterInfo = idx->getDisplayLabel(false);

		if (!filterInfo.empty())
			mMenu.addWithDescription(_("OTHER FILTERS"), filterInfo, nullptr, std::bind(&GuiGamelistOptions::openGamelistFilter, this));
		else
			mMenu.addEntry(_("OTHER FILTERS"), true, std::bind(&GuiGamelistOptions::openGamelistFilter, this));
	}

	ISimpleGameListView* simpleView = dynamic_cast<ISimpleGameListView*>(getGamelist());
	if (simpleView != nullptr)
	{
		mMenu.addEntry(_("SELECT RANDOM GAME"), false, [this, simpleView]
		    {
			simpleView->moveToRandomGame();
			delete this; });
	}

	addJumpToLetterRow();
	addSortRow();
}
