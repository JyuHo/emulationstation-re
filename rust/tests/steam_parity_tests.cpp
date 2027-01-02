// Compares what the scrapers of Steam and SteamGridDB read in Rust with the C++ code it replaced (reference/), on made-up
// answers. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/Genres.h"
#include "reference/OldSteamRules.h"
#include "reference/SteamGridDBData.h"
#include "reference/SteamStoreData.h"
#include "scrapers/SteamGridDBData.h"
#include "scrapers/SteamStoreData.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <random>
#include <string>
#include <tuple>
#include <unistd.h>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	bool oneIn(size_t count)
	{
		return generator() % count == 0;
	}

	std::string randomTitle()
	{
		std::string title;
		for (size_t count = generator() % 5; count > 0; --count)
			title += pick({ "Portal", "portal", "2", "II", "The", "Game", "Baldur's", "Baldurs", "X", "Edition", "Remastered", "&", "and", "\u2122", "\u00AE",
			             "\u2019s", "\u2014", "\u00A0", "\u00C9t\u00E9", "final", "of", "&&", "\xE2\x84" }) +
			    pick({ " ", " ", "", ": ", "-" });
		return title;
	}

	// The value of a field: a right one most of the time
	std::string field(const char* name, const std::string& value)
	{
		if (oneIn(12))
			return "";
		return std::string("\"") + name + "\":" + (oneIn(14) ? pick({ "null", "7", "\"x\"", "[]", "{}", "[null]", "[{}]", "true", "-1", "1.5", "5000000000" }) : value) + ",";
	}

	std::string object(std::string fields)
	{
		return "{" + fields + "\"end\":0}";
	}

	std::string quoted(const std::string& text)
	{
		return "\"" + text + "\"";
	}

	template <typename Item>
	std::string list(size_t most, const Item& item)
	{
		std::string text;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			text += (text.empty() ? "" : ",") + item();
		return "[" + text + "]";
	}

	std::string number(int64_t last)
	{
		return std::to_string(static_cast<int64_t>(generator() % static_cast<uint64_t>(last + 1)));
	}

	std::string randomName()
	{
		return object(field("name", quoted(pick({ "Dev A", "Dev B", "", "\\u00e9" }))));
	}

	std::string randomFile()
	{
		return quoted(pick({ "a/b.jpg", "ss_1.jpg?t=5", "ss_2.jpg.jpg", "../evil.jpg", "/a.jpg", "a b.jpg", "", "c.mp4", "\\u00e9.jpg", "a.png" }));
	}

	std::string randomTag()
	{
		return pick({ "9", "19", "21", "122", "597", "599", "699", "701", "1621", "1625", "1628", "1646", "1663", "1664", "1666", "1698", "1743", "1752", "1770", "1774",
		    "3799", "3814", "3978", "4106", "4158", "4231", "4255", "4328", "4434", "4736", "5379", "5395", "6506", "6621", "21725", "29482", "42804", "1", "\"9\"", "9.0" });
	}

	std::string randomDate()
	{
		return oneIn(6) ? pick({ "0", "-5", "253402300799", "253402300800", "9223372036854775807", "9223372036854775808" }) : number(4000000000);
	}

	std::string randomStoreGame()
	{
		const std::string assets = field("asset_url_format", quoted(pick({ "steam/apps/10/${FILENAME}?t=5", "${FILENAME}", "a/${FILENAME}/${FILENAME}", "none", "/${FILENAME}" }))) +
		    field("library_capsule", randomFile()) + field("library_capsule_2x", randomFile()) + field("library_hero", randomFile()) + field("library_hero_2x", randomFile());
		const std::string clip = field("microtrailer", list(3, []
		                                                   { return object(field("filename", randomFile()) + field("type", quoted(pick({ "video/mp4", "video/webm" })))); }));
		const std::string info = field("short_description", quoted(pick({ "One.\\r\\nTwo.", "", "\\r" }))) + field("developers", list(3, randomName)) + field("publishers", list(2, randomName));
		const std::string release = field("is_coming_soon", pick({ "false", "false", "false", "true" })) + field("original_release_date", randomDate()) + field("steam_release_date", randomDate());
		return object(field("appid", number(5)) + field("success", pick({ "1", "1", "1", "1", "15" })) + field("type", pick({ "0", "0", "0", "4", "11" })) +
		    field("name", quoted(randomTitle())) + field("tagids", list(6, randomTag)) + field("basic_info", object(info)) + field("release", object(release)) +
		    field("categories", object(field("supported_player_categoryids", pick({ "[2]", "[2,3]", "[1]", "[]" })))) +
		    field("reviews", object(field("summary_filtered", object(field("review_count", number(40)) + field("percent_positive", number(110)))))) +
		    field("assets", object(assets)) + field("screenshots", object(field("all_ages_screenshots", list(2, []
		                                                                                            { return object(field("filename", randomFile())); })))) +
		    field("trailers", object(field("highlights", list(2, [&clip]
		                                                     { return object(clip); })))));
	}

	std::string damaged(std::string text)
	{
		if (oneIn(20))
			text.erase(generator() % text.size(), 1);
		return text;
	}

	template <typename Game>
	std::string describe(const std::vector<Game>& games)
	{
		std::string text;
		for (const Game& game : games)
			for (const std::string& part : { std::to_string(game.appId), std::to_string(game.rating), game.name, game.description, game.developer, game.publisher, game.genre,
			         game.releaseDate, game.players, game.screenshot, game.box, game.logo, game.fanart, game.video })
				text += part + "|";
		return text;
	}

	size_t compareStore()
	{
		const std::string items = damaged(object(field("response", object(field("store_items", list(5, randomStoreGame))))));
		const std::vector<uint32_t> ids{ 1, 3, 2, 5, 9 };
		const std::string games = describe(SteamStore::parseItems(items, ids));
		CHECK(games == describe(OldSteamStore::parseItems(items, ids)), items);

		const std::string search = damaged(object(field("items", list(5, []
		                                                       { return object(field("id", number(9)) + field("type", quoted(pick({ "app", "app", "bundle" }))) + field("name", quoted(randomTitle()))); }))));
		const std::string title = randomTitle();
		const bool keepsOthers = oneIn(2);
		const size_t count = generator() % 5;
		CHECK(SteamStore::parseSearch(search, title, keepsOthers, count) == OldSteamStore::parseSearch(search, title, keepsOthers, count), search);
		CHECK(SteamStore::itemsRequest(ids, "french") == OldSteamStore::itemsRequest(ids, "french"), "request");
		return games.empty() ? 0 : 1;
	}

	size_t compareGrid()
	{
		const std::string images = damaged(object(field("data", list(5, []
		                                                       { return object(field("url", quoted(pick({ "https://cdn2.steamgriddb.com/a.png", "https://cdn2.steamgriddb.com/b.jpg?x=.webp", "https://cdn2.steamgriddb.com/c.webp",
			                                                                            "http://cdn2.steamgriddb.com/d.png", "https://steamgriddb.com/e.png", "https://.steamgriddb.com/f.png", "https://a.steamgriddb.com?g.jpeg", "https://a.steamgriddb.com/h.jpeg" })))
			                                                       + field("width", pick({ "600", "1920", "3840" }))); }))));
		size_t found = 0;
		for (const int kind : { 0, 1, 2 })
		{
			const std::string image = SteamGridDB::parseImage(images, static_cast<SteamGridDB::Kind>(kind));
			CHECK(image == OldSteamGridDB::parseImage(images, static_cast<OldSteamGridDB::Kind>(kind)), images);
			CHECK(SteamGridDB::imagesPath(static_cast<SteamGridDB::Kind>(kind), "game/1") == OldSteamGridDB::imagesPath(static_cast<OldSteamGridDB::Kind>(kind), "game/1"), "path");
			found += image.empty() ? 0 : 1;
		}

		const std::string search = damaged(object(field("data", list(5, []
		                                                      { return object(field("id", number(9)) + field("name", quoted(randomTitle()))); }))));
		const std::string title = randomTitle();
		const bool keepsOthers = oneIn(2);
		const size_t count = generator() % 5;
		const auto games = SteamGridDB::parseSearch(search, title, keepsOthers, count);
		const auto old = OldSteamGridDB::parseSearch(search, title, keepsOthers, count);
		CHECK(games.size() == old.size(), search);
		for (size_t i = 0; i < games.size() && i < old.size(); ++i)
			CHECK(games[i].reference == old[i].reference && games[i].name == old[i].name, search);

		const std::string name = damaged(object(field("data", randomName())));
		CHECK(SteamGridDB::parseGameName(name) == OldSteamGridDB::parseGameName(name), name);
		return found;
	}

	size_t compareTexts()
	{
		const std::string left = randomTitle();
		const std::string right = oneIn(3) ? left + pick({ "Edition", " HD", "2", "" }) : randomTitle();
		const bool isSame = SteamStore::isSameTitle(left, right);
		CHECK(isSame == OldSteamStore::isSameTitle(left, right), left + "/" + right);

		const std::string stem = pick({ "Portal 2", "620", "0", "4294967295", "4294967296", "99999999999", "" });
		const std::string content = pick({ "", " ", "x ", "\n" }) + pick({ "steam://rungameid/", "steam://run/", "-applaunch ", "", "" }) + pick({ "", "620", "13835058055282163712", "4294967296", "6 2" }) +
		    pick({ "", "\n", " \r\n", " -applaunch 7", "steam://rungameid/8" });
		CHECK(SteamStore::appIdFromLauncher(stem, content) == OldSteamStore::appIdFromLauncher(stem, content), content);

		const std::string locale = pick({ "fr", "es", "pt", "zh", "nb", "eu", "e", "", "vi" }) + pick({ "", "_BR", "_MX", "_TW", "_FR.UTF-8", "_", ".UTF-8" });
		CHECK(SteamStore::languageFromLocale(locale) == OldSteamStore::languageFromLocale(locale), locale);
		const std::string key = pick({ "", " ", "\n" }) + pick({ "0123abcd", "a b", "", "\xC3\xA9", "a\r\nX: 1" }) + pick({ "", "\r\n", "\t" });
		CHECK(SteamGridDB::cleanKey(key) == OldSteamGridDB::cleanKey(key), key);
		return isSame ? 1 : 0;
	}

	std::string randomHostile(size_t most, bool allowEmpty = true)
	{
		static const unsigned char pool[] = { 0, 1, '\n', '\r', ' ', '_', '-', '(', ')', '.', '/', ':', '&', '%', '\\', 0xC3, 0xA9, 0xFF, 0x7F, 'a', 'Z', '0' };
		std::string value;
		if (allowEmpty && generator() % 8 == 0)
			return value;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			value.push_back(static_cast<char>(generator() % 3 == 0 ? pool[generator() % (sizeof(pool) / sizeof(pool[0]))] : (generator() & 0xFF)));
		return value;
	}

	std::string randomExtension()
	{
		return pick({ "", ".steam", ".STEAM", ".url", ".desktop", ".sh", ".Steam", "steam", ".bat", ".STeam\0", "\xFF" });
	}

	void addSteamField(void* out, uint8_t id, EsText value) noexcept
	{
		static_cast<std::vector<std::pair<int, std::string>>*>(out)->push_back({ id, text(value) });
	}

	std::string queryTitle(const std::string& nameOverride, const std::string& stem, const std::string& gameName, uint32_t appId, uint32_t& outAppId)
	{
		std::string title;
		es_steam_query(view(nameOverride), view(stem), view(gameName), appId, &outAppId, &title, append);
		return title;
	}

	void addId(void* out, uint32_t id) noexcept
	{
		static_cast<std::vector<uint32_t>*>(out)->push_back(id);
	}

	std::string describeIds(const std::vector<uint32_t>& ids)
	{
		std::string out;
		for (uint32_t id : ids)
			out += std::to_string(id) + ",";
		return out;
	}

	const std::string& localeForRules()
	{
		static const std::vector<std::string> locales = { "", "fr_FR", "en_US", "es_MX", "zh_TW", "pt_BR", "e", "fr", "ÿ", "fr_FR.UTF-8" };
		return locales[generator() % locales.size()];
	}

	void compareSteamRules(const EsGenres* genres)
	{
		// isSupportedPlatform
		for (bool pc : { false, true })
			for (bool moonlight : { false, true })
				CHECK(es_steam_supports_platform(pc, moonlight) == OldSteamRules::supportsPlatform(pc, moonlight), "platforms");

		CHECK(es_steam_launcher_max_size() == OldSteamRules::MAX_LAUNCHER_SIZE, "launcher max size");
		CHECK(es_steam_request_options().verifySsl == OldSteamRules::requestOptions().verifySsl &&
		        es_steam_request_options().acceptCompressed == OldSteamRules::requestOptions().acceptCompressed,
		    "request options");
		CHECK(es_steam_search_count(false) == OldSteamRules::searchCount(false) && es_steam_search_count(true) == OldSteamRules::searchCount(true), "search count");

		for (int i = 0; i < 4000; ++i)
		{
			const std::string extension = i < 200 ? randomExtension() : randomHostile(8);
			const std::string stem = randomHostile(40);
			const std::string content = i % 5 == 0 ? randomHostile(300) : pick({ "", "steam://rungameid/620", "620", "620.steam", " -applaunch 7", "\0" });
			CHECK(es_steam_launcher_supported(view(extension)) == OldSteamRules::isLauncher(extension), extension);
			CHECK(es_steam_launcher_app_id(view(extension), view(stem), view(content)) == OldSteamRules::launcherAppId(extension, stem, content),
			    extension + "|" + stem + "|" + content);

			const std::string nameOverride = i % 4 == 0 ? randomHostile(30) : (i % 3 == 0 ? std::string() : randomHostile(30));
			const std::string gameName = randomHostile(30);
			const uint32_t appId = pick({ "0", "1", "620", "4294967295" }) == std::string("0") ? 0 : (oneIn(3) ? 1 : (oneIn(2) ? 620 : UINT32_MAX));
			uint32_t mineAppId = 0xDEADBEEF;
			const std::string mineTitle = queryTitle(nameOverride, stem, gameName, appId, mineAppId);
			const OldSteamRules::Query old = OldSteamRules::query(nameOverride, stem, gameName, appId);
			CHECK(mineAppId == old.appId && mineTitle == old.title, nameOverride + "|" + stem + "|" + gameName + "|" + std::to_string(appId));

			const std::string title = randomHostile(40);
			std::string mineUrl;
			es_steam_search_url(view(title), &mineUrl, append);
			CHECK(mineUrl == OldSteamRules::searchUrl(title), title);

			const std::string locale = localeForRules();
			std::vector<uint32_t> ids;
			for (size_t count = generator() % 6; count > 0; --count)
				ids.push_back(static_cast<uint32_t>(generator()));
			std::string items;
			es_steam_items_url({ ids.data(), ids.size() }, view(locale), &items, append);
			CHECK(items == OldSteamRules::itemsUrl(ids, locale), describeIds(ids) + "|" + locale);

			const std::string json = damaged(object(field("items", list(3, []
			                                                           { return object(field("id", number(9)) + field("name", quoted(randomTitle())) + field("type", pick({ "app", "app", "bundle" }))); }))));
			const bool isManual = oneIn(2);
			const std::string searchTitle = i % 7 == 0 ? std::string() : randomTitle();
			std::vector<uint32_t> mineIds;
			std::string mineDependency;
			const uint8_t result = es_steam_search_dependencies(view(json), view(searchTitle), isManual, view(locale), &mineIds, addId, &mineDependency, append);
			std::vector<uint32_t> oldIds;
			std::string oldDependency;
			const uint8_t oldResult = OldSteamRules::searchDependencies(json, searchTitle, isManual, locale, oldIds, oldDependency);
			CHECK(result == oldResult && mineIds == oldIds && mineDependency == oldDependency, json + "|" + searchTitle);

			CHECK(es_steam_uses_items_dependency(view(searchTitle)) == OldSteamRules::usesItemsDependency(searchTitle), searchTitle);

			// result_fields with and without the genres file
			EsSteamGame game{};
			std::string parts[8];
			const std::string name = randomHostile(30);
			const std::string description = randomHostile(30);
			const std::string developer = randomHostile(20);
			const std::string publisher = randomHostile(20);
			const std::string genre = i % 3 == 0 ? pick({ "Action", "Action, Platform", "Action / Platform", "Platform / Action", "Unknown", "", " ", "Action  /  Sport" }) : randomHostile(20);
			const std::string release = oneIn(3) ? std::string() : (oneIn(2) ? std::string("20200101T000000") : randomHostile(20));
			const std::string players = oneIn(4) ? std::string() : (oneIn(2) ? std::string("1-4") : randomHostile(10));
			static const float fixedRatings[] = { -1.0f, 0.0f, 0.5f, 1.0f, 0.85f, 0.1234567f };
			const float rating = oneIn(8) ? fixedRatings[generator() % 6] : std::bit_cast<float>(static_cast<uint32_t>(generator()));
			const bool scrapeRatings = oneIn(2);
			game.name = view(name);
			game.description = view(description);
			game.developer = view(developer);
			game.publisher = view(publisher);
			game.genre = view(genre);
			game.releaseDate = view(release);
			game.players = view(players);
			game.rating = rating;
			const bool withGenres = i % 2 == 0;
			std::vector<std::pair<int, std::string>> mineFields;
			es_steam_result_fields(&game, scrapeRatings, withGenres ? genres : nullptr, &mineFields, addSteamField);
			const std::vector<std::pair<int, std::string>> oldFields = OldSteamRules::resultFields(name, description, developer, publisher, genre, release, players,
			    rating, scrapeRatings, withGenres);
			CHECK(mineFields == oldFields, "result fields " + genre + " rating " + std::to_string(rating) + " " + std::to_string(scrapeRatings));
		}
	}

}   // namespace

int main()
{
	std::string genrePath = (std::filesystem::temp_directory_path() / "es-steam-genres-XXXXXX").string();
	const int file = mkstemp(genrePath.data());
	if (file < 0)
		return 1;
	close(file);
	std::ofstream(genrePath) << "<genres><genre><id>1</id><nom_en>Action</nom_en></genre><genre><id>10</id><nom_en>Platform</nom_en><parent>1</parent></genre>"
	                            "<genre><id>2</id><nom_en>Shoot</nom_en></genre><genre><id>20</id><nom_en>Sport</nom_en></genre></genres>";
	Reference::Genres::init(genrePath);
	std::string error;
	EsGenres* genres = es_genres_open(view(genrePath), nullptr, [](void*, const EsGenre*) {}, &error, append);
	std::remove(genrePath.c_str());
	CHECK(genres != nullptr, error);

	size_t games = 0;
	size_t images = 0;
	size_t titles = 0;
	for (int i = 0; i < 20000; ++i)
	{
		games += compareStore();
		images += compareGrid();
		titles += compareTexts();
	}
	compareSteamRules(genres);
	es_genres_close(genres);
	CHECK(games > 4000 && images > 10000 && titles > 1000, "too few results to compare");

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
