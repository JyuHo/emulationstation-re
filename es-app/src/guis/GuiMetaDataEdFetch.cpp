#include "guis/GuiMetaDataEd.h"

#include "Window.h"
#include "es_rust.h"
#include "guis/GuiGameScraper.h"
#include "utils/RustText.h"

void GuiMetaDataEd::fetch()
{
	mWindow->pushGui(new GuiGameScraper(mWindow, mScraperParams, [this](const ScraperSearchResult& result)
	    { fetchDone(result); }));
}

void GuiMetaDataEd::fetchDone(const ScraperSearchResult& result)
{
	for (const Row& row : mRows)
	{
		const std::string found = result.mdl.get(row.id);
		if (es_metadata_takes(row.id, Utils::RustText::view(found)))
			row.show(found);
	}

	mScrappedPk2 = result.p2k;
}
