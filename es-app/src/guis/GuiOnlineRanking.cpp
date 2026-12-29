#include "guis/GuiOnlineRanking.h"

#include "LocaleES.h"
#include "es_rust_online_versus.h"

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
	const EsOnlineRankingMove moved = es_online_ranking_move(mGame, mFirst, x, y, mGames.size(), mRanking->players().size());
	if (moved.changedGame)
	{
		mGame = moved.game;
		ask();
	}
	else
		mFirst = moved.first;
}

std::vector<HelpPrompt> GuiOnlineRanking::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = { HelpPrompt(BUTTON_BACK, _("BACK"), [this]
		{ back(); }) };
	if (mGames.size() > 1)
		prompts.emplace_back("left/right", _("OTHER GAMES"));
	return prompts;
}
