#include "guis/GuiOnlineRanking.h"

#include "LocaleES.h"

#include <utility>

GuiOnlineRanking::GuiOnlineRanking(Window* window, Games games, size_t game)
    : OnlinePage(window), mGames(std::move(games)), mGame(game)
{
	ask();
}

void GuiOnlineRanking::ask()
{
	mFirst = 0;
	mRanking = std::make_unique<VersusRanking>(*mGames[mGame]);
}

void GuiOnlineRanking::update(int deltaTime)
{
	OnlinePage::update(deltaTime);
	mRanking->update();
}

void GuiOnlineRanking::move(int x, int y)
{
	if (x != 0 && mGames.size() > 1)
	{
		mGame = (mGame + (x > 0 ? 1 : mGames.size() - 1)) % mGames.size();
		ask();
	}
	else if (y > 0 && mFirst + 1 < mRanking->players().size())
		mFirst++;
	else if (y < 0 && mFirst > 0)
		mFirst--;
}

std::vector<HelpPrompt> GuiOnlineRanking::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = { HelpPrompt(BUTTON_BACK, _("BACK"), [this]
		{ back(); }) };
	if (mGames.size() > 1)
		prompts.emplace_back("left/right", _("OTHER GAMES"));
	return prompts;
}
