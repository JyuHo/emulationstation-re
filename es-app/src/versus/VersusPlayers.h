#pragma once
#ifndef ES_APP_VERSUS_VERSUS_PLAYERS_H
#define ES_APP_VERSUS_VERSUS_PLAYERS_H

#include "versus/Versus.h"

#include <memory>

struct EsVersusPlayers;

// How many players wait for each game. Asks the server from time to time, without making the page wait. The work is in
// rust/es-utils/src/online_play/rankings.rs.
class VersusPlayers
{
  public:
	VersusPlayers();

	// True when there is a new answer
	bool update(int deltaTime);

	int waiting(const Versus& versus) const;   // 0 when nobody knows

  private:
	std::unique_ptr<EsVersusPlayers, void (*)(EsVersusPlayers*)> mPlayers;
};

#endif   // ES_APP_VERSUS_VERSUS_PLAYERS_H
