// Unit tests of the Steam scraper: launcher ids, title comparison and the store answers.
// Built with -DES_TESTS=ON, run with ctest.

#include "scrapers/SteamStoreData.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, const char* file, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", file, line, expression);
			++failures;
		}
	}

#define CHECK(x) check((x), #x, __FILE__, __LINE__)

	void testLauncherIds()
	{
		using SteamStore::appIdFromLauncher;
		CHECK(appIdFromLauncher("1245620", "") == 1245620);
		CHECK(appIdFromLauncher("Portal 2", "620\n") == 620);
		CHECK(appIdFromLauncher("Portal 2", "steam://rungameid/620") == 620);
		CHECK(appIdFromLauncher("Portal 2", "[Desktop Entry]\nExec=steam steam://rungameid/620\nIcon=x") == 620);
		CHECK(appIdFromLauncher("Portal 2", "#!/bin/sh\nsteam -applaunch 620 -novid\n") == 620);
		// a non-Steam shortcut has a 64-bit id
		CHECK(appIdFromLauncher("Other", "steam://rungameid/13835058055282163712") == 0);
		CHECK(appIdFromLauncher("99999999999", "") == 0);
		CHECK(appIdFromLauncher("Portal 2", "") == 0);
		CHECK(appIdFromLauncher("", " \n") == 0);
	}

	void testLanguages()
	{
		CHECK(SteamStore::languageFromLocale("fr_FR") == "french");
		CHECK(SteamStore::languageFromLocale("fr") == "french");
		CHECK(SteamStore::languageFromLocale("pt_BR") == "brazilian");
		CHECK(SteamStore::languageFromLocale("pt_PT") == "portuguese");
		CHECK(SteamStore::languageFromLocale("eu_ES") == "english");
		CHECK(SteamStore::languageFromLocale("") == "english");
	}

	void testTitles()
	{
		using SteamStore::isSameTitle;
		CHECK(isSameTitle("The Witcher 3 Wild Hunt", "The Witcher\xC2\xAE 3: Wild Hunt \xE2\x80\x94 Remastered"));
		CHECK(isSameTitle("Final Fantasy VII", "FINAL FANTASY 7"));
		CHECK(isSameTitle("Baldur's Gate 3", "Baldurs Gate III"));
		CHECK(isSameTitle("Ori & the Blind Forest", "Ori and the Blind Forest: Definitive Edition"));
		CHECK(isSameTitle("Ultimate", "Ultimate"));
		CHECK(!isSameTitle("Portal", "Portal 2"));
		CHECK(!isSameTitle("Portal 2", "Portal 2 Soundtrack"));
		CHECK(!isSameTitle("The Witcher 3 Wild Hunt", "The Witcher 3: Wild Hunt - Blood and Wine"));
		CHECK(!isSameTitle("", ""));
	}

	void testSearch()
	{
		const std::string json = R"({"total":5,"items":[
			{"type":"app","name":"Portal 2 Soundtrack","id":323180},
			{"type":"bundle","name":"Portal 2","id":1},
			{"type":"app","name":"Portal 2","id":620},
			{"type":"app","name":"No id"},
			{"type":"app","name":"Portal","id":400}]})";

		CHECK(SteamStore::parseSearch(json, "portal 2", false, 1) == std::vector<uint32_t>({ 620 }));
		CHECK(SteamStore::parseSearch(json, "portal 2", true, 8) == std::vector<uint32_t>({ 620, 323180, 400 }));
		CHECK(SteamStore::parseSearch(json, "portal 2", true, 2).size() == 2);
		CHECK(SteamStore::parseSearch(json, "Another Game", false, 1).empty());
		for (const char* bad : { "", "null", "[]", "{\"items\":7}", "<html>", "{\"items\":[3,null]}" })
			CHECK(SteamStore::parseSearch(bad, "Portal 2", true, 8).empty());
	}

	// Shape of a real answer, with invented values.
	const char* const ITEMS = R"({"response":{"store_items":[
		{"appid":20,"success":1,"type":0,"name":"Second"},
		{"appid":30,"success":1,"type":4,"name":"Some DLC"},
		{"appid":40,"success":15},
		{"appid":10,"success":1,"type":0,"name":"First\u2122 Game","tagids":[1695,29482,4231,122,19],
		 "categories":{"supported_player_categoryids":[2]},
		 "basic_info":{"short_description":"One.\r\nTwo.","developers":[{"name":"Dev A"},{"name":"Dev B"}],"publishers":[{"name":"Pub"}]},
		 "release":{"steam_release_date":1645744078,"original_release_date":0},
		 "reviews":{"summary_filtered":{"review_count":500,"percent_positive":93}},
		 "assets":{"asset_url_format":"steam/apps/10/${FILENAME}?t=5","library_capsule":"small.jpg","library_capsule_2x":"abc/big_2x.jpg","library_hero":"../../evil.jpg"},
		 "screenshots":{"all_ages_screenshots":[{"filename":"steam/apps/10/ss_1.jpg?t=5"},{"filename":"steam/apps/10/ss_2.jpg?t=5"}]},
		 "trailers":{"highlights":[{"microtrailer":[{"filename":"10/a/micro.webm","type":"video/webm"},{"filename":"10/a/micro.mp4","type":"video/mp4"}]}]}}
	]}})";

	void testItems()
	{
		const auto games = SteamStore::parseItems(ITEMS, { 10, 20, 30, 40, 50 });
		CHECK(games.size() == 2);
		if (games.size() != 2)
			return;

		const auto& game = games[0];
		CHECK(game.appId == 10 && game.name == "First Game");
		CHECK(game.description == "One.\nTwo.");
		CHECK(game.developer == "Dev A, Dev B" && game.publisher == "Pub");
		CHECK(game.genre == "Action RPG, Role Playing Game");
		CHECK(game.releaseDate == "20220224T000000");
		CHECK(game.players == "1" && std::fabs(game.rating - 0.93f) < 0.001f);
		CHECK(game.box == "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/10/abc/big_2x.jpg?t=5");
		CHECK(game.logo == "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/10/logo.png");
		CHECK(game.screenshot == "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/10/ss_1.1920x1080.jpg?t=5");
		CHECK(game.video == "https://video.akamai.steamstatic.com/store_trailers/10/a/micro.mp4");
		CHECK(game.fanart.empty());   // the path tries to leave its folder

		// nothing but a name: every other field stays empty
		CHECK(games[1].name == "Second" && games[1].genre.empty() && games[1].releaseDate.empty() && games[1].players.empty());
		CHECK(games[1].box.empty() && games[1].screenshot.empty() && games[1].video.empty() && games[1].rating < 0);
	}

	void testBadItems()
	{
		for (const char* bad : { "", "[]", "{\"response\":[]}", "{\"response\":{\"store_items\":[7,null,{\"appid\":\"10\"}]}}" })
			CHECK(SteamStore::parseItems(bad, { 10 }).empty());

		const auto games = SteamStore::parseItems(R"({"response":{"store_items":[{"appid":10,"success":1,"name":"Odd","tagids":{},"release":4,
			"reviews":{"summary_filtered":[]},"assets":"x","screenshots":{"all_ages_screenshots":[null]},"trailers":{"highlights":[1]},
			"basic_info":{"developers":[null,{"name":3}]},"categories":[]}]}})",
		    { 10 });
		CHECK(games.size() == 1 && games[0].developer.empty() && games[0].video.empty());
	}
}   // namespace

int main()
{
	testLauncherIds();
	testLanguages();
	testTitles();
	testSearch();
	testItems();
	testBadItems();

	CHECK(SteamStore::itemsRequest({ 10, 20 }, "french").find("[{\"appid\":10},{\"appid\":20}],\"context\":{\"language\":\"french\"") != std::string::npos);

	if (failures == 0)
		std::printf("steam store tests: OK\n");

	return failures == 0 ? 0 : 1;
}
