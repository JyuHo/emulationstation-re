// Results of a scraper search: the component builds one group per engine, with an icon per media
// the result carries, and keeps the information pane in sync with the selected row. An empty
// result shows the skip row, or the configuration warning when the configured scraper disappeared.
#include "components/ScraperSearchComponent.h"

#include "components/ComponentList.h"
#include "components/DateTimeEditComponent.h"
#include "components/ImageComponent.h"
#include "components/RatingComponent.h"
#include "components/TextComponent.h"
#include "components/WebImageComponent.h"
#include "guis/GuiMsgBox.h"
#include "Log.h"
#include "LocaleES.h"
#include "Window.h"
#include "Settings.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <string>
#include <vector>

void ScraperSearchComponent::onSearchDone(bool isReallyFinished)
{
	mResultList->clear();
	mResultList->setReadOnly(!isReallyFinished);

	const auto& theme = ThemeData::getMenuTheme();
	auto font = theme->Text.font;
	unsigned int color = theme->Text.color;

	bool hasResults = false;

	for (auto engine : mScrapEngines)
		hasResults |= (engine->results.size() > 0);

	if (isReallyFinished && !hasResults)
	{
		// Check if the scraper used is still valid
		if (!Scraper::isValidConfiguredScraper())
		{
			mWindow->pushGui(new GuiMsgBox(mWindow, Utils::String::toUpper("Configured scraper is no longer available.\nPlease change the scraping source in the settings."),
			    "FINISH", mSkipCallback));
		}
		else
		{
			ComponentListRow row;
			row.addElement(std::make_shared<TextComponent>(mWindow, _("NO GAMES FOUND - SKIP"), font, color), true);

			if (mSkipCallback)
				row.makeAcceptInputHandler(mSkipCallback);

			mResultList->addRow(row);
			mGrid.resetCursor();
		}
	}
	else
	{
		int i = 0;
		for (const auto& scraperName : Scraper::getScraperList())
		{
			auto pEngine = std::find_if(mScrapEngines.cbegin(), mScrapEngines.cend(), [scraperName](ScraperSearch* ss)
			    { return ss->name == scraperName; });
			if (pEngine == mScrapEngines.cend())
				continue;

			auto engine = *pEngine;
			if (engine->results.empty())
				continue;

			if (mScrapEngines.size() > 0)
				mResultList->addGroup(Utils::String::toUpper(engine->name));

			ComponentListRow row;
			for (auto result : engine->results)
			{
				std::string icons;

				if (result.urls.find(MetaDataId::Image) != result.urls.cend())
					icons = _U(" \uF03E");

				if (result.urls.find(MetaDataId::Video) != result.urls.cend())
					icons += _U(" \uF03D");

				if (result.urls.find(MetaDataId::Marquee) != result.urls.cend())
					icons += _U(" \uF031");   // 09

				if (result.urls.find(MetaDataId::Manual) != result.urls.cend())
					icons += _U(" \uF02D");

				if (result.urls.find(MetaDataId::Map) != result.urls.cend())
					icons += _U(" \uF0AC");

				if (result.urls.find(MetaDataId::Bezel) != result.urls.cend())
					icons += _U(" \uF07E");

				row.elements.clear();
				row.addElement(std::make_shared<TextComponent>(mWindow, result.mdl.get(MetaDataId::Name) + " " + icons, font, color), true);
				row.makeAcceptInputHandler([this, result]
				    { returnResult(result); });

				mResultList->addRow(row, false, true, std::to_string(i));

				i++;
			}
		}

		mGrid.resetCursor();
	}

	if (isReallyFinished)
	{
		mBlockAccept = false;
		updateInfoPane();

		if (mSearchDoneCallback)
			mSearchDoneCallback();
	}
}

void ScraperSearchComponent::onSearchError(const std::string& error)
{
	LOG(LogInfo) << "ScraperSearchComponent search error: " << error;

	mWindow->pushGui(new GuiMsgBox(mWindow, _("AN ERROR OCCURRED") + ":\n" + Utils::String::toUpper(error),
	    _("RETRY"), std::bind(&ScraperSearchComponent::search, this, mInitialSearch),
	    _("SKIP"), mSkipCallback,
	    _("CANCEL"), mCancelCallback, ICON_ERROR));
}

int ScraperSearchComponent::getSelectedIndex()
{
	if (!std::any_of(mScrapEngines.cbegin(), mScrapEngines.cend(), [](ScraperSearch* x)
	        { return x->results.size() > 0; }))
		return -1;

	if (mGrid.getSelectedComponent() != mResultList)
		return -1;

	return Utils::String::toInteger(mResultList->getSelectedUserData());
}

void ScraperSearchComponent::updateInfoPane()
{
	if (mResultList && mResultList->getCursorIndex() == mInfoPaneCursor)
		return;

	mInfoPaneCursor = mResultList->getCursorIndex();

	int i = getSelectedIndex();

	std::vector<std::pair<std::string, ScraperSearchResult>> allResults;

	for (auto engine : mScrapEngines)
		for (const auto& result : engine->results)
			allResults.push_back(std::pair<std::string, ScraperSearchResult>(engine->name, result));

	if (i != -1 && (int)allResults.size() > i)
	{
		ScraperSearchResult& res = allResults.at(i).second;
		mResultName->setText(res.mdl.get(MetaDataId::Name));
		mResultDesc->setText(res.mdl.get(MetaDataId::Desc));

		mResultThumbnail->setImage("");

		// Don't ask for thumbs in automatic mode to boost scraping -> mResultThumbnail is assigned after downloading first image
		auto url = res.urls.find(MetaDataId::Thumbnail);
		if (url == res.urls.cend() || url->second.url.empty())
			url = res.urls.find(MetaDataId::Image);

		if (url != res.urls.cend() && !url->second.url.empty())
		{
			if (allResults.at(i).first == "ScreenScraper")
				mResultThumbnail->setImage(url->second.url + "&maxheight=250");
			else
				mResultThumbnail->setImage(url->second.url);
		}
		else
			mResultThumbnail->setImage("");

		// metadata
		mMD_Rating->setVisible(res.mdl.getFloat(MetaDataId::Rating) >= 0);
		mMD_Rating->setValue(Utils::String::toUpper(res.mdl.get(MetaDataId::Rating)));

		mMD_ReleaseDate->setValue(Utils::String::toUpper(res.mdl.get(MetaDataId::ReleaseDate)));
		mMD_Developer->setText(res.mdl.get(MetaDataId::Developer));
		mMD_Publisher->setText(res.mdl.get(MetaDataId::Publisher));
		mMD_Genre->setText(res.mdl.get(MetaDataId::Genre));
		mMD_Players->setText(res.mdl.get(MetaDataId::Players));

		for (const auto& pair : mMD_Pairs)
		{
			pair.first->setVisible(true);
			pair.second->setVisible(true);
		}

		mGrid.onSizeChanged();
	}
	else
	{
		mResultName->setText("");
		mResultDesc->setText("");
		mResultThumbnail->setImage("");

		// metadata
		mMD_Rating->setValue("");
		mMD_ReleaseDate->setValue("");
		mMD_Developer->setText("");
		mMD_Publisher->setText("");
		mMD_Genre->setText("");
		mMD_Players->setText("");
	}
}
