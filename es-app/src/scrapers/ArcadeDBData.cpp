#include "scrapers/ArcadeDBData.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <iterator>
#include <map>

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
	static const std::map<std::string, Media> sources = {
		{ "ss", Media::Screenshot }, { "mixrbv", Media::Screenshot }, { "mixrbv1", Media::Screenshot }, { "mixrbv2", Media::Screenshot },
		{ "sstitle", Media::TitleShot }, { "box-2D", Media::Flyer }, { "box-3D", Media::Flyer }, { "wheel", Media::Marquee }, { "wheel-hd", Media::Marquee },
		{ "marquee", Media::Marquee }, { "video", Media::Video }
	};

	auto it = sources.find(scrapeSource);
	return it == sources.cend() ? "" : game.medias[static_cast<size_t>(it->second)];
}
