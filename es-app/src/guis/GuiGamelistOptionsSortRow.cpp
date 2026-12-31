#include "guis/GuiGamelistOptions.h"

#include "FileSorts.h"
#include "LocaleES.h"
#include "es_rust_ui_more.h"

void GuiGamelistOptions::addSortRow()
{
	const unsigned int currentSortId = es_gamelist_sort_id(mSystem->getSortId(), FileSorts::getSortTypes().size());

	mListSort = std::make_shared<SortList>(mWindow, _("SORT GAMES BY"), false);
	for (unsigned int i = 0; i < FileSorts::getSortTypes().size(); i++)
	{
		const FileSorts::SortType& sort = FileSorts::getSortTypes().at(i);
		mListSort->add(sort.icon + sort.description, sort.id, sort.id == (int)currentSortId);   // TODO - actually make the sort type persistent
	}

	mMenu.addWithLabel(_("SORT GAMES BY"), mListSort);
}
