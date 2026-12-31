#include "guis/GuiGameScraper.h"

// Single game scraping dialog: shows the game and system names above the scraper search panel,
// lets the user retry with a manual query, and resumes the power saver once the dialog closes.
#include "components/ButtonComponent.h"
#include "components/MenuComponent.h"
#include "components/TextComponent.h"
#include "FileData.h"
#include "PowerSaver.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "es_rust_scraper.h"
#include "utils/RustText.h"

GuiGameScraper::GuiGameScraper(Window* window, ScraperSearchParams params, std::function<void(const ScraperSearchResult&)> doneFunc) : GuiComponent(window),
	mClose(false),
	mGrid(window, Vector2i(1, 7)),
	mBox(window, ":/frame.png"),
	mSearchParams(params)
{
	auto theme = ThemeData::getMenuTheme();
	mBox.setImagePath(theme->Background.path);
	mBox.setEdgeColor(theme->Background.color);
	mBox.setCenterColor(theme->Background.centerColor);
	mBox.setCornerSize(theme->Background.cornerSize);
	mBox.setPostProcessShader(theme->Background.menuShader);

	PowerSaver::pause();
	addChild(&mBox);
	addChild(&mGrid);

	// row 0 is a spacer

	std::string gameTitle;
	es_scraper_dialog_game_title(Utils::RustText::view(mSearchParams.game->getPath()), &gameTitle, Utils::RustText::append);
	mGameName = std::make_shared<TextComponent>(mWindow, gameTitle, theme->Text.font, theme->Text.color, ALIGN_CENTER);
	mGrid.setEntry(mGameName, Vector2i(0, 1), false, true);

	// row 2 is a spacer

	std::string systemTitle;
	es_scraper_dialog_system_title(Utils::RustText::view(mSearchParams.system->getFullName()), &systemTitle, Utils::RustText::append);
	mSystemName = std::make_shared<TextComponent>(mWindow, systemTitle, theme->TextSmall.font, theme->TextSmall.color, ALIGN_CENTER);
	mGrid.setEntry(mSystemName, Vector2i(0, 3), false, true);

	// row 4 is a spacer

	// ScraperSearchComponent
	mSearch = std::make_shared<ScraperSearchComponent>(window);
	mGrid.setEntry(mSearch, Vector2i(0, 5), true);

	BuildButtonGrid(false);

	mSearch->setAcceptCallback([this, doneFunc](const ScraperSearchResult& result) { doneFunc(result); close(); });
	mSearch->setCancelCallback([&] { delete this; });
	mSearch->setSearchStartingCallback([&] { BuildButtonGrid(false); });
	mSearch->setSearchDoneCallback([&] { BuildButtonGrid(true); });

	const EsScraperDialogPlacement place = es_scraper_dialog_placement(Renderer::getScreenWidth(), Renderer::getScreenHeight(), Renderer::ScreenSettings::fullScreenMenus());
	setSize(place.width, place.height);
	setPosition(place.x, place.y);

	mGrid.resetCursor();
	mSearch->search(params); // start the search
}

// The dialog can close in several ways: a result, the cancel button, or the back button
GuiGameScraper::~GuiGameScraper()
{
	PowerSaver::resume();
}

void GuiGameScraper::BuildButtonGrid(bool allowEdit)
{
	if (mButtonGrid)
		mGrid.removeEntry(mButtonGrid);

	mButtonGrid = nullptr;

	std::vector<std::shared_ptr<ButtonComponent>> doneButtons;
	if (allowEdit)
	{
		doneButtons.push_back(std::make_shared<ButtonComponent>(mWindow, _("INPUT"), _("SEARCH"), [&] {
			mSearch->openInputScreen(mSearchParams);
			mGrid.resetCursor();
			}));
	}

	doneButtons.push_back(std::make_shared<ButtonComponent>(mWindow, _("CANCEL"), _("CANCEL"), [&] { delete this; }));
	mButtonGrid = makeButtonGrid(mWindow, doneButtons);

	mGrid.setEntry(mButtonGrid, Vector2i(0, 6), true, false);
}

void GuiGameScraper::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBox.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	const EsScraperDialogRows rows = es_scraper_dialog_rows(mSize.y(), mGameName->getFont()->getLetterHeight(), mSystemName->getFont()->getLetterHeight(), mButtonGrid->getSize().y());
	mGrid.setRowHeightPerc(0, rows.row0, false);
	mGrid.setRowHeightPerc(1, rows.row1, false);   // game name
	mGrid.setRowHeightPerc(2, rows.row2, false);
	mGrid.setRowHeightPerc(3, rows.row3, false);   // system name
	mGrid.setRowHeightPerc(4, rows.row4, false);
	mGrid.setRowHeightPerc(6, rows.row6, false);   // buttons
	mGrid.setSize(mSize);
}

bool GuiGameScraper::input(InputConfig* config, Input input)
{	
	if(config->isMappedTo(BUTTON_BACK, input) && input.value)
	{
		if (mSearch->input(config, input))
			return true;

		delete this;
		return true;
	}

	return GuiComponent::input(config, input);
}

void GuiGameScraper::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if(mClose)
		delete this;
}

std::vector<HelpPrompt> GuiGameScraper::getHelpPrompts()
{
	return mGrid.getHelpPrompts();
}

void GuiGameScraper::close()
{
	mClose = true;
}
