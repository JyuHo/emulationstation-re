#include "guis/GuiOnlineVersus.h"

#include "es_rust_online_versus.h"
#include "es_rust_ui_more.h"
#include "versus/VersusGames.h"

#include <algorithm>

std::vector<GuiOnlineVersus::Game> GuiOnlineVersus::load(bool isCoop)
{
	std::vector<Game> games, ordered;
	std::vector<uint8_t> canPlay;
	for (const auto& versus : VersusGames::load())
		if (versus->isCoop == isCoop)
		{
			auto file = VersusGames::findGame(*versus);
			auto files = VersusFiles::check(*versus, file);
			canPlay.push_back(files.isRight());
			games.push_back({ versus, file, std::move(files) });
		}
	std::vector<size_t> order(games.size());
	es_online_versus_order(canPlay.data(), canPlay.size(), order.data());
	std::ranges::transform(order, std::back_inserter(ordered), [&](size_t place)
	    { return games[place]; });
	return ordered;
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
	const auto before = mGames.empty() ? nullptr : mGames[mGame].versus;
	const auto same = std::ranges::find(mAll, before, &Game::versus);
	mFilter.choose(genre);
	const std::vector<size_t> shown = mFilter.shown();
	mGames.clear();
	for (const size_t game : shown)
		mGames.push_back(mAll[game]);
	mGame = es_online_versus_filtered_position(shown.data(), shown.size(), same != mAll.cend(), static_cast<size_t>(same - mAll.cbegin()));
	mIsInActions = false;
}
