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

		// Don't override medias when scrap result has nothing
		if ((key == "image" || key == "thumbnail" || key == "marquee" || key == "fanart" || key == "titleshot" || key == "manual" || key == "map" || key == "video" || key == "magazine") && result.mdl.get(key).empty())
			continue;

		mEditors.at(i)->setValue(result.mdl.get(key));
	}

	mScrappedPk2 = result.p2k;
}
