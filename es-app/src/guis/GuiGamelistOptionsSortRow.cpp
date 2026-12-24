#include "guis/GuiGamelistOptions.h"

#include "FileSorts.h"
#include "LocaleES.h"

void GuiGamelistOptions::addSortRow()
{
	unsigned int currentSortId = mSystem->getSortId();
	if (currentSortId >= FileSorts::getSortTypes().size())
		currentSortId = 0;

	mListSort = std::make_shared<SortList>(mWindow, _("SORT GAMES BY"), false);
	for (unsigned int i = 0; i < FileSorts::getSortTypes().size(); i++)
	{
		const FileSorts::SortType& sort = FileSorts::getSortTypes().at(i);
		mListSort->add(sort.icon + sort.description, sort.id, sort.id == (int)currentSortId);   // TODO - actually make the sort type persistent
	}

	mMenu.addWithLabel(_("SORT GAMES BY"), mListSort);
}
