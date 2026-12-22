// Unit tests of the SteamGridDB scraper: the key, the requests and the answers of the API.
// Built with -DES_TESTS=ON, run with ctest.

#include "scrapers/SteamGridDBData.h"

#include <cstdio>
#include <string>

using SteamGridDB::Kind;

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

	void testKey()
	{
		CHECK(SteamGridDB::cleanKey(" 0123abcd\n") == "0123abcd");
		CHECK(SteamGridDB::cleanKey(" \n").empty());
		CHECK(SteamGridDB::cleanKey("abc\r\nX-Header: 1").empty());
	}

	void testPaths()
	{
		CHECK(SteamGridDB::imagesPath(Kind::Box, "steam/620").find("grids/steam/620?") == 0);
		CHECK(SteamGridDB::imagesPath(Kind::Logo, "game/12").find("logos/game/12?") == 0);
		CHECK(SteamGridDB::imagesPath(Kind::FanArt, "game/12").find("heroes/game/12?") == 0);
		for (const Kind kind : { Kind::Box, Kind::Logo, Kind::FanArt })
			CHECK(SteamGridDB::imagesPath(kind, "game/12").find("nsfw=false") != std::string::npos);
	}

	void testImages()
	{
		const std::string json = R"({"success":true,"data":[
			{"url":"https://example.com/grid/a.png","width":600},
			{"url":"https://cdn2.steamgriddb.com.example.com/grid/a.png","width":600},
			{"url":"http://cdn2.steamgriddb.com/grid/a.png","width":600},
			{"url":"https://cdn2.steamgriddb.com/grid/a.webp","width":600},
			{"url":"https://cdn2.steamgriddb.com/hero/large.png","width":3840},
			{"url":"https://cdn2.steamgriddb.com/hero/small.jpg","width":1920}]})";
		CHECK(SteamGridDB::parseImage(json, Kind::Box) == "https://cdn2.steamgriddb.com/hero/large.png");
		CHECK(SteamGridDB::parseImage(json, Kind::FanArt) == "https://cdn2.steamgriddb.com/hero/small.jpg");

		const std::string large = R"({"data":[{"url":"https://cdn2.steamgriddb.com/hero/large.png","width":3840}]})";
		CHECK(SteamGridDB::parseImage(large, Kind::FanArt) == "https://cdn2.steamgriddb.com/hero/large.png");

		for (const char* bad : { "", "[]", "{", R"({"success":true,"data":[]})", R"({"data":[1,{"url":2}]})", R"({"success":false,"errors":["x"]})" })
			CHECK(SteamGridDB::parseImage(bad, Kind::Box).empty());
	}

	void testGames()
	{
		CHECK(SteamGridDB::parseGameName(R"({"success":true,"data":{"id":1,"name":"Portal 2"}})") == "Portal 2");
		CHECK(SteamGridDB::parseGameName("{}").empty());

		const std::string json = R"({"success":true,"data":[
			{"id":1,"name":"Portal Knights"},{"id":2,"name":"Portal"},{"name":"No id"},{"id":3,"name":"Portal II"}]})";

		const auto one = SteamGridDB::parseSearch(json, "portal 2", false, 1);
		CHECK(one.size() == 1 && one[0].reference == "game/3" && one[0].name == "Portal II");
		CHECK(SteamGridDB::parseSearch(json, "Half-Life", false, 1).empty());

		const auto all = SteamGridDB::parseSearch(json, "Portal", true, 5);
		CHECK(all.size() == 3 && all[0].reference == "game/2" && all[1].reference == "game/1");
		CHECK(SteamGridDB::parseSearch(json, "Portal", true, 2).size() == 2);
		CHECK(SteamGridDB::parseSearch("nothing", "Portal", true, 5).empty());
	}
}   // namespace

int main()
{
	testKey();
	testPaths();
	testImages();
	testGames();

	if (failures == 0)
		std::printf("SteamGridDB tests passed\n");

	return failures == 0 ? 0 : 1;
}
