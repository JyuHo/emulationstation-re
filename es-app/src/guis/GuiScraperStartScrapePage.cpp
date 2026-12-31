// Scrape page of the scraper screen: the database, the media and date filters, and the systems to
// include. It ends with the "scrape now" button, which hands the selection to pressedStart.
#include "guis/GuiScraperStart.h"

#include "components/OptionListComponent.h"
#include "FileData.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "guis/SettingsRow.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

#include <string>

// Rust keeps the choices of the filters: the value is the place of each one
std::shared_ptr<OptionListComponent<size_t>> GuiScraperStart::addFilter(EsScraperList list, const std::string& label, int kept)
{
	auto filter = std::make_shared<OptionListComponent<size_t>>(mWindow, label, false);
	struct Page
	{
		OptionListComponent<size_t>* filter;
		size_t chosen;
		size_t count = 0;
	} page = { filter.get(), es_scraper_place(list, kept) };
	es_scraper_choices(list, 0, &page, [](void* context, const EsRowLabel* text, EsText)
	    {
		auto* page = static_cast<Page*>(context);
		page->filter->add(settingsRowText(*text), page->count, page->count == page->chosen);
		page->count++; });
	addWithLabel(label, filter);
	return filter;
}

void GuiScraperStart::loadScrapPage()
{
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
		Settings::getInstance()->setString("Scraper", scraperName);   // the one that will be asked
	}

	addGroup(_("FILTERS"));

	auto scraper = Scraper::getScraper(scraperName);

	mFilters = addFilter(EsScraperList::Games, _("GAMES TO SCRAPE FOR"), Settings::ScraperMediaFilter());
	mDateFilters = addFilter(EsScraperList::Ages, _("IGNORE RECENTLY SCRAPED GAMES"), Settings::RecentlyScrappedFilter());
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
			mSystems->add(system->getFullName(), system, es_scraper_system_included(Utils::RustText::view(system->getName()), !system->getPlatformIds().empty(), Utils::RustText::view(currentSystem)));

	addWithLabel(_("SYSTEMS INCLUDED"), mSystems);

	mMenu.clearButtons();
	mMenu.addButton(_("SCRAPE NOW"), _("START"), std::bind(&GuiScraperStart::pressedStart, this));

	scraper_list->setSelectedChangedCallback([](const std::string& value)
	    { Settings::getInstance()->setString("Scraper", value); });
}
