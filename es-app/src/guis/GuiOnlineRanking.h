#pragma once
#ifndef ES_APP_GUIS_GUI_ONLINE_RANKING_H
#define ES_APP_GUIS_GUI_ONLINE_RANKING_H

#include "online/OnlinePage.h"
#include "versus/VersusRanking.h"

#include <memory>
#include <vector>

// The best players of a game, and the place of this one. Left and right change the game
class GuiOnlineRanking : public OnlinePage
{
  public:
	using Games = std::vector<std::shared_ptr<const Versus>>;

	GuiOnlineRanking(Window* window, Games games, size_t game);

	void update(int deltaTime) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

  protected:
	void draw(OnlineCanvas& canvas) override;
	void move(int x, int y) override;
	void choose() override {}

  private:
	void ask();
	void drawPlayers(OnlineCanvas& canvas) const;
	void drawOwn(OnlineCanvas& canvas) const;

	const Games mGames;
	size_t mGame;
	size_t mFirst = 0;   // of the players that are shown
	std::unique_ptr<VersusRanking> mRanking;
};

#endif   // ES_APP_GUIS_GUI_ONLINE_RANKING_H
