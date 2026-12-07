// Scrape page of the scraper screen: the database, the media and date filters, and the systems to
// include. It ends with the "scrape now" button, which hands the selection to pressedStart.
#include "guis/GuiScraperStart.h"

#include "components/OptionListComponent.h"
#include "FileData.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/TimeUtil.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

#include <string>

void GuiScraperStart::loadScrapPage()
{
	mOverwriteMedias = true;

	std::string scraperName = Settings::getInstance()->getString("Scraper");

	// scrape from
	auto scraper_list = std::make_shared<OptionListComponent<std::string>>(mWindow, _("SCRAPING DATABASE"), false);

	// Select either the first entry of the one read from the settings, just in case the scraper from settings has vanished.
	for (const auto& engine : Scraper::getScraperList())
		scraper_list->add(engine, engine, engine == scraperName);

	addGroup(_("SOURCE"));
	addWithLabel(_("SCRAPE FROM"), scraper_list);

	if (!scraper_list->hasSelection())
	{
		scraper_list->selectFirstItem();
		scraperName = scraper_list->getSelected();
	}

	addGroup(_("FILTERS"));

	auto scraper = Scraper::getScraper(scraperName);

	// Media Filter
	int mediaIdx = Settings::ScraperMediaFilter();
	if (mediaIdx < 0 || mediaIdx > 2)
		mediaIdx = 1;

	mFilters = std::make_shared<OptionListComponent<FilterFunc>>(mWindow, _("GAMES TO SCRAPE FOR"), false);
	mFilters->add(_("ALL"), [](FileData*) -> bool
	    { return true; }, mediaIdx == 0);
	mFilters->add(_("GAMES MISSING ANY MEDIA"), [this, scraper](FileData* g) -> bool
	    { mOverwriteMedias = false; return scraper->hasMissingMedia(g); }, mediaIdx == 1);
	mFilters->add(_("GAMES MISSING ALL MEDIA"), [this, scraper](FileData* g) -> bool
	    { mOverwriteMedias = true; return !scraper->hasAnyMedia(g); }, mediaIdx == 2);
	addWithLabel(_("GAMES TO SCRAPE FOR"), mFilters);

	// Date Filter
	auto now = Utils::Time::now();
	auto isOlderThan = [now](const std::string& scraper, FileData* f, int days)
	{
		auto date = f->getMetadata().getScrapeDate(scraper);
		if (date == nullptr || !date->isValid())
			return true;

		return date->getTime() <= (now - (days * 86400));
	};

	int idx = Settings::RecentlyScrappedFilter();
	if (idx < 0 || idx > 6)
		idx = 3;

	mDateFilters = std::make_shared<OptionListComponent<FilterFunc>>(mWindow, _("IGNORE RECENTLY SCRAPED GAMES"), false);
	mDateFilters->add(_("NO"), [](FileData*) -> bool
	    { return true; }, idx == 0);
	mDateFilters->add(_("LAST DAY"), [scraperName, isOlderThan](FileData* g) -> bool
	    { return isOlderThan(scraperName, g, 1); }, idx == 1);
	mDateFilters->add(_("LAST WEEK"), [scraperName, isOlderThan](FileData* g) -> bool
	    { return isOlderThan(scraperName, g, 7); }, idx == 2);
	mDateFilters->add(_("LAST 15 DAYS"), [scraperName, isOlderThan](FileData* g) -> bool
	    { return isOlderThan(scraperName, g, 15); }, idx == 3);
	mDateFilters->add(_("LAST MONTH"), [scraperName, isOlderThan](FileData* g) -> bool
	    { return isOlderThan(scraperName, g, 31); }, idx == 4);
	mDateFilters->add(_("LAST 3 MONTHS"), [scraperName, isOlderThan](FileData* g) -> bool
	    { return isOlderThan(scraperName, g, 90); }, idx == 5);
	mDateFilters->add(_("LAST YEAR"), [scraperName, isOlderThan](FileData* g) -> bool
	    { return isOlderThan(scraperName, g, 365); }, idx == 6);
	addWithLabel(_("IGNORE RECENTLY SCRAPED GAMES"), mDateFilters);

	addSaveFunc([this]
	    {
		Settings::setScraperMediaFilter(mFilters->getSelectedIndex());
		Settings::setRecentlyScrappedFilter(mDateFilters->getSelectedIndex()); });

	// System Filter
	std::string currentSystem;

	if (ViewController::get()->getState().viewing == ViewController::GAME_LIST)
	{
		auto uiSystem = ViewController::get()->getState().getSystem();
		if (uiSystem != nullptr)
		{
			if (uiSystem->isGroupSystem())
			{
				auto gl = ViewController::get()->getGameListView(uiSystem, false);
				if (gl != nullptr && gl->getCursor() != nullptr)
					uiSystem = gl->getCursor()->getSourceFileData()->getSystem();
			}

			if (uiSystem != nullptr)
				currentSystem = uiSystem->getName();
		}
	}

	mSystems = std::make_shared<OptionListComponent<SystemData*>>(mWindow, _("SYSTEMS INCLUDED"), true);

	for (auto system : SystemData::sSystemVector)
		if (system->isGameSystem() && !system->isCollection() && !system->hasPlatformId(PlatformIds::PLATFORM_IGNORE) && scraper->isSupportedPlatform(system))
			mSystems->add(system->getFullName(), system, currentSystem.empty() ? !system->getPlatformIds().empty() : system->getName() == currentSystem && !system->getPlatformIds().empty());

	addWithLabel(_("SYSTEMS INCLUDED"), mSystems);

	mMenu.clearButtons();
	mMenu.addButton(_("SCRAPE NOW"), _("START"), std::bind(&GuiScraperStart::pressedStart, this));

	scraper_list->setSelectedChangedCallback([scraperName, scraper_list](std::string value)   // NOLINT(performance-unnecessary-value-param)
	    { Settings::getInstance()->setString("Scraper", value); });
}
