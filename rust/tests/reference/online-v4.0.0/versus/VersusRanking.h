#pragma once
#ifndef ES_APP_VERSUS_VERSUS_RANKING_H
#define ES_APP_VERSUS_VERSUS_RANKING_H

#include "es_rust.h"
#include "versus/Versus.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class HttpReq;

// The best players of a game and the place of this one. Asks the server without making the page wait.
class VersusRanking
{
  public:
	struct Player
	{
		std::string name;
		std::string avatar;   // see OnlineAvatar::file
		size_t color;
		EsVersusRecord record;
	};

	enum class State
	{
		Asking,
		Ready,
		Failed
	};

	explicit VersusRanking(const Versus& versus);
	~VersusRanking();
	VersusRanking(const VersusRanking&) = delete;
	VersusRanking& operator=(const VersusRanking&) = delete;

	void update();

	State state() const
	{
		return mState;
	}

	// The first one is the best
	const std::vector<Player>& players() const
	{
		return mPlayers;
	}

	const EsVersusOwnRank& own() const
	{
		return mOwn;
	}

  private:
	std::unique_ptr<HttpReq> mRequest;
	State mState = State::Asking;
	std::vector<Player> mPlayers;
	EsVersusOwnRank mOwn{};
};

#endif   // ES_APP_VERSUS_VERSUS_RANKING_H
