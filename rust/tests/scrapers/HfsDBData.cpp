#include "scrapers/HfsDBData.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <iterator>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void addGame(void* out, const EsHfsDbGame* found) noexcept
	{
		HfsDB::Game game;
		game.system = found->system;
		game.name = text(found->name);
		game.description = text(found->description);
		game.developer = text(found->developer);
		game.publisher = text(found->publisher);
		game.genre = text(found->genre);
		game.players = text(found->players);
		std::transform(std::cbegin(found->releaseDates), std::cend(found->releaseDates), game.releaseDates.begin(), text);
		std::transform(std::cbegin(found->medias), std::cend(found->medias), game.medias.begin(), text);
		static_cast<std::vector<HfsDB::Game>*>(out)->push_back(std::move(game));
	}
}   // namespace

std::string HfsDB::parseToken(const std::string& json)
{
	std::string token;
	es_hfs_db_token(view(json), &token, append);
	return token;
}

HfsDB::Answer HfsDB::checkGames(const std::string& json, std::string& error)
{
	return static_cast<Answer>(es_hfs_db_check(view(json), &error, append));
}

std::vector<HfsDB::Game> HfsDB::parseGames(const std::string& json, const std::string& language, bool stopAfterFirst)
{
	std::vector<Game> games;
	es_hfs_db_games(view(json), view(language), stopAfterFirst, &games, addGame);
	return games;
}

std::string HfsDB::findMedia(const Game& game, const std::string& scrapeSource)
{
	const int32_t index = es_hfs_db_media_index(view(scrapeSource));
	return index < 0 ? "" : game.medias[static_cast<size_t>(index)];
}
