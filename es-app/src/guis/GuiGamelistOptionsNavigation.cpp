#include "guis/GuiGamelistOptions.h"

#include "LocaleES.h"
#include "views/gamelist/ISimpleGameListView.h"

// The entry says which filters are in use
void GuiGamelistOptions::addFilters()
{
	std::string filterInfo;

	auto idx = mSystem->getIndex(false);
	if (idx != nullptr && idx->isFiltered())
		filterInfo = idx->getDisplayLabel(false);

	if (!filterInfo.empty())
		mMenu.addWithDescription(_("OTHER FILTERS"), filterInfo, nullptr, std::bind(&GuiGamelistOptions::openGamelistFilter, this));
	else
		mMenu.addEntry(_("OTHER FILTERS"), true, std::bind(&GuiGamelistOptions::openGamelistFilter, this));
}

void GuiGamelistOptions::selectRandomGame()
{
	if (auto view = dynamic_cast<ISimpleGameListView*>(getGamelist()))
		view->moveToRandomGame();
	delete this;
}
