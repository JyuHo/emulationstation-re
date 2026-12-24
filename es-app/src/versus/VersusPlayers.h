#pragma once
#ifndef ES_APP_VERSUS_VERSUS_PLAYERS_H
#define ES_APP_VERSUS_VERSUS_PLAYERS_H

#include "versus/Versus.h"

#include <memory>
#include <vector>

class HttpReq;
class TextComponent;
class Window;

// How many players wait for each game, next to its name. Asks the server from time to time, without making the page wait.
class VersusPlayers
{
  public:
	VersusPlayers();
	~VersusPlayers();
	VersusPlayers(const VersusPlayers&) = delete;
	VersusPlayers& operator=(const VersusPlayers&) = delete;

	// The text for the row of a game
	std::shared_ptr<TextComponent> add(Window* window, const std::shared_ptr<const Versus>& versus);

	void update(int deltaTime);

  private:
	void show();

	struct Row
	{
		std::shared_ptr<const Versus> versus;
		std::shared_ptr<TextComponent> text;
	};
	std::vector<Row> mRows;
	std::unique_ptr<HttpReq> mRequest;
	int mWait = 0;   // before asking again, in milliseconds
};

#endif   // ES_APP_VERSUS_VERSUS_PLAYERS_H
