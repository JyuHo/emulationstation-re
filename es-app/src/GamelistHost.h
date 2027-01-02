#pragma once
#ifndef ES_APP_GAMELIST_HOST_H
#define ES_APP_GAMELIST_HOST_H

#include "es_rust_gamelist.h"

#include <string>
#include <vector>

class FileData;
class SystemData;

// The games given to es_gamelists_*. The files must outlive it, and not change
class GamelistGames
{
  public:
	explicit GamelistGames(const std::vector<FileData*>& files);

	EsGamelistGames get() const
	{
		return { mGames.data(), mGames.size() };
	}

  private:
	std::vector<std::string> mTexts;
	std::vector<EsGamelistGame> mGames;
};

// The lists of a system, with the disk and the log, for es_gamelists_*. The system must outlive it
class Gamelists
{
  public:
	explicit Gamelists(const SystemData* system);
	Gamelists(const Gamelists&) = delete;
	Gamelists& operator=(const Gamelists&) = delete;

	const EsGamelists* get() const
	{
		return &mLists;
	}

  private:
	std::string mRoot;
	EsGamelistHost mHost;
	EsGamelists mLists;
};

#endif   // ES_APP_GAMELIST_HOST_H
