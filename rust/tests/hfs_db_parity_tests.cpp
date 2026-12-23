// Compares what the scraper of HfsDB reads in Rust with the C++ code it replaced (reference/), on made-up answers.
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/HfsDB.h"
#include "scrapers/HfsDBData.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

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

	// Half of the answers have wrong parts
	bool hasErrors = false;

	// The value of a field: a right one most of the time
	std::string field(const char* name, const std::string& value)
	{
		if (hasErrors && oneIn(25))
			return "";
		return std::string("\"") + name + "\":" + (hasErrors && oneIn(40) ? pick({ "null", "7", "\"x\"", "[]", "{}", "[null]", "[{}]", "true", "-1", "1.5", "5000000000" }) : value) + ",";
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

	std::string damaged(std::string text)
	{
		if (hasErrors && oneIn(30))
			text.erase(generator() % text.size(), 1);
		return text;
	}

	std::string detail(const std::string& name, const std::string& value)
	{
		return object(field("name", quoted(name)) + field("value", quoted(value)));
	}

	std::string randomDetail()
	{
		return detail(pick({ "genre", "players", "editor", "developer", "manufacturer", "system", "other" }),
		    pick({ "Action", "2 joueurs", "1 joueur", "+ de 4 joueurs", "", "\\u00c9diteur" }));
	}

	std::string randomMedia()
	{
		const std::string type = pick({ "screenshot", "screenshot", "cover2d", "cover2d", "cover3d", "artwork", "logo", "wheel", "video", "manual", "wallpaper" });
		const std::string kind = pick({ "in game", "title", "front", "back", "Flyer", "Marquee", "" });
		const auto detailOfMedia = [&type]
		{ return detail(type + pick({ "type", "type", "size" }), pick({ "in game", "title", "front", "back", "Flyer", "Marquee" })); };
		return object(field("type", quoted(type)) + field("file", quoted("https://cdn/" + std::to_string(generator() % 1000) + ".png")) +
		    (oneIn(2) ? field("description", quoted(kind)) : "") + (oneIn(2) ? field("metadata", list(2, detailOfMedia)) : ""));
	}

	std::string randomGame()
	{
		std::string fields = field("system", object(field("id", pick({ "29794", "7", "0", "-3" })))) + field("metadata", list(5, randomDetail)) + field("medias", list(8, randomMedia));
		for (const char* name : { "name_fr", "name_en", "description_fr", "description_en" })
			if (!oneIn(3))
				fields += field(name, quoted(pick({ "Sonic", "\\u00c9t\\u00e9", "", "Text.\\r\\nMore." })));
		for (const char* name : { "released_at_WORLD", "released_at_US", "released_at_PAL", "released_at_JPN" })
			if (oneIn(2))
				fields += field(name, pick({ "null", "\"1994-03-19T00:00:00\"", "\"\"" }));
		return object(fields);
	}

	std::string describe(const HfsDB::Game& game)
	{
		std::string text = std::to_string(game.system);
		for (const std::string& part : { game.name, game.description, game.developer, game.publisher, game.genre, game.players })
			text += "|" + part;
		for (const std::string& date : game.releaseDates)
			text += "|" + date;
		return text;
	}

	const std::vector<std::string> SOURCES = { "ss", "mixrbv", "mixrbv1", "mixrbv2", "sstitle", "box-2D", "box-3D", "wheel", "wheel-hd", "marquee", "video", "manual",
		"fanart", "box-2D-back", "", "other" };

	struct Counts
	{
		size_t games = 0;
		size_t medias = 0;
		size_t stopped = 0;
	};

	void compareGames(Counts& counts)
	{
		const std::string page = damaged(object(field("count", pick({ "3", "3", "3", "0" })) + field("results", list(3, randomGame))));
		const std::string language = pick({ "fr", "en", "de" });
		std::string error;
		const bool isRight = HfsDB::checkGames(page, error) == HfsDB::Answer::Right;
		const auto games = isRight ? HfsDB::parseGames(page, language) : std::vector<HfsDB::Game>();

		const auto old = OldHfsDB::process(page, language, SOURCES);
		CHECK(games.size() == old.size(), page);
		for (size_t i = 0; i < games.size() && i < old.size(); ++i)
		{
			CHECK(describe(games[i]) == describe(old[i].game), page);
			++counts.games;
			for (size_t source = 0; source < SOURCES.size(); ++source)
			{
				const std::string media = HfsDB::findMedia(games[i], SOURCES[source]);
				CHECK(media == old[i].medias[source], SOURCES[source] + " " + page);
				counts.medias += media.empty() ? 0 : 1;
			}
		}
	}

	void compare(Counts& counts)
	{
		hasErrors = oneIn(2);
		try
		{
			compareGames(counts);
			const std::string token = damaged(object(field("token", quoted("0123abcd"))));
			CHECK(HfsDB::parseToken(token) == OldHfsDB::token(token), token);
		}
		catch (std::logic_error&)
		{
			++counts.stopped;
		}
	}
}   // namespace

int main()
{
	Counts counts;
	for (int i = 0; i < 10000; ++i)
		compare(counts);

	std::printf("%zu games and %zu medias compared, %zu answers that could stop the program\n", counts.games, counts.medias, counts.stopped);
	CHECK(counts.games > 5000 && counts.medias > 20000, "too few games to compare");

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
