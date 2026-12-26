// The games that the scraper will look for: the ones of the chosen systems that the filters keep. Rust has the
// filters: rust/es-utils/src/scraper.rs.
#include "guis/GuiScraperStart.h"

#include "FileData.h"
#include "GuiLoading.h"
#include "LocaleES.h"
#include "SystemData.h"
#include "components/OptionListComponent.h"
#include "es_rust.h"
#include "utils/TimeUtil.h"

namespace
{
	struct ScrapedBy
	{
		Scraper* scraper;
		std::string name;

		bool takes(size_t wanted, size_t age, time_t now, FileData* game) const
		{
			struct Question
			{
				const ScrapedBy& site;
				FileData* game;

				static Question& of(void* context)
				{
					return *static_cast<Question*>(context);
				}
			} question = { *this, game };
			const EsScrapedGame scraped = {
				&question,
				[](void* context) -> int64_t
				{ return Question::of(context).game->getMetadata().getScrapeDate(Question::of(context).site.name); },
				[](void* context)
				{ return Question::of(context).site.scraper->hasMissingMedia(Question::of(context).game); },
				[](void* context)
				{ return Question::of(context).site.scraper->hasAnyMedia(Question::of(context).game); },
			};
			return es_scraper_takes(wanted, age, now, &scraped);
		}
	};
}   // namespace

std::queue<ScraperSearchParams> GuiScraperStart::getSearches(const std::vector<SystemData*>& systems, IGuiLoadingHandler* handler)
{
	std::queue<ScraperSearchParams> queue;

	// The scraper that will be asked: the player can have chosen another one since the page was made
	const ScrapedBy site = { Scraper::getScraper(), Scraper::getScraperName(Scraper::getScraper()) };
	const size_t wanted = mFilters->getSelected();
	const size_t age = mDateFilters->getSelected();
	const time_t now = Utils::Time::now();

	int pos = 1;
	for (auto system : systems)
	{
		if (systems.size() > 0 && handler != nullptr)
		{
			int percent = (pos * 100) / systems.size();
			handler->setText(_("PLEASE WAIT") + " " + std::to_string(percent) + "%");
		}

		auto games = system->getRootFolder()->getFilesRecursive(GAME);
		for (auto game : games)
		{
			if (game->isRemote())   // RomM game not downloaded yet: RomM already provides its metadata
				continue;

			if (site.takes(wanted, age, now, game))
			{
				ScraperSearchParams search;
				search.game = game;
				search.system = system;
				search.overWriteMedias = es_scraper_replaces_medias(wanted);

				queue.push(search);
			}
		}

		pos++;
	}

	return queue;
}
