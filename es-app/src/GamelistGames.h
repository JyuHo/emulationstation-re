#pragma once
#ifndef ES_APP_GAMELIST_GAMES_H
#define ES_APP_GAMELIST_GAMES_H

#include "es_rust.h"

#include <string>
#include <vector>

class FileData;

// The games given to es_gamelist_*. The files must outlive it, and not change
class GamelistGames
{
  public:
	explicit GamelistGames(const std::vector<FileData*>& files);

	EsGamelistGames get() const
	{
		return { mGames.data(), mGames.size() };
	}

  private:
	std::vector<std::string> mPaths;
	std::vector<EsGamelistGame> mGames;
};

// The disk and the log for es_gamelist_*. It must not be kept
EsGamelistHost gamelistHost();

#endif   // ES_APP_GAMELIST_GAMES_H
