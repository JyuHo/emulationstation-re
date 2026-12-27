// Compares what the scraper of ArcadeDB reads in Rust with the C++ code it replaced (reference/), on made-up answers.
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/ArcadeDB.h"
#include "scrapers/ArcadeDBData.h"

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

	std::string randomGame()
	{
		std::string fields = field("title", quoted(pick({ "Street Fighter II", "\\u00c9t\\u00e9", "" }))) + field("players", pick({ "1", "2", "4", "\"2\"", "null" }));
		for (const char* name : { "short_title", "history", "year", "manufacturer", "genre" })
			if (!oneIn(3))
				fields += field(name, quoted(pick({ "1991", "Text.\\r\\nMore.", "", "\\u30ab" })));
		for (const char* name : { "url_image_ingame", "url_image_title", "url_image_flyer", "url_image_marquee", "url_video_shortplay", "url_video_shortplay_hd" })
			if (!oneIn(3))
				fields += field(name, oneIn(5) ? "\"\"" : quoted("https://adb/" + std::to_string(generator() % 1000)));
		return object(fields);
	}

	std::string describe(const ArcadeDB::Game& game)
	{
		std::string text;
		for (const std::string& part : { game.name, game.description, game.year, game.manufacturer, game.genre, game.players })
			text += part + "|";
		return text;
	}

	const std::vector<std::string> SOURCES = { "ss", "mixrbv", "mixrbv1", "mixrbv2", "sstitle", "box-2D", "box-3D", "wheel", "wheel-hd", "marquee", "video", "", "other" };

	struct Counts
	{
		size_t games = 0;
		size_t medias = 0;
		size_t stopped = 0;
	};

	void compareGames(Counts& counts)
	{
		const std::string page = damaged(object(field("release", pick({ "4", "4", "5", "3" })) + field("result", list(3, randomGame))));
		const bool prefersShortNames = oneIn(2);
		std::string error;
		const bool isRight = ArcadeDB::checkGames(page, error) == ArcadeDB::Answer::Right;
		const auto games = isRight ? ArcadeDB::parseGames(page, prefersShortNames) : std::vector<ArcadeDB::Game>();

		const auto old = OldArcadeDB::process(page, prefersShortNames, SOURCES);
		CHECK(games.size() == old.size(), page);
		for (size_t i = 0; i < games.size() && i < old.size(); ++i)
		{
			CHECK(describe(games[i]) == describe(old[i].game), page);
			++counts.games;
			for (size_t source = 0; source < SOURCES.size(); ++source)
			{
				const std::string media = ArcadeDB::findMedia(games[i], SOURCES[source]);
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
