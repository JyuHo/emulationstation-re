#pragma once
#ifndef ES_APP_ONLINE_ONLINE_FILTER_H
#define ES_APP_ONLINE_ONLINE_FILTER_H

#include <cstddef>
#include <string>
#include <vector>

struct EsOnlineFilter;

// Shows the games of one genre only, or all of them
class OnlineFilter
{
  public:
	// The genre of each game of the page
	explicit OnlineFilter(std::vector<std::string> games);
	~OnlineFilter();

	OnlineFilter(const OnlineFilter&) = delete;
	OnlineFilter& operator=(const OnlineFilter&) = delete;

	// The first one is "", for all the games. Then those that a game has
	size_t genreCount() const;
	std::string genre(size_t index) const;
	size_t chosen() const;

	// With a single genre there is nothing to choose
	bool isUseful() const;

	void choose(size_t genre);
	size_t next(int step) const;   // after the last one comes the first one

	bool shows(size_t game) const;
	std::vector<size_t> shown() const;

  private:
	EsOnlineFilter* mState;
};

#endif   // ES_APP_ONLINE_ONLINE_FILTER_H
