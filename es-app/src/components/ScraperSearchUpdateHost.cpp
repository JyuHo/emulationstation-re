// The C++ side of the polling of a scraper search: it gives the Rust state the statuses, the
// results and the actions of the scrapers, the downloads and the components, and applies what Rust
// decides. The scrapers, their handles and the components stay here.
#include "components/ScraperSearchComponent.h"

#include "components/ScraperSearchAsync.h"
#include "es_rust_scraper_search.h"
#include "LocaleES.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

namespace
{
	// The strings of a result that Rust needs to read, and the view that points to them.
	struct ResultTexts
	{
		std::string fields[8];
		std::vector<EsScraperSearchUrl> urls;
		EsScraperSearchResult view;
	};

	void prepareResult(const ScraperSearchResult& result, ResultTexts& data)
	{
		const MetaDataId ids[8] = { MetaDataId::Name, MetaDataId::Desc, MetaDataId::Rating, MetaDataId::ReleaseDate,
			MetaDataId::Developer, MetaDataId::Publisher, MetaDataId::Genre, MetaDataId::Players };
		for (size_t i = 0; i < 8; ++i)
			data.fields[i] = result.mdl.get(ids[i]);

		data.urls.reserve(result.urls.size());
		for (const auto& [id, item] : result.urls)
			data.urls.push_back({ static_cast<uint8_t>(id), Utils::RustText::view(item.url) });

		data.view = { Utils::RustText::view(data.fields[0]), Utils::RustText::view(data.fields[1]),
			Utils::RustText::view(data.fields[2]), Utils::RustText::view(data.fields[3]),
			Utils::RustText::view(data.fields[4]), Utils::RustText::view(data.fields[5]),
			Utils::RustText::view(data.fields[6]), Utils::RustText::view(data.fields[7]),
			data.urls.data(), data.urls.size() };
	}

	void appendText(void* out, EsAppend append, const std::string& text)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void appendLabel(std::string& text, EsRowLabel piece)
	{
		const std::string value = Utils::RustText::text(piece.text);
		text += piece.isTranslated ? _(value.c_str()) : value;
	}

	// What a frame of the host keeps: the component and the results that were read last.
	struct UpdateHost
	{
		ScraperSearchComponent* component;
		std::vector<ScraperSearchResult> readResults;
	};

	// The events that Rust gives, kept until the frame is over so that a callback that deletes the
	// component is the last thing update() does.
	struct UpdateOutput
	{
		struct Event
		{
			EsScraperSearchEvent kind;
			std::string text;
			bool flag;
		};

		std::string message;
		std::vector<Event> events;
	};
}   // namespace

// The callbacks of the host are short and only keep their side effects in C++: they poll the
// handles, read their results, reset or rebuild them and resolve the medias. Rust decides when
// each one is called and which text, row or error follows.

void ScraperSearchUpdateHost::returnResult(ScraperSearchComponent& self, ScraperSearchResult result)
{
	ResultTexts texts;
	prepareResult(result, texts);

	std::string busyText;
	const bool hasMedia = es_scraper_search_return_result(self.mState, &texts.view, &busyText,
	    [](void* context, EsRowLabel piece)
	    { appendLabel(*static_cast<std::string*>(context), piece); });
	self.mBusyAnim.setText(busyText);

	// resolve metadata image before returning
	if (hasMedia)
	{
		self.mMDResolveHandle = result.resolveMetaDataAssets(self.mInitialSearch);
		return;
	}

	self.mAcceptCallback(result);
}

void ScraperSearchUpdateHost::update(ScraperSearchComponent& self, int deltaTime)
{
	UpdateHost hostContext = { &self, {} };
	UpdateOutput output;
	const EsScraperSearchHost host = { &hostContext,
		[](void* context)
		{
		    ScraperSearchComponent* component = static_cast<UpdateHost*>(context)->component;
		    return component->mMDResolveHandle == nullptr ? EsScraperSearchStatus::InProgress
		                                                  : static_cast<EsScraperSearchStatus>(component->mMDResolveHandle->status());
		},
		[](void* context, void* out, EsAppend append)
		{
		    ScraperSearchComponent* component = static_cast<UpdateHost*>(context)->component;
		    if (component->mMDResolveHandle != nullptr)
			    appendText(out, append, component->mMDResolveHandle->getCurrentItem());
		},
		[](void* context, void* out, EsAppend append)
		{
		    ScraperSearchComponent* component = static_cast<UpdateHost*>(context)->component;
		    if (component->mMDResolveHandle != nullptr)
			    appendText(out, append, component->mMDResolveHandle->getStatusString());
		},
		[](void* context, size_t engine)
		{
		    ScraperSearch* search = static_cast<UpdateHost*>(context)->component->mScrapEngines[engine];
		    return search->searchHandle == nullptr ? EsScraperSearchStatus::InProgress
		                                           : static_cast<EsScraperSearchStatus>(search->searchHandle->status());
		},
		[](void* context, size_t engine, void* out, void (*add)(void*, const EsScraperSearchResult*))
		{
		    UpdateHost* host = static_cast<UpdateHost*>(context);
		    ScraperSearch* search = host->component->mScrapEngines[engine];
		    host->readResults = search->searchHandle->getResults();
		    for (const ScraperSearchResult& result : host->readResults)
		    {
			    ResultTexts data;
			    prepareResult(result, data);
			    add(out, &data.view);
		    }
		},
		[](void* context, size_t engine, void* out, EsAppend append)
		{
		    ScraperSearch* search = static_cast<UpdateHost*>(context)->component->mScrapEngines[engine];
		    if (search->searchHandle != nullptr)
			    appendText(out, append, search->searchHandle->getStatusString());
		},
		[](void* context, size_t engine)
		{
		    ScraperSearch* search = static_cast<UpdateHost*>(context)->component->mScrapEngines[engine];
		    if (search->searchHandle == nullptr)
			    return EsScraperSearchExtract::NotBuilder;
		    ScraperAsyncRequestsBuilder* builder = dynamic_cast<ScraperAsyncRequestsBuilder*>(search->searchHandle.get());
		    if (builder == nullptr)
			    return EsScraperSearchExtract::NotBuilder;
		    ScraperSearchHandle* handle = builder->ExtractSearchHandle();
		    if (handle == nullptr)
			    return EsScraperSearchExtract::NoHandle;
		    search->searchHandle.reset(handle);
		    return EsScraperSearchExtract::Extracted;
		},
		[](void* context, size_t engine)
		{
		    ScraperSearch* search = static_cast<UpdateHost*>(context)->component->mScrapEngines[engine];
		    Scraper* scraper = Scraper::getScraper(search->name);
		    if (scraper == nullptr)
			    return false;
		    search->searchHandle = scraper->search(search->params);
		    return search->searchHandle != nullptr;
		},
		[](void* context, size_t engine, EsText nameOverride)
		{
		    ScraperSearch* search = static_cast<UpdateHost*>(context)->component->mScrapEngines[engine];
		    search->params.nameOverride = Utils::RustText::text(nameOverride);
		    Scraper* scraper = Scraper::getScraper(search->name);
		    if (scraper == nullptr)
			    return false;
		    search->searchHandle = scraper->search(search->params);
		    return search->searchHandle != nullptr;
		},
		[](void* context, size_t engine, void* out, EsAppend append)
		{
		    ScraperSearch* search = static_cast<UpdateHost*>(context)->component->mScrapEngines[engine];
		    if (search->params.game != nullptr)
			    appendText(out, append, search->params.game->getName());
		},
		[](void* context, size_t engine)
		{ static_cast<UpdateHost*>(context)->component->mScrapEngines[engine]->searchHandle.reset(); },
		[](void* context, size_t engine)
		{
		    UpdateHost* host = static_cast<UpdateHost*>(context);
		    host->component->mScrapEngines[engine]->results = host->readResults;
		},
		[](void* context, size_t engine, EsText error)
		{
		    static_cast<UpdateHost*>(context)->component->mScrapEngines[engine]->error = Utils::RustText::text(error);
		} };

	EsScraperSearchUpdate update = {};
	es_scraper_search_update(self.mState, &host, &output, [](void* context, EsRowLabel piece)
	    { appendLabel(static_cast<UpdateOutput*>(context)->message, piece); }, &output, [](void* context, EsScraperSearchEvent kind, EsText text, bool flag)
	    {
			UpdateOutput* output = static_cast<UpdateOutput*>(context);
			output->events.push_back({ kind, Utils::RustText::text(text), flag }); }, &update);

	if (update.hasMessage)
		self.mBusyAnim.setText(output.message);
	if (update.updateBusyAnim)
		self.mBusyAnim.update(deltaTime);

	for (const UpdateOutput::Event& event : output.events)
	{
		switch (event.kind)
		{
		case EsScraperSearchEvent::SearchError:
			self.onSearchError(event.text);
			break;
		case EsScraperSearchEvent::SearchDone:
			self.onSearchDone(event.flag);
			break;
		case EsScraperSearchEvent::UpdateBusyAnim:
			self.updateBusyAnim();
			break;
		case EsScraperSearchEvent::ResolveDone:
		{
			ScraperSearchResult result = self.mMDResolveHandle->getResult();
			self.mMDResolveHandle.reset();
			// this might end in us being deleted, depending on mAcceptCallback - so make sure this is the last thing we do in update()
			self.returnResult(result);
			return;
		}
		case EsScraperSearchEvent::ResolveError:
			self.onSearchError(event.text);
			if (self.mMDResolveHandle != nullptr)
				self.mMDResolveHandle.reset();
			break;
		}
	}
}
