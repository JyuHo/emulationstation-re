#include "guis/GuiScraperStart.h"
#include "components/OptionListComponent.h"
#include "components/SwitchComponent.h"
#include "guis/GuiMsgBox.h"
#include "views/ViewController.h"
#include "SystemData.h"
#include "scrapers/ThreadedScraper.h"
#include "LocaleES.h"
#include "es_rust_scraper.h"
#include "utils/RustText.h"
#include "GuiLoading.h"
#include "views/gamelist/IGameListView.h"

namespace
{
	std::string scraperLabel(EsRowLabel label)
	{
		const std::string words = Utils::RustText::text(label.text);
		return label.isTranslated ? _(words.c_str()) : words;
	}
}   // namespace

GuiScraperStart::GuiScraperStart(Window* window)
	: GuiSettings(window, _("SCRAPER"), true)
{
	addTab(_("SCRAPE"));
	addTab(_("OPTIONS"));
	setOnTabIndexChanged([&] { loadActivePage(); });

	loadActivePage();

	onFinalize([] { Settings::getInstance()->saveFile(); });

	const EsScraperStartPlacement place = es_scraper_start_placement(Renderer::getScreenWidth(), Renderer::getScreenHeight(), mMenu.getSize().x(), mMenu.getSize().y(), mSize.x(), Renderer::ScreenSettings::fullScreenMenus());
	mMenu.setPosition(place.x, place.y);
}

void GuiScraperStart::loadActivePage()
{	
	save();
	clearSaveFuncs();

	mMenu.clear();
	mMenu.clearButtons();

	switch (this->getTabIndex())
	{
	case 0:
		loadScrapPage();
		break;
	case 1:
		loadSettingsPage();
		break;
	}

	mMenu.addButton(_("BACK"), _("go back"), [this] { close(); });
}

void GuiScraperStart::pressedStart()
{
	std::vector<SystemData*> systems = mSystems->getSelectedObjects();
	bool missingPlatform = false;
	for (auto system : systems)
		if (system->getPlatformIds().empty())
			missingPlatform = true;

	if (es_scraper_start_step(missingPlatform) == EsScraperStartStep::WarnPlatforms)
	{
		mWindow->pushGui(new GuiMsgBox(mWindow,
		    scraperLabel(es_scraper_start_platform_warning()),
		    _("YES"), std::bind(&GuiScraperStart::start, this),
		    _("NO"), nullptr));
		return;
	}

	start();
}

void GuiScraperStart::start()
{
	if (es_scraper_run_step(ThreadedScraper::isRunning()) == EsScraperRunStep::AskStop)
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, scraperLabel(es_scraper_start_running_question()), _("YES"), []
		    { ThreadedScraper::stop(); }, _("NO"), nullptr));
		return;
	}

	mWindow->pushGui(new GuiLoading<std::queue<ScraperSearchParams>>(mWindow, _("PLEASE WAIT"), [this](IGuiLoadingHandler* gui)
	    { return getSearches(mSystems->getSelectedObjects(), gui); }, [this](std::queue<ScraperSearchParams> searches)
	    {
			if (es_scraper_results_step(searches.empty()) == EsScraperResultsStep::NoGames)
				mWindow->pushGui(new GuiMsgBox(mWindow, scraperLabel(es_scraper_start_no_games())));
			else
			{
				ThreadedScraper::start(mWindow, searches);
				close();
			} }));
}

bool GuiScraperStart::input(InputConfig* config, Input input)
{
	bool consumed = GuiSettings::input(config, input);
	if (consumed)
		return true;

	switch (es_scraper_start_key(config->isMappedTo(BUTTON_BACK, input), config->isMappedTo("start", input), input.value != 0))
	{
	case EsScraperStartKey::Close:
		close();
		return true;
	case EsScraperStartKey::CloseAll:
	{
		// close everything
		Window* window = mWindow;
		while (window->peekGui() && window->peekGui() != ViewController::get())
			delete window->peekGui();
		return false;
	}
	default:
		return false;
	}
}

std::vector<HelpPrompt> GuiScraperStart::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("CLOSE")));
	return prompts;
}
