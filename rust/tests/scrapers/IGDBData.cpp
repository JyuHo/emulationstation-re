#include "scrapers/IGDBData.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void addGame(void* out, const EsIgdbGame* found) noexcept
	{
		IGDB::Game game;
		game.name = text(found->name);
		game.description = text(found->description);
		game.developer = text(found->developer);
		game.publisher = text(found->publisher);
		game.cover = text(found->cover);
		game.screenshot = text(found->screenshot);
		game.fanart = text(found->fanart);
		static_cast<std::vector<IGDB::Game>*>(out)->push_back(std::move(game));
	}
}   // namespace

std::string IGDB::parseToken(const std::string& json)
{
	std::string token;
	es_igdb_token(view(json), &token, append);
	return token;
}

IGDB::Answer IGDB::checkGames(const std::string& json, std::string& error)
{
	return static_cast<Answer>(es_igdb_check(view(json), &error, append));
}

std::vector<IGDB::Game> IGDB::parseGames(const std::string& json)
{
	std::vector<Game> games;
	es_igdb_games(view(json), &games, addGame);
	return games;
}
