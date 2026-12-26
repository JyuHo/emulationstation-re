#include "guis/GuiOnlineVersus.h"

#include "versus/VersusGames.h"

#include <algorithm>

// The games of the page, and those of the chosen genre
std::vector<GuiOnlineVersus::Game> GuiOnlineVersus::load(bool isCoop)
{
	std::vector<Game> games;
	for (const auto& versus : VersusGames::load())
	{
		if (versus->isCoop != isCoop)
			continue;
		FileData* file = VersusGames::findGame(*versus);
		games.push_back({ versus, file, VersusFiles::check(*versus, file) });
	}
	// the ones that can be played come first
	std::ranges::stable_partition(games, [](const Game& game)
	    { return game.files.isRight(); });
	return games;
}

std::vector<std::string> GuiOnlineVersus::genres(const std::vector<Game>& games)
{
	std::vector<std::string> genres;
	for (const Game& game : games)
		genres.push_back(game.versus->genre);
	return genres;
}

// The same game stays chosen when it is of this genre
void GuiOnlineVersus::showGenre(size_t genre)
{
	const auto before = mGames[mGame].versus;
	mFilter.choose(genre);
	mGames.clear();
	for (const size_t game : mFilter.shown())
		mGames.push_back(mAll[game]);
	const auto same = std::ranges::find(mGames, before, &Game::versus);
	mGame = same != mGames.cend() ? static_cast<size_t>(same - mGames.cbegin()) : 0;
	mIsInActions = false;
}
