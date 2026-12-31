#include "LocaleES.h"
#include "es_rust_ui_more.h"
#include "Window.h"
#include "guis/GuiOnlineRanking.h"
#include "guis/GuiOnlineVersus.h"

// The button that opens the ranking

// Nobody wins in co-op
void GuiOnlineVersus::openRanking() const
{
	if (!es_online_versus_ranking_available(mIsCoop, mGames.size()))
		return;
	GuiOnlineRanking::Games games;
	for (const Game& game : mGames)
		games.push_back(game.versus);
	mWindow->pushGui(new GuiOnlineRanking(mWindow, games, mGame));
}

bool GuiOnlineVersus::press(InputConfig* config, Input input)
{
	if (!config->isMappedTo("y", input))
		return pressFilter(config, input, mFilter);
	openRanking();
	return true;
}

std::vector<HelpPrompt> GuiOnlineVersus::getHelpPrompts()
{
	auto prompts = OnlinePage::getHelpPrompts();
	if (es_online_versus_ranking_available(mIsCoop, mGames.size()))
		prompts.emplace_back("y", _("RANKING"), [this]
		    { openRanking(); });
	addFilterPrompt(prompts, mFilter);
	return prompts;
}
