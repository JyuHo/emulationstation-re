#include "online/OnlineFilter.h"

#include <algorithm>
#include <utility>

OnlineFilter::OnlineFilter(std::vector<std::string> games)
    : mGames(std::move(games)), mGenres({ "" })
{
	// a game of another genre is only among all the games
	for (const char* genre : { "fight", "race", "action" })
		if (std::ranges::find(mGames, genre) != mGames.cend())
			mGenres.emplace_back(genre);
}

void OnlineFilter::choose(size_t genre)
{
	mChosen = std::min(genre, mGenres.size() - 1);
}

size_t OnlineFilter::next(int step) const
{
	const auto count = static_cast<int>(mGenres.size());
	return static_cast<size_t>((static_cast<int>(mChosen) + step + count) % count);
}

bool OnlineFilter::shows(size_t game) const
{
	return mChosen == 0 || mGames[game] == mGenres[mChosen];
}

std::vector<size_t> OnlineFilter::shown() const
{
	std::vector<size_t> games;
	for (size_t game = 0; game < mGames.size(); game++)
		if (shows(game))
			games.push_back(game);
	return games;
}
