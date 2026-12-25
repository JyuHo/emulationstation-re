#include "scrapers/HfsDBData.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <iterator>
#include <map>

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

std::vector<HfsDB::Game> HfsDB::parseGames(const std::string& json, const std::string& language)
{
	std::vector<Game> games;
	es_hfs_db_games(view(json), view(language), &games, addGame);
	return games;
}

std::string HfsDB::findMedia(const Game& game, const std::string& scrapeSource)
{
	static const std::map<std::string, Media> sources = {
		{ "ss", Media::Screenshot }, { "mixrbv", Media::Screenshot }, { "mixrbv1", Media::Screenshot }, { "mixrbv2", Media::Screenshot },
		{ "sstitle", Media::TitleShot }, { "box-2D", Media::Box2d }, { "box-3D", Media::Box3d }, { "wheel", Media::Logo }, { "wheel-hd", Media::Logo },
		{ "marquee", Media::Marquee }, { "video", Media::Video }, { "manual", Media::Manual }, { "fanart", Media::FanArt }, { "box-2D-back", Media::BoxBack }
	};

	auto it = sources.find(scrapeSource);
	return it == sources.cend() ? "" : game.medias[static_cast<size_t>(it->second)];
}
