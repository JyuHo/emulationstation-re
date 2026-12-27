#pragma once
#ifndef ES_APP_ONLINE_ONLINE_FILTER_H
#define ES_APP_ONLINE_ONLINE_FILTER_H

#include <cstddef>
#include <string>
#include <vector>

// Shows the games of one genre only, or all of them
class OnlineFilter
{
  public:
	// The genre of each game of the page
	explicit OnlineFilter(std::vector<std::string> games);

	// The first one is "", for all the games. Then those that a game has
	const std::vector<std::string>& genres() const
	{
		return mGenres;
	}
	size_t chosen() const
	{
		return mChosen;
	}

	// With a single genre there is nothing to choose
	bool isUseful() const
	{
		return mGenres.size() > 2;
	}

	void choose(size_t genre);
	size_t next(int step) const;   // after the last one comes the first one

	bool shows(size_t game) const;
	std::vector<size_t> shown() const;

  private:
	std::vector<std::string> mGames;
	std::vector<std::string> mGenres;
	size_t mChosen = 0;
};

#endif   // ES_APP_ONLINE_ONLINE_FILTER_H
