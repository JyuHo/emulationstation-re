#include "scrapers/ArcadeDBData.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <iterator>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void addGame(void* out, const EsArcadeDbGame* found) noexcept
	{
		ArcadeDB::Game game;
		game.name = text(found->name);
		game.description = text(found->description);
		game.year = text(found->year);
		game.manufacturer = text(found->manufacturer);
		game.genre = text(found->genre);
		game.players = text(found->players);
		std::transform(std::cbegin(found->medias), std::cend(found->medias), game.medias.begin(), text);
		static_cast<std::vector<ArcadeDB::Game>*>(out)->push_back(std::move(game));
	}
}   // namespace

ArcadeDB::Answer ArcadeDB::checkGames(const std::string& json, std::string& error)
{
	return static_cast<Answer>(es_arcade_db_check(view(json), &error, Utils::RustText::append));
}

std::vector<ArcadeDB::Game> ArcadeDB::parseGames(const std::string& json, bool prefersShortNames)
{
	std::vector<Game> games;
	es_arcade_db_games(view(json), prefersShortNames, &games, addGame);
	return games;
}

std::string ArcadeDB::findMedia(const Game& game, const std::string& scrapeSource)
{
	const int32_t index = es_arcade_db_media_index(view(scrapeSource));
	return index < 0 ? "" : game.medias[static_cast<size_t>(index)];
}
