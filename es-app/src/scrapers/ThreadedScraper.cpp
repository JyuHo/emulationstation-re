#include "scrapers/ThreadedScraper.h"

#include "FileData.h"
#include "Gamelist.h"
#include "Log.h"
#include "SystemData.h"
#include "Window.h"
#include "components/AsyncNotificationComponent.h"
#include "guis/GuiMsgBox.h"
#include "scrapers/ScraperHost.h"
#include "scrapers/ScraperQuery.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	struct List
	{
		Window* window;
		std::string site;
		std::vector<ScraperSearchParams> searches;
		AsyncNotificationComponent* notification;
	};

	List& listOf(void* list)
	{
		return *static_cast<List*>(list);
	}

	FileData* gameOf(void* list, size_t game)
	{
		return listOf(list).searches[game].game;
	}

	void give(const std::string& value, void* out, EsAppend append)
	{
		append(out, view(value).data, value.size());
	}

	void name(void* list, size_t game, void* out, EsAppend append) noexcept
	{
		give(listOf(list).searches[game].getGameName(), out, append);
	}

	void query(void* list, size_t game, void* out, void (*ask)(void*, const EsSiteQuery*)) noexcept
	{
		ask(out, ScraperQuery(listOf(list).searches[game]).get());
	}

	void root(void* list, size_t game, void* out, EsAppend append) noexcept
	{
		give(gameOf(list, game)->getSourceFileData()->getSystem()->getRootFolder()->getPath(), out, append);
	}

	void field(void* list, size_t game, uint8_t id, void* out, EsAppend append) noexcept
	{
		give(gameOf(list, game)->getMetadata(static_cast<MetaDataId>(id)), out, append);
	}

	bool replaces(void* list, size_t game) noexcept
	{
		return listOf(list).searches[game].overWriteMedias;
	}

	void store(FileData* game, const ScraperSearchResult& result)
	{
		LOG(LogDebug) << "ThreadedScraper::importScrappedMetadata";
		game->importP2k(result.p2k);
		game->getMetadata().importScrappedMetadata(result.mdl);
		game->detectLanguageAndRegion(true);
		game->getMetadata().setScrapeDate(result.scraper);

		LOG(LogDebug) << "ThreadedScraper::saveToGamelistRecovery";
		saveToGamelistRecovery(game);
	}

	void keep(void* list, size_t place, const EsSiteResult* found) noexcept
	{
		FileData* game = gameOf(list, place);
		listOf(list).window->postToUiThread([game, result = ScraperSearchHandle::resultOf(*found, game)]
		    { store(game, result); });
	}

	void keepNothing(void* list, size_t place) noexcept
	{
		FileData* game = gameOf(list, place);
		listOf(list).window->postToUiThread([game, site = listOf(list).site]
		    { game->getMetadata().setScrapeDate(site); });
	}

	void show(void* list, EsText title, EsText game, int32_t percent) noexcept
	{
		List& shown = listOf(list);
		if (shown.notification == nullptr)   // for the first game, in the thread of the window
			shown.notification = shown.window->createAsyncNotificationComponent();

		shown.notification->updateTitle(text(title));
		shown.notification->updateText(text(game));
		shown.notification->updatePercent(percent);
	}

	void fail(void* list, EsText message) noexcept
	{
		Window* window = listOf(list).window;
		window->postToUiThread([window, message = text(message)]
		    { window->pushGui(new GuiMsgBox(window, message)); });
	}

	void end(void* list, EsText message) noexcept
	{
		listOf(list).window->displayNotificationMessage(text(message));
	}

	void freeList(void* list) noexcept
	{
		const std::unique_ptr<List> freed(&listOf(list));
		if (freed->notification != nullptr)
			freed->notification->close();
	}
}   // namespace

void ThreadedScraper::start(Window* window, const std::queue<ScraperSearchParams>& searches)
{
	Scraper* site = Scraper::getScraper();
	auto list = std::make_unique<List>(window, Scraper::getScraperName(site));
	for (std::queue<ScraperSearchParams> left = searches; !left.empty(); left.pop())
		list->searches.push_back(std::move(left.front()));

	const size_t count = list->searches.size();
	const EsScrapeGames games{ list.release(), count, name, query, root, field, replaces, keep, keepNothing, show, fail, end, freeList };
	std::string error;
	es_scrape_start(ScraperHost::get(), site->getScraperKind(), games, &error, append);
	if (!error.empty())
		window->pushGui(new GuiMsgBox(window, error));
}

bool ThreadedScraper::isRunning()
{
	return es_scrape_is_running();
}

void ThreadedScraper::stop()
{
	es_scrape_stop();
}

void ThreadedScraper::stopAndWait()
{
	es_scrape_stop_and_wait();
}
