#include "scrapers/ScraperResolvePlan.h"

#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	struct PlanContext
	{
		ScraperSearchResult* result = nullptr;
		std::vector<ScraperResolvePlan::Download>* downloads = nullptr;

		void setMedia(MetaDataId id, const std::string& path)
		{
			if (!path.empty())
				result->mdl.set(id, path);
			result->urls[id].url = "";
		}
	};

	struct PlanHost
	{
		FileData* game;
	};

	bool planExists(void*, EsText path)
	{
		return Utils::FileSystem::exists(text(path));
	}

	void planCurrent(void* host, uint8_t id, void* out, EsAppend append)
	{
		const std::string value = static_cast<PlanHost*>(host)->game->getMetadata(static_cast<MetaDataId>(id));
		append(out, view(value).data, value.size());
	}

	void planSavePath(void* host, uint8_t id, EsText extension, void* out, EsAppend append)
	{
		const std::string value = Scraper::getSaveAsPath(static_cast<PlanHost*>(host)->game, static_cast<MetaDataId>(id), text(extension));
		append(out, view(value).data, value.size());
	}

	void addPlanAction(void* out, const EsScraperResolveAction* action)
	{
		PlanContext& context = *static_cast<PlanContext*>(out);
		switch (action->kind)
		{
		case EsScraperResolveKind::SetName:
			context.result->mdl.set(MetaDataId::Name, text(action->path));
			break;
		case EsScraperResolveKind::Set:
			context.setMedia(static_cast<MetaDataId>(action->id), text(action->path));
			break;
		case EsScraperResolveKind::Download:
			context.downloads->push_back({ static_cast<MetaDataId>(action->id), text(action->url), text(action->path) });
			break;
		}
	}
}   // namespace

void ScraperResolvePlan::plan(const ScraperSearchResult& result, FileData* game, bool overwriteSearch, ScraperSearchResult& resolved, std::vector<Download>& downloads)
{
	PlanContext context;
	context.result = &resolved;
	context.downloads = &downloads;

	std::vector<EsScraperResolveEntry> entries;
	entries.reserve(result.urls.size());
	for (const auto& [id, item] : result.urls)
		entries.push_back({ static_cast<uint8_t>(id), view(item.url), view(item.format) });

	PlanHost host{ game };
	es_scraper_resolve_plan(view(result.keptName), entries.data(), entries.size(),
	    Settings::getInstance()->getBool("ScrapeOverWrite"), overwriteSearch, &host, planExists, planCurrent, planSavePath, &context, addPlanAction);
}
