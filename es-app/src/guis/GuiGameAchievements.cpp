#include "guis/GuiGameAchievements.h"
#include "guis/AchievementPages.h"
#include "guis/GuiSettings.h"
#include "components/WebImageComponent.h"

#include "Window.h"
#include <string>
#include "Log.h"
#include "Settings.h"
#include "ApiSystem.h"
#include "LocaleES.h"
#include "GuiLoading.h"

#include "components/MultiLineMenuEntry.h"
#include "GuiGameAchievements.h"
#include "es_rust_achievements_page.h"
#include "utils/RustText.h"
#include "views/ViewController.h"

#include <vector>

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	void appendAchievementsText(void* out, EsRowLabel piece)
	{
		const std::string words = Utils::RustText::text(piece.text);
		static_cast<std::string*>(out)->append(piece.isTranslated ? _(words.c_str()) : words);
	}
}   // namespace

void GuiGameAchievements::show(Window* window, int gameId)
{
	window->pushGui(new GuiLoading<GameInfoAndUserProgress>(window, _("PLEASE WAIT"), [gameId](auto gui)
	    { return RetroAchievements::getGameInfoAndUserProgress(gameId); }, [window](const GameInfoAndUserProgress& ra)
	    {
		if (ra.ID == 0 && !ra.Title.empty())
			window->pushGui(new GuiMsgBox(window, _("AN ERROR OCCURRED") + "\r\n" + ra.Title, _("OK")));
		else if (ra.ID == 0)
			window->pushGui(new GuiMsgBox(window, _("AN ERROR OCCURRED"), _("OK")));
		else
			window->pushGui(new GuiGameAchievements(window, ra)); }));
}

class GameAchievementEntry : public ComponentGrid
{
public:
	GameAchievementEntry(Window* window, Achievement& ra) :
		ComponentGrid(window, Vector2i(3, 4))
	{
		mGameInfo = ra;

		auto theme = ThemeData::getMenuTheme();

		mImage = std::make_shared<WebImageComponent>(mWindow);

		setEntry(mImage, Vector2i(0, 0), false, false, Vector2i(1, 4));

		std::string desc;
		es_ra_achievement_text(view(mGameInfo.Description), view(mGameInfo.Points), view(mGameInfo.DateEarned), view(mGameInfo.DateEarnedHardcore), &desc, appendAchievementsText);

		mText = std::make_shared<TextComponent>(mWindow, mGameInfo.Title, theme->Text.font, theme->Text.color);
		mText->setVerticalAlignment(ALIGN_TOP);

		mSubstring = std::make_shared<TextComponent>(mWindow, desc, theme->TextSmall.font, theme->Text.color);
		mSubstring->setOpacity(192);

		setEntry(mText, Vector2i(2, 1), false, true);
		setEntry(mSubstring, Vector2i(2, 2), false, true);

		const EsAchievementsRow place = es_achievements_row(Renderer::getScreenWidth(), Renderer::getScreenHeight(), mText->getSize().y(), mSubstring->getSize().y());
		for (int line = 0; line < 4; ++line)
			setRowHeightPerc(line, place.lines[line]);

		setColWidthPerc(0, place.columns[0]);
		setColWidthPerc(1, place.columns[1]);

		mImage->setMaxSize(place.picture, place.picture);
		mImage->setImage(mGameInfo.getBadgeUrl());

		if (!es_ra_is_unlocked(view(mGameInfo.DateEarned), view(mGameInfo.DateEarnedHardcore)))
			mImage->setOpacity(120);

		setSize(0, place.height);
	}

	void setColor(unsigned int color) override
	{
		mText->setColor(color);
		mSubstring->setColor(color);
	}

private:
	std::shared_ptr<TextComponent> mText;
	std::shared_ptr<TextComponent> mSubstring;

	std::shared_ptr<WebImageComponent> mImage;

	Achievement mGameInfo;
};

GuiGameAchievements::GuiGameAchievements(Window* window, const GameInfoAndUserProgress& ra)
    : GuiSettings(window, "", "", nullptr)
{
	// Required for WebImageComponent
	setUpdateType(ComponentListFlags::UPDATE_ALWAYS);

	setTitle(ra.Title);

	mMenu.clearButtons();

	mFile = AchievementPages::findGame(std::to_string(ra.ID));
	if (mFile != nullptr)
	{
		auto file = mFile;
		mMenu.addButton(_("LAUNCH"), _("LAUNCH"), [this, file]
		    { AchievementPages::launch(mWindow, file); });
	}

	mMenu.addButton(_("BACK"), _("go back"), [this] { close(); });

	std::vector<EsRaGamePoints> points;
	points.reserve(ra.Achievements.size());
	for (const auto& game : ra.Achievements)
		points.push_back({ view(game.Points), es_ra_is_unlocked(view(game.DateEarned), view(game.DateEarnedHardcore)) });
	const EsRaPointsSum sum = es_ra_points_sum(points.data(), points.size());

	if (ra.Achievements.size() == 0)
		setSubTitle(_("THIS GAME HAS NO ACHIEVEMENTS YET"));
	else
	{
		auto theme = ThemeData::getMenuTheme();

		std::string labels;
		es_ra_game_labels(&labels, appendAchievementsText);
		mLabels = std::make_shared<TextComponent>(mWindow, labels, theme->TextSmall.font, theme->TextSmall.color, ALIGN_LEFT);
		mLabels->setVerticalAlignment(ALIGN_TOP);
		mLabels->setLineSpacing(1.1);

		std::string values;
		es_ra_game_values(ra.NumAwardedToUser, ra.NumAwardedToUserHardcore, ra.NumAchievements, sum.user, sum.total, &values, append);
		mValues = std::make_shared<TextComponent>(mWindow, values, theme->TextSmall.font, theme->TextSmall.color, ALIGN_RIGHT);
		mValues->setVerticalAlignment(ALIGN_TOP);
		mValues->setLineSpacing(1.1);

		setSubTitle("\r\n\r\n"); // empty lines, the stats and the progress bar are drawn there
	}

	auto image = std::make_shared<WebImageComponent>(mWindow);
	image->setImage(ra.getImageUrl());
	setTitleImage(image);

	if (ra.Achievements.size() > 0)
	{
		const int total = static_cast<int>(ra.Achievements.size());
		const int percent = es_achievements_percent({ ra.NumAwardedToUser, ra.NumAwardedToUserHardcore, total });
		const std::string progressTemplate = _("%d%% complete");
		std::string progress;
		es_ra_progress_text(view(progressTemplate), percent, 0, 0, &progress, Utils::RustText::append);
		mProgress = std::make_shared<RetroAchievementProgress>(mWindow, ra.NumAwardedToUser, ra.NumAwardedToUserHardcore, total, Utils::String::trim(progress));
	}

	for (auto game : ra.Achievements)
	{
		ComponentListRow row;

		auto itstring = std::make_shared<GameAchievementEntry>(mWindow, game);
		row.addElement(itstring, true);

		addRow(row);
	}

	AchievementPages::center(mMenu);
}

void GuiGameAchievements::render(const Transform4x4f& parentTrans)
{
	GuiSettings::render(parentTrans);

	if (mProgress != nullptr)
	{
		auto theme = ThemeData::getMenuTheme();

		const float y = mMenu.getHeaderGridHeight();
		const auto& font = theme->TextSmall.font;
		const float line = font->sizeText("A8O", 1.1).y();
		const float labels = font->sizeText(mLabels->getText()).x();
		const float values = font->sizeText(mValues->getText()).x();
		const EsAchievementsPlaces places = es_achievements_summary({ mMenu.getSize().x(), line, font->getLetterHeight(), labels, values });

		mLabels->setPosition(places.labelsX, y);
		mLabels->setSize(labels, line * 3.0f);

		mValues->setPosition(places.valuesX, y);
		mValues->setSize(values, line * 3.0f);

		mProgress->setPosition(places.barX, y + places.barY);
		mProgress->setSize(places.barWidth, line * 2.0f);

		Transform4x4f trans = parentTrans * mMenu.getTransform();
		Renderer::setMatrix(trans);
		Renderer::drawRoundRect(places.dotsX, y + places.dotsY[0], places.dot, places.dot, places.dot / 2.0f, RETROACHIEVEMENTS_SOFTCORE_COLOR);
		Renderer::drawRoundRect(places.dotsX, y + places.dotsY[1], places.dot, places.dot, places.dot / 2.0f, RETROACHIEVEMENTS_HARDCORE_COLOR);

		mLabels->render(trans);
		mValues->render(trans);
		mProgress->render(trans);
	}
}

bool GuiGameAchievements::input(InputConfig* config, Input input)
{
	if (config->isMappedTo("x", input) && input.value != 0)
	{
		if (mFile != nullptr)
			AchievementPages::launch(mWindow, mFile);

		return true;
	}

	return GuiSettings::input(config, input);
}
std::vector<HelpPrompt> GuiGameAchievements::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));

	if (mFile != nullptr)
		prompts.push_back(HelpPrompt("x", _("LAUNCH")));

	return prompts;
}
