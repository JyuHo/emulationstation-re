// Asynchronous request builder of the scraper search: the search runs in a thread and the
// component polls it. When the thread finished, update() reports the handle or the error, and the
// handle is either used or rebuilt by the component.
#include "components/ScraperSearchAsync.h"

#include "components/ScraperSearchComponent.h"

#include "components/ComponentList.h"
#include "components/DateTimeEditComponent.h"
#include "components/ImageComponent.h"
#include "components/RatingComponent.h"
#include "components/TextComponent.h"
#include "components/WebImageComponent.h"

#include "LocaleES.h"
#include "Settings.h"

#include <algorithm>
#include <exception>
#include <string>

ScraperAsyncRequestsBuilder::ScraperAsyncRequestsBuilder(Scraper* scraper, ScraperSearch* ss)
{
	mScraper = scraper;
	mSearch = ss;

	mFinished = false;
	mThread = new std::thread(&ScraperAsyncRequestsBuilder::loadSearchHandleAsync, this);
}

// The thread only fills the handle or the error: update() runs on the UI thread and joins it
// before the component reads either, so no lock is needed here.
void ScraperAsyncRequestsBuilder::loadSearchHandleAsync()
{
	try
	{
		mSearchHandle = mScraper->search(mSearch->params);
	}
	catch (std::exception& e)
	{
		mError = e.what();
	}

	mFinished = true;
}

void ScraperAsyncRequestsBuilder::update()
{
	if (!mFinished)
		return;

	mFinished = false;

	if (mThread && mThread->joinable())
	{
		mThread->join();
		mThread = nullptr;
	}

	if (mSearchHandle == nullptr)
		setError(mError);
	else
		setStatus(ASYNC_DONE);
}

ScraperSearchHandle* ScraperAsyncRequestsBuilder::ExtractSearchHandle()
{
	if (mSearchHandle)
		return mSearchHandle.release();

	return nullptr;
}

void ScraperSearchComponent::search(const ScraperSearchParams& params)
{
	if (mSearchStartingCallback)
		mSearchStartingCallback();

	for (const auto& pair : mMD_Pairs)
	{
		pair.first->setVisible(false);
		pair.second->setVisible(false);
	}

	mInfoPaneCursor = -1;
	mInitialSearch = params;
	mBlockAccept = true;

	for (auto scrapper : mScrapEngines)
		delete scrapper;

	mScrapEngines.clear();

	mResultList->clear();
	mMDResolveHandle.reset();
	updateInfoPane();

	auto excludedScrapers = Utils::String::split(Settings::getInstance()->getString("DisabledManualScrapers"), ';');

	for (const auto& scraperName : Scraper::getScraperList())
	{
		auto scraper = Scraper::getScraper(scraperName);
		if (scraper == nullptr || !scraper->isSupportedPlatform(params.system))
			continue;

		if (std::find(excludedScrapers.cbegin(), excludedScrapers.cend(), scraperName) != excludedScrapers.cend())
			continue;

		ScraperSearch* ss = new ScraperSearch();
		ss->name = scraperName;
		ss->params = params;
		ss->params.isManualScrape = true;
		if (params.nameOverride.empty())
			ss->searchHandle = std::make_unique<ScraperAsyncRequestsBuilder>(scraper, ss);
		else
			ss->searchHandle = scraper->search(ss->params);

		mScrapEngines.push_back(ss);
	}

	if (mScrapEngines.size() == 0)
	{
		std::string scraperName = Settings::getInstance()->getString("Scraper");
		auto scraper = Scraper::getScraper(scraperName);

		ScraperSearch* ss = new ScraperSearch();
		ss->name = scraperName;
		ss->params = params;
		ss->params.isManualScrape = true;

		if (params.nameOverride.empty() && scraper != nullptr && scraper->isSupportedPlatform(params.system))
			ss->searchHandle = std::make_unique<ScraperAsyncRequestsBuilder>(scraper, ss);
		else
			ss->searchHandle = Scraper::getScraper(ss->name)->search(params);

		mScrapEngines.push_back(ss);
	}

	updateBusyAnim();
}

void ScraperSearchComponent::updateBusyAnim()
{
#define CHECKED _U("\uF046 ")
#define UNCHECKED _U("\uF096 ")
#define FAILED _U("\uF071 ")

	std::string engineNames;
	for (auto engine : mScrapEngines)
	{
		if (!engineNames.empty())
			engineNames += "\r\n";

		if (engine->searchHandle != nullptr)
			engineNames += UNCHECKED + engine->name;
		else
		{
			if (engine->error.empty())
				engineNames += CHECKED + engine->name;
			else
			{
				engineNames += FAILED + engine->name;
				engineNames += " : " + engine->error;
			}
		}
	}

	mBusyAnim.setText(_("Searching") + "\r\n" + engineNames);
}

void ScraperSearchComponent::stop()
{
	for (auto engine : mScrapEngines)
		engine->searchHandle.reset();

	mMDResolveHandle.reset();
	mBlockAccept = false;
}
