#include "guis/GuiScraperStart.h"
#include "components/OptionListComponent.h"
#include "components/SwitchComponent.h"
#include "guis/GuiMsgBox.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "SystemData.h"
#include "scrapers/ThreadedScraper.h"
#include "LocaleES.h"
#include "GuiLoading.h"
#include "views/gamelist/IGameListView.h"

GuiScraperStart::GuiScraperStart(Window* window)
	: GuiSettings(window, _("SCRAPER"), true)
{
	addTab(_("SCRAPE"));
	addTab(_("OPTIONS"));
	addTab(_("ACCOUNTS"));
	setOnTabIndexChanged([&] { loadActivePage(); });

	loadActivePage();

	onFinalize([] { Settings::getInstance()->saveFile(); });

	if (Renderer::ScreenSettings::fullScreenMenus())
		mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2);
	else
		mMenu.setPosition((mSize.x() - mMenu.getSize().x()) / 2, Renderer::getScreenHeight() * 0.15f);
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
	case 2:
		loadAccountsPage();
		break;
	}

	mMenu.addButton(_("BACK"), _("go back"), [this] { close(); });
}

void GuiScraperStart::loadAccountsPage() 
{
	addGroup(_("SCREENSCRAPER"));
	addInputTextConfigRow(_("USERNAME"), "ScreenScraperUser", false, true);
	addInputTextConfigRow(_("PASSWORD"), "ScreenScraperPass", true, true);
	addInputTextConfigRow(_("DEVELOPER ID"), "ScreenScraperDevID", false, true);
	addInputTextConfigRow(_("DEVELOPER PASSWORD"), "ScreenScraperDevPassword", true, true);

	addGroup(_("HFSDB"));
	addInputTextConfigRow(_("USERNAME"), "HfsDBUser", false, true);
	addInputTextConfigRow(_("PASSWORD"), "HfsDBPassword", true, true);

	addGroup(_("THEGAMESDB"));
	addInputTextConfigRow(_("API KEY"), "GamesDBAPIKey", true, true);

	addGroup(_("IGDB"));
	addInputTextConfigRow(_("CLIENT ID"), "IGDBClientID", false, true);
	addInputTextConfigRow(_("CLIENT SECRET"), "IGDBSecret", true, true);

	addGroup(_("STEAMGRIDDB"));
	addInputTextConfigRow(_("API KEY"), "SteamGridDBAPIKey", true, true);
}

void GuiScraperStart::pressedStart()
{
	std::vector<SystemData*> systems = mSystems->getSelectedObjects();
	for(auto system : systems)
	{
		if (system->getPlatformIds().empty())
		{
			mWindow->pushGui(new GuiMsgBox(mWindow, 
				_("WARNING: SOME OF YOUR SELECTED SYSTEMS DO NOT HAVE A PLATFORM SET. RESULTS MAY BE FOR DIFFERENT SYSTEMS!\nCONTINUE ANYWAY?"),  
				_("YES"), std::bind(&GuiScraperStart::start, this),  
				_("NO"), nullptr)); 

			return;
		}
	}

	start();
}

void GuiScraperStart::start()
{
	if (ThreadedScraper::isRunning())
	{

		mWindow->pushGui(new GuiMsgBox(mWindow,
			_("SCRAPING IS RUNNING. DO YOU WANT TO STOP IT?"),
			_("YES"), [] { ThreadedScraper::stop(); },
			_("NO"), nullptr));

		return;
	}

	mWindow->pushGui(new GuiLoading<std::queue<ScraperSearchParams>>(mWindow, _("PLEASE WAIT"),
		[this](IGuiLoadingHandler* gui)
		{
			return getSearches(mSystems->getSelectedObjects(), mFilters->getSelected(), mDateFilters->getSelected(), gui);
		},
		[this](std::queue<ScraperSearchParams> searches)
		{
			if (searches.empty())
				mWindow->pushGui(new GuiMsgBox(mWindow, _("NO GAMES FIT THAT CRITERIA.")));
			else
			{
				ThreadedScraper::start(mWindow, searches);
				close();
			}
		}));
}

std::queue<ScraperSearchParams> GuiScraperStart::getSearches(std::vector<SystemData*> systems, FilterFunc mediaSelector, FilterFunc dateSelector, IGuiLoadingHandler* handler)
{
	std::queue<ScraperSearchParams> queue;

	int pos = 1;
	for (auto system : systems)
	{		
		if (systems.size() > 0 && handler != nullptr)
		{
			int percent = (pos * 100) / systems.size();
			handler->setText(_("PLEASE WAIT") + " " + std::to_string(percent) + "%");
		}

		auto games = system->getRootFolder()->getFilesRecursive(GAME);
		for(auto game : games)
		{
			if (game->isRemote())   // RomM game not downloaded yet: RomM already provides its metadata
				continue;

			if (dateSelector(game) && mediaSelector(game))
			{
				ScraperSearchParams search;
				search.game = game;
				search.system = system;
				search.overWriteMedias = mOverwriteMedias;

				queue.push(search);
			}
		}

		pos++;
	}

	return queue;
}

bool GuiScraperStart::input(InputConfig* config, Input input)
{
	bool consumed = GuiSettings::input(config, input);
	if (consumed)
		return true;

	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
	{
		close();
		return true;
	}

	if (config->isMappedTo("start", input) && input.value != 0)
	{
		// close everything
		Window* window = mWindow;
		while (window->peekGui() && window->peekGui() != ViewController::get())
			delete window->peekGui();
	}

	return false;
}

std::vector<HelpPrompt> GuiScraperStart::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("CLOSE")));
	return prompts;
}
