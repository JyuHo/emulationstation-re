#pragma once
#ifndef ES_APP_GUIS_GUI_ONLINE_VERSUS_H
#define ES_APP_GUIS_GUI_ONLINE_VERSUS_H

#include "online/OnlineFilter.h"
#include "online/OnlinePage.h"
#include "versus/VersusFiles.h"
#include "versus/VersusPlayers.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

class FileData;

// The games that can be played against somebody, or with them in co-op, on the left, and the ways to play the chosen one on the right
class GuiOnlineVersus : public OnlinePage
{
  public:
	GuiOnlineVersus(Window* window, bool isCoop);

	void update(int deltaTime) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

  protected:
	void draw(OnlineCanvas& canvas) override;
	void move(int x, int y) override;
	void choose() override;
	void back() override;
	bool press(InputConfig* config, Input input) override;
	void showGenre(size_t genre) override;

  private:
	struct Game
	{
		std::shared_ptr<const Versus> versus;
		FileData* file;   // null when the player does not have it
		VersusFiles files;
	};

	struct Action
	{
		std::string name;
		std::string details;
		std::function<void()> run;
	};

	static std::vector<Game> load(bool isCoop);
	static std::vector<std::string> genres(const std::vector<Game>& games);
	std::vector<Action> actions() const;
	void openRanking() const;
	void addSearches(std::vector<Action>& list, const Game& game) const;
	void drawGame(OnlineCanvas& canvas, size_t index, const OnlineArea& area);
	void drawDetails(OnlineCanvas& canvas);
	std::string stateText(const Game& game) const;

	const bool mIsCoop;
	const std::vector<Game> mAll;
	std::vector<Game> mGames;   // the ones that the filter shows
	OnlineFilter mFilter;
	VersusPlayers mPlayers;
	size_t mGame = 0;
	size_t mAction = 0;
	bool mIsInActions = false;
};

#endif   // ES_APP_GUIS_GUI_ONLINE_VERSUS_H
