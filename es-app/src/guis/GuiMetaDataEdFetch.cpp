#include "guis/GuiMetaDataEd.h"
#include "Window.h"

#include "guis/GuiGameScraper.h"

void GuiMetaDataEd::fetch()
{
	GuiGameScraper* scr = new GuiGameScraper(mWindow, mScraperParams, std::bind(&GuiMetaDataEd::fetchDone, this, std::placeholders::_1));
	mWindow->pushGui(scr);
}

void GuiMetaDataEd::fetchDone(const ScraperSearchResult& result)
{
	for (unsigned int i = 0; i < mEditors.size(); i++)
	{
		auto key = mEditors.at(i)->getTag();
		if (isStatistic(key))
			continue;

		// Don't override favorite & hidden values, as they are not statistics
		if (key == "favorite" || key == "hidden")
			continue;

		if (key == "rating" && result.mdl.getFloat(MetaDataId::Rating) < 0)
			continue;

		// No scraper knows all of these: the game keeps what it has
		const std::string value = result.mdl.get(key);
		const bool isOptional = mMetaData->getType(key) == MD_PATH || key == "sortname" || key == "lang" || key == "region";
		if (isOptional && value.empty())
			continue;

		mEditors.at(i)->setValue(value);
	}

	addScrapedGenres(result.mdl.get(MetaDataId::GenreIds));
	mScrappedPk2 = result.p2k;
}
