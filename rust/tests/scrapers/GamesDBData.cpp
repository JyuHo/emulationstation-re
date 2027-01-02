#include "scrapers/GamesDBData.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void addIds(void* out, const int32_t* ids, size_t count) noexcept
	{
		static_cast<std::vector<int>*>(out)->assign(ids, ids + count);
	}

	void addGame(void* out, const EsGamesDbGame* found) noexcept
	{
		GamesDB::Game game;
		game.id = found->id;
		game.name = text(found->name);
		game.description = text(found->description);
		game.releaseDate = text(found->releaseDate);
		game.developer = text(found->developer);
		game.publisher = text(found->publisher);
		game.genre = text(found->genre);
		game.players = text(found->players);
		game.boxart = text(found->boxart);
		static_cast<std::vector<GamesDB::Game>*>(out)->push_back(std::move(game));
	}

	void addPicture(void* out, EsText type, EsText url) noexcept
	{
		static_cast<GamesDB::Medias*>(out)->emplace(text(type), text(url));
	}
}   // namespace

bool GamesDB::Names::read(Kind kind, const std::string& json, std::string& error)
{
	return es_games_db_names_read(mNames.get(), static_cast<uint8_t>(kind), view(json), &error, append);
}

bool GamesDB::Names::isComplete() const
{
	return es_games_db_names_is_complete(mNames.get());
}

const EsGamesDbNames* GamesDB::Names::get() const
{
	return mNames.get();
}

GamesDB::Answer GamesDB::checkGames(const std::string& json, std::string& error)
{
	return static_cast<Answer>(es_games_db_check(view(json), &error, append));
}

std::string GamesDB::parseRefusal(const std::string& json)
{
	std::string message;
	es_games_db_refusal(view(json), &message, append);
	return message;
}

std::vector<int> GamesDB::parseIds(const std::string& json)
{
	std::vector<int> ids;
	es_games_db_ids(view(json), &ids, addIds);
	return ids;
}

std::vector<GamesDB::Game> GamesDB::parseGames(const std::string& json, const Names& names)
{
	std::vector<Game> games;
	es_games_db_games(view(json), names.get(), &games, addGame);
	return games;
}

void GamesDB::parseImages(const std::string& json, int id, Medias& medias)
{
	es_games_db_images(view(json), id, &medias, addPicture);
}
