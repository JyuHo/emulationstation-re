// What the scrape page asks to the view of the systems and to the scraper.
#include "guis/GuiScraperStartHost.h"

#include "PlatformId.h"
#include "SystemData.h"
#include "es_rust_scraper.h"
#include "scrapers/Scraper.h"
#include "utils/RustText.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

namespace
{
	bool scraperViewingGameList(void*)
	{
		return ViewController::get()->getState().viewing == ViewController::GAME_LIST;
	}

	bool scraperSystemName(void*, void* out, EsAppend append)
	{
		SystemData* system = ViewController::get()->getState().getSystem();
		if (system == nullptr)
			return false;
		const std::string name = system->getName();
		append(out, reinterpret_cast<const uint8_t*>(name.data()), name.size());
		return true;
	}

	bool scraperIsGroupSystem(void*)
	{
		SystemData* system = ViewController::get()->getState().getSystem();
		return system != nullptr && system->isGroupSystem();
	}

	EsScraperCursorSystem scraperCursorSystem(void*, void* out, EsAppend append)
	{
		SystemData* system = ViewController::get()->getState().getSystem();
		if (system == nullptr)
			return EsScraperCursorSystem::NoCursor;
		auto gl = ViewController::get()->getGameListView(system, false);
		if (gl == nullptr || gl->getCursor() == nullptr)
			return EsScraperCursorSystem::NoCursor;
		SystemData* cursorSystem = gl->getCursor()->getSourceFileData()->getSystem();
		if (cursorSystem == nullptr)
			return EsScraperCursorSystem::NoSystem;
		const std::string name = cursorSystem->getName();
		append(out, reinterpret_cast<const uint8_t*>(name.data()), name.size());
		return EsScraperCursorSystem::Named;
	}

	struct ScraperSystemSupport
	{
		Scraper* scraper;
		SystemData* system;
	};

	bool scraperSupportedPlatform(void* context)
	{
		auto* support = static_cast<ScraperSystemSupport*>(context);
		return support->scraper->isSupportedPlatform(support->system);
	}
}   // namespace

std::string scraperCurrentSystem()
{
	std::string current;
	const EsScraperSystemHost host = { nullptr, scraperViewingGameList, scraperSystemName, scraperIsGroupSystem, scraperCursorSystem };
	es_scraper_current_system(&host, &current, Utils::RustText::append);
	return current;
}

bool scraperSystemScrapable(Scraper* scraper, SystemData* system)
{
	ScraperSystemSupport support = { scraper, system };
	return es_scraper_system_scrapable(system->isGameSystem(), system->isCollection(), system->hasPlatformId(PlatformIds::PLATFORM_IGNORE), &support,
	    scraperSupportedPlatform);
}
