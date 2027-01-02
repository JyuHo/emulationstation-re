// The results of a search, that Rust reads in the answers of a site
#include "scrapers/Scraper.h"

#include "FileData.h"
#include "es_rust_scraper_sites.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::text;

void ScraperSearchHandle::add(void* out, const EsSiteResult* found)
{
	auto& handle = *static_cast<ScraperSearchHandle*>(out);
	ScraperSearchResult result(text(found->scraper));
	if (found->keepsGame)
		result.mdl = handle.mGame->getMetadata();

	for (size_t i = 0; i < found->fieldCount; ++i)
		result.mdl.set(static_cast<MetaDataId>(found->fields[i].id), text(found->fields[i].value));

	for (size_t i = 0; i < found->mediaCount; ++i)
	{
		const EsSiteMedia& media = found->medias[i];
		result.urls[static_cast<MetaDataId>(media.id)] = ScraperSearchItem(text(media.url), text(media.format));
	}

	result.p2k = text(found->p2k);
	result.keptName = text(found->keptName);
	handle.mResults.push_back(std::move(result));
}

void ScraperSearchHandle::update()
{
	if (mStatus != ASYNC_IN_PROGRESS)
		return;

	const EsMediasStatus status = es_site_search_update(mSearch.get());
	if (status == EsMediasStatus::Goes)
		return;

	es_site_search_results(mSearch.get(), this, add);
	if (status == EsMediasStatus::Failed)
	{
		std::string error;
		const int32_t code = es_site_search_error(mSearch.get(), &error, append);
		setError(code, error);
	}
	else
		setStatus(ASYNC_DONE);
}
