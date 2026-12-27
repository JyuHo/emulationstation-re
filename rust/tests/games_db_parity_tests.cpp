// Compares what the scraper of TheGamesDB reads in Rust with the C++ code it replaced (reference/), on made-up answers.
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/GamesDB.h"
#include "scrapers/GamesDBData.h"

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

	std::string id()
	{
		return std::to_string(1 + generator() % 4);
	}

	std::string randomNames(const char* resource)
	{
		std::string entries;
		for (const char* number : { "1", "2", "3" })
			entries += field(number, object(field("id", id()) + field("name", quoted(pick({ "Capcom", "Sega", "", "\\u00c9a" })))));
		return object(field("data", object(field(resource, object(entries)))));
	}

	// The covers always have a side, the other pictures do not
	std::string randomCover()
	{
		return object(field("type", quoted("boxart")) + field("side", quoted(pick({ "front", "back" }))) + field("filename", quoted(pick({ "a.jpg", "b/c.png", "d.jpg" }))));
	}

	std::string randomPicture()
	{
		return object(field("type", quoted(pick({ "boxart", "boxart", "fanart", "clearlogo", "screenshot", "titlescreen" }))) +
		    field("side", pick({ "\"front\"", "\"back\"", "null" })) + field("filename", quoted(pick({ "a.jpg", "b/c.png", "d.jpg" }))));
	}

	std::string randomPictures(std::string (*picture)())
	{
		std::string games;
		for (const char* number : { "1", "2", "3", "4" })
			games += field(number, list(4, picture));
		return object(games);
	}

	std::string randomGame()
	{
		return object(field("id", id()) + field("game_title", quoted(pick({ "Sonic", "\\u00c9t\\u00e9", "" }))) + field("overview", quoted(pick({ "Text.\\r\\nMore.", "" }))) +
		    field("release_date", pick({ "\"1994-03-19\"", "\"\"", "null" })) + field("players", pick({ "1", "2", "null" })) + field("developers", list(3, id)) +
		    field("publishers", list(2, id)) + field("genres", pick({ "null", "[1,2]", "[3]", "[2,2]" })));
	}

	std::string randomPage()
	{
		const std::string boxart = object(field("base_url", object(field("thumb", quoted("https://cdn/thumb/")))) + field("data", randomPictures(randomCover)));
		return object(field("data", object(field("games", list(4, randomGame)))) + field("include", object(field("boxart", boxart))));
	}

	std::string describe(const GamesDB::Game& game, const GamesDB::Medias& medias)
	{
		std::string text = std::to_string(game.id);
		for (const std::string& part : { game.name, game.description, game.releaseDate, game.developer, game.publisher, game.genre, game.players })
			text += "|" + part;
		for (const auto& [type, url] : medias)
			text += "|" + type + "=" + url;
		return text;
	}

	std::string damaged(std::string text)
	{
		if (hasErrors && oneIn(30))
			text.erase(generator() % text.size(), 1);
		return text;
	}

	struct Counts
	{
		size_t games = 0;
		size_t left = 0;
		size_t stopped = 0;
	};

	// A picture without its folder is left out: these answers are compared without their pictures
	bool hasFolders(const std::string& images)
	{
		return images.find(R"("base_url":{"medium":"https://cdn/medium/","large":"https://cdn/large/",)") != std::string::npos;
	}

	bool hasWholePictures(const GamesDB::Medias& medias)
	{
		for (const auto& [type, url] : medias)
			if (url.empty() || url.back() == '/')
				return false;
		return true;
	}

	void readNames(GamesDB::Names& names, OldGamesDB::Names& old, Counts& counts)
	{
		const char* const resources[] = { "developers", "publishers", "genres" };
		std::unordered_map<int, std::string>* const lists[] = { &old.developers, &old.publishers, &old.genres };
		for (int kind = 0; kind < 3; ++kind)
		{
			const std::string json = damaged(randomNames(resources[kind]));
			std::string error;
			const bool isRead = names.read(static_cast<GamesDB::Kind>(kind), json, error);
			try
			{
				CHECK(isRead == (OldGamesDB::loadResource(*lists[kind], resources[kind], json) == 0) && isRead == error.empty(), json);
			}
			catch (std::logic_error&)
			{
				++counts.stopped;
				CHECK(!isRead, json);
			}
		}
	}

	void compare(Counts& counts)
	{
		hasErrors = oneIn(2);
		GamesDB::Names names;
		OldGamesDB::Names oldNames;
		readNames(names, oldNames, counts);

		const std::string page = damaged(randomPage());
		const std::string images = damaged(object(field("data", object(field("base_url", object(field("medium", quoted("https://cdn/medium/")) + field("large", quoted("https://cdn/large/")))) +
		                                                           field("images", randomPictures(randomPicture))))));
		std::string error;
		const bool isRight = GamesDB::checkGames(page, error) == GamesDB::Answer::Right;
		const auto games = isRight ? GamesDB::parseGames(page, names) : std::vector<GamesDB::Game>();
		const auto ids = GamesDB::parseIds(page);

		try
		{
			CHECK(ids == OldGamesDB::ids(page), page);
			bool wrong = false;
			const auto old = OldGamesDB::process(page, images, oldNames, wrong);
			CHECK(wrong ? games.size() >= old.size() : games.size() == old.size(), page);
			if (wrong || games.size() != old.size())
			{
				++counts.left;
				return;
			}

			for (size_t i = 0; i < old.size(); ++i)
			{
				if (!hasFolders(images) || !hasWholePictures(old[i].second))
				{
					CHECK(describe(games[i], {}) == describe(old[i].first, {}), page);
					continue;
				}

				GamesDB::Medias medias;
				if (!games[i].boxart.empty())
					medias["boxart"] = games[i].boxart;
				GamesDB::parseImages(images, games[i].id, medias);
				CHECK(describe(games[i], medias) == describe(old[i].first, old[i].second), page + "\n" + images);
				++counts.games;
			}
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
	for (int i = 0; i < 20000; ++i)
		compare(counts);

	std::printf("%zu games compared, %zu pages with a game left out, %zu answers that could stop the program\n", counts.games, counts.left, counts.stopped);
	CHECK(counts.games > 8000, "too few games to compare");

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
