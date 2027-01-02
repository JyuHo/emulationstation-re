#include "versus/VersusPlayers.h"

#include "es_rust_online_challenges.h"
#include "versus/OnlinePlayHost.h"

VersusPlayers::VersusPlayers()
    : mPlayers(es_versus_open_players(OnlinePlayHost::get()), es_versus_close_players)
{
}

bool VersusPlayers::update(int deltaTime)
{
	return es_versus_update_players(mPlayers.get(), deltaTime);
}

int VersusPlayers::waiting(const Versus& versus) const
{
	return static_cast<int>(es_versus_players_of(mPlayers.get(), versus.get()));
}
