// Asynchronous request builder of the scraper search: the search runs in a thread and the
// component polls it. When the thread finished, update() reports the handle or the error, and the
// handle is either used or rebuilt by the component.
#include "components/ScraperSearchAsync.h"

#include "components/ScraperSearchComponent.h"

#include "components/ComponentList.h"
#include "components/TextComponent.h"
#include "es_rust_scraper_search.h"
#include "LocaleES.h"
#include "Settings.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <exception>
#include <string>

namespace
{
	void appendLabel(std::string& text, EsRowLabel piece)
	{
		const std::string value = Utils::RustText::text(piece.text);
		text += piece.isTranslated ? _(value.c_str()) : value;
	}
}   // namespace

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

	mInitialSearch = params;
	es_scraper_search_begin(mState);

	for (auto scrapper : mScrapEngines)
		delete scrapper;

	mScrapEngines.clear();

	mResultList->clear();
	mMDResolveHandle.reset();
	updateInfoPane();

	const std::vector<std::string> registry = Scraper::getScraperList();
	const std::vector<EsText> registryViews = Utils::RustText::views(registry);
	std::vector<uint8_t> supported;
	supported.reserve(registry.size());
	for (const std::string& scraperName : registry)
	{
		Scraper* scraper = Scraper::getScraper(scraperName);
		supported.push_back(scraper != nullptr && scraper->isSupportedPlatform(params.system) ? 1 : 0);
	}

	const std::string excluded = Settings::getInstance()->getString("DisabledManualScrapers");
	const std::string configured = Settings::getInstance()->getString("Scraper");
	Scraper* configuredScraper = Scraper::getScraper(configured);

	struct StartContext
	{
		ScraperSearchComponent* component;
	};
	StartContext context = { this };
	const EsScraperSearchSources sources = { { registryViews.data(), registryViews.size() },
		supported.data(), Utils::RustText::view(excluded), Utils::RustText::view(configured),
		configuredScraper != nullptr,
		configuredScraper != nullptr && configuredScraper->isSupportedPlatform(params.system),
		Utils::RustText::view(params.nameOverride), params.isManualScrape };

	es_scraper_search_choose(mState, &sources, &context, [](void* context, const EsScraperSearchStart* start)
	    {
		ScraperSearchComponent* self = static_cast<StartContext*>(context)->component;
		const std::string name = Utils::RustText::text(start->name);
		Scraper* scraper = Scraper::getScraper(name);
		ScraperSearch* ss = new ScraperSearch();
		ss->name = name;
		ss->params = self->mInitialSearch;
		ss->params.isManualScrape = true;
		if (scraper != nullptr)
		{
			if (start->kind == EsScraperSearchStartKind::AsyncBuilder)
				ss->searchHandle = std::make_unique<ScraperAsyncRequestsBuilder>(scraper, ss);
			else
			{
				ScraperSearchParams query = ss->params;
				query.isManualScrape = start->queryIsManualScrape;
				ss->searchHandle = scraper->search(query);
			}
		}
		self->mScrapEngines.push_back(ss);
		return ss->searchHandle != nullptr; });

	updateBusyAnim();
}

void ScraperSearchComponent::updateBusyAnim()
{
	std::string text;
	es_scraper_search_busy_text(mState, &text, [](void* context, EsRowLabel piece)
	    { appendLabel(*static_cast<std::string*>(context), piece); });
	mBusyAnim.setText(text);
}

void ScraperSearchComponent::stop()
{
	for (auto engine : mScrapEngines)
		engine->searchHandle.reset();

	mMDResolveHandle.reset();
	es_scraper_search_stop(mState);
}
