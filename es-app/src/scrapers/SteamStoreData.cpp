// Reading side of the Steam scraper. The work is done in Rust: rust/es-utils/src/steam.rs and steam_game.rs.
#include "scrapers/SteamStoreData.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void addId(void* out, uint32_t id) noexcept
	{
		static_cast<std::vector<uint32_t>*>(out)->push_back(id);
	}

	void addGame(void* out, const EsSteamGame* found) noexcept
	{
		SteamStore::Game game;
		game.appId = found->appId;
		game.name = text(found->name);
		game.description = text(found->description);
		game.developer = text(found->developer);
		game.publisher = text(found->publisher);
		game.genre = text(found->genre);
		game.releaseDate = text(found->releaseDate);
		game.players = text(found->players);
		game.rating = found->rating;
		game.screenshot = text(found->screenshot);
		game.box = text(found->box);
		game.logo = text(found->logo);
		game.fanart = text(found->fanart);
		game.video = text(found->video);
		static_cast<std::vector<SteamStore::Game>*>(out)->push_back(std::move(game));
	}
}   // namespace

uint32_t SteamStore::appIdFromLauncher(const std::string& stem, const std::string& content)
{
	return es_steam_app_id(view(stem), view(content));
}

std::string SteamStore::languageFromLocale(const std::string& locale)
{
	return text(es_steam_language(view(locale)));
}

bool SteamStore::isSameTitle(const std::string& left, const std::string& right)
{
	return es_steam_is_same_title(view(left), view(right));
}

std::vector<uint32_t> SteamStore::parseSearch(const std::string& json, const std::string& title, bool keepOthers, size_t maxCount)
{
	std::vector<uint32_t> ids;
	es_steam_search(view(json), view(title), keepOthers, maxCount, &ids, addId);
	return ids;
}

std::string SteamStore::itemsRequest(const std::vector<uint32_t>& appIds, const std::string& language)
{
	std::string request;
	es_steam_items_request({ appIds.data(), appIds.size() }, view(language), &request, Utils::RustText::append);
	return request;
}

std::vector<SteamStore::Game> SteamStore::parseItems(const std::string& json, const std::vector<uint32_t>& appIds)
{
	std::vector<Game> games;
	es_steam_games(view(json), { appIds.data(), appIds.size() }, &games, addGame);
	return games;
}
