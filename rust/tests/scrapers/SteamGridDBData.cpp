// Reading side of the SteamGridDB scraper. The work is done in Rust: rust/es-utils/src/steam_grid.rs.
#include "scrapers/SteamGridDBData.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void addGame(void* out, int32_t id, EsText name) noexcept
	{
		static_cast<std::vector<SteamGridDB::Game>*>(out)->push_back({ "game/" + std::to_string(id), text(name) });
	}
}   // namespace

std::string SteamGridDB::cleanKey(const std::string& key)
{
	return text(es_steam_grid_key(view(key)));
}

std::string SteamGridDB::imagesPath(Kind kind, const std::string& reference)
{
	std::string path;
	es_steam_grid_path(static_cast<uint8_t>(kind), view(reference), &path, append);
	return path;
}

std::string SteamGridDB::parseImage(const std::string& json, Kind kind)
{
	std::string url;
	es_steam_grid_image(view(json), static_cast<uint8_t>(kind), &url, append);
	return url;
}

std::string SteamGridDB::parseGameName(const std::string& json)
{
	std::string name;
	es_steam_grid_name(view(json), &name, append);
	return name;
}

std::vector<SteamGridDB::Game> SteamGridDB::parseSearch(const std::string& json, const std::string& title, bool keepOthers, size_t maxCount)
{
	std::vector<Game> games;
	es_steam_grid_search(view(json), view(title), keepOthers, maxCount, &games, addGame);
	return games;
}
