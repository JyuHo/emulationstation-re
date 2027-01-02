#include "scrapers/Scraper.h"

#include "SystemData.h"
#include "es_rust_scraper_sites.h"
#include "scrapers/ScraperHost.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

MDResolveHandle::MDResolveHandle(const ScraperSearchResult& result, const ScraperSearchParams& search)
    : mResult(result)
{
	if (!result.keptName.empty())
		mResult.mdl.set(MetaDataId::Name, result.keptName);

	std::vector<std::string> current;
	current.reserve(result.urls.size());   // the texts do not move
	std::vector<EsScraperMedia> medias;
	for (const auto& [id, item] : result.urls)
	{
		current.push_back(search.game->getMetadata(id));
		medias.push_back({ static_cast<uint8_t>(id), view(item.url), view(item.format), view(current.back()) });
	}

	const std::string root = search.game->getSourceFileData()->getSystem()->getRootFolder()->getPath();
	const EsMediaFiles out = files();
	mMedias.reset(es_scraper_medias_new(ScraperHost::get(), view(root), view(search.game->getPath()), medias.data(), medias.size(), search.overWriteMedias, &out));
}

EsMediaFiles MDResolveHandle::files()
{
	return { &mResult, [](void* out, uint8_t id, EsText file)
		{
		    auto& result = *static_cast<ScraperSearchResult*>(out);
		    const auto field = static_cast<MetaDataId>(id);
		    if (file.length > 0)
			    result.mdl.set(field, text(file));
		    result.urls[field].url = "";
		} };
}

void MDResolveHandle::update()
{
	if (mStatus != ASYNC_IN_PROGRESS)
		return;

	const EsMediaFiles out = files();
	const EsMediasStatus status = es_scraper_medias_update(mMedias.get(), &out);
	if (status == EsMediasStatus::Failed)
	{
		std::string error;
		const int32_t code = es_scraper_medias_error(mMedias.get(), &error, append);
		setError(code, error);
	}
	else
		setStatus(static_cast<AsyncHandleStatus>(status));
}

std::string MDResolveHandle::getCurrentItem()
{
	return text(es_scraper_medias_label(mMedias.get()));
}
