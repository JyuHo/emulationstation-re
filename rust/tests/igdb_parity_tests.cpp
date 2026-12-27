// Compares what the scraper of IGDB reads in Rust with the C++ code it replaced (reference/), on made-up answers.
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/IGDB.h"
#include "scrapers/IGDBData.h"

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

	std::string randomName()
	{
		return quoted(pick({ "Capcom", "\\u00c9t\\u00e9", "", "Text.\\r\\nMore." }));
	}

	std::string randomCompany()
	{
		return object(field("company", object(field("name", randomName()))) + field("developer", pick({ "true", "false" })) + field("publisher", pick({ "true", "false" })));
	}

	std::string randomPicture()
	{
		return object(oneIn(4) ? "" : field("image_id", quoted("co" + std::to_string(generator() % 1000))));
	}

	std::string randomGame()
	{
		std::string fields = field("name", randomName()) + field("summary", randomName()) + field("involved_companies", list(4, randomCompany));
		if (!oneIn(4))
			fields += field("cover", randomPicture()) + field("screenshots", list(3, randomPicture)) + field("artworks", list(3, randomPicture));
		return object(fields);
	}

	std::string describe(const IGDB::Game& game)
	{
		std::string text;
		for (const std::string& part : { game.name, game.description, game.developer, game.publisher, game.cover, game.screenshot, game.fanart })
			text += part + "|";
		return text;
	}

	struct Counts
	{
		size_t games = 0;
		size_t pictures = 0;
		size_t stopped = 0;
	};

	void compareGames(Counts& counts)
	{
		const std::string page = damaged(list(4, randomGame));
		std::string error;
		const bool isRight = IGDB::checkGames(page, error) == IGDB::Answer::Right;
		const auto games = isRight ? IGDB::parseGames(page) : std::vector<IGDB::Game>();

		const auto old = OldIGDB::process(page);
		CHECK(games.size() == old.size(), page);
		for (size_t i = 0; i < games.size() && i < old.size(); ++i)
		{
			CHECK(describe(games[i]) == describe(old[i]), page);
			++counts.games;
			counts.pictures += games[i].screenshot.empty() ? 0 : 1;
		}
	}

	void compare(Counts& counts)
	{
		hasErrors = oneIn(2);
		try
		{
			compareGames(counts);
			const std::string token = damaged(object(field("access_token", quoted("0123abcd"))));
			CHECK(IGDB::parseToken(token) == OldIGDB::token(token), token);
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

	std::printf("%zu games and %zu screenshots compared, %zu answers that could stop the program\n", counts.games, counts.pictures, counts.stopped);
	CHECK(counts.games > 5000 && counts.pictures > 5000, "too few games to compare");

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
