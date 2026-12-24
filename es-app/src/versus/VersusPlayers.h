#pragma once
#ifndef ES_APP_VERSUS_VERSUS_PLAYERS_H
#define ES_APP_VERSUS_VERSUS_PLAYERS_H

#include "versus/Versus.h"

#include <memory>
#include <string>

class HttpReq;

// How many players wait for each game. Asks the server from time to time, without making the page wait.
class VersusPlayers
{
  public:
	VersusPlayers();
	~VersusPlayers();
	VersusPlayers(const VersusPlayers&) = delete;
	VersusPlayers& operator=(const VersusPlayers&) = delete;

	// True when there is a new answer
	bool update(int deltaTime);

	int waiting(const Versus& versus) const;   // 0 when nobody knows

  private:
	std::string mAnswer;
	std::unique_ptr<HttpReq> mRequest;
	int mWait = 0;   // before asking again, in milliseconds
};

#endif   // ES_APP_VERSUS_VERSUS_PLAYERS_H
