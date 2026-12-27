// Compares the order of the games found in Rust (es_game_order) with the C++ comparisons it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldFileSorts.h"

#include "GameVersions.h"
#include "Paths.h"
#include "Settings.h"
#include "utils/RustText.h"

#include <chrono>
#include <cstdio>
#include <random>

// What the fields of the games need from the rest of ES
bool Settings::_ClockMode12 = false;
bool Settings::_UseFileCache = false;
bool Settings::_PreloadMedias = false;
Settings::Settings() {}

Settings* Settings::getInstance()
{
	static Settings instance;
	return &instance;
}

std::string Settings::getString(const std::string&)
{
	return "";
}

bool Settings::getBool(const std::string&)
{
	return false;
}

Paths* Paths::_instance = nullptr;
Paths::Paths() {}

std::string& Paths::getHomePath()
{
	static std::string home = "/home/me";
	return home;
}

void GameVersions::invalidate() {}

namespace
{
	using OldFileSorts::OldGame;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261224);   // always the same data, so a failure can be reproduced

	const std::string& pick(const std::vector<std::string>& list)
	{
		return list[generator() % list.size()];
	}

	std::vector<OldGame> randomGames(size_t count, bool hasFolders, bool hasSameSystems = false)
	{
		static const std::vector<std::string> names = { "", "a", "A", "b", "the zoo", "The  Zoo", "THE", " a boy", "An Apple", "Another", "zoo", "\xC3\x89t\xC3\xA9", "\xC3\xA9T\xC3\x89", "ete",
			"\xE9\x92\xA2", "\xD0\x96", "\xD0\xB6", "\xFF", "game 1", "game 10", "game 2", "a\tb", "the\nb" };
		static const std::vector<std::string> numbers = { "", "0", "1", "2", "10", "1-4", "-1", " 3", "+4", "x", "0.5", "0.55", "0.500", "1,5", "1e1" };
		static const std::vector<std::string> dates = { "", "0", "not-a-date-time", "19940321T000000", "19940322T000000", "19941201T000000", "19950101T000000", "199", "20200101T101010" };

		std::vector<OldGame> games(count);
		for (OldGame& game : games)
		{
			game.name = pick(names);
			game.system = pick({ "snes", hasSameSystems ? "SNES" : "Saturn", "nes", "", "megadrive" });
			game.created = pick(dates);
			game.isFolder = hasFolders && generator() % 4 == 0;
			game.isFavorite = generator() % 3 == 0;
			game.score = static_cast<int>(generator() % 4);
			game.metadata = MetaDataList(game.isFolder ? FOLDER_METADATA : GAME_METADATA);
			if (generator() % 4 == 0)
				game.metadata.set(MetaDataId::SortName, pick(names));
			for (const MetaDataId id : { MetaDataId::Genre, MetaDataId::Developer, MetaDataId::Publisher })
				game.metadata.set(id, pick(names));
			for (const MetaDataId id : { MetaDataId::Rating, MetaDataId::PlayCount, MetaDataId::Players, MetaDataId::GameTime })
				game.metadata.set(id, pick(numbers));
			for (const MetaDataId id : { MetaDataId::LastPlayed, MetaDataId::ReleaseDate })
				game.metadata.set(id, pick(dates));
		}
		return games;
	}

	std::vector<const OldGame*> sorted(const std::vector<OldGame>& games, unsigned int sort, bool favoritesFirst, bool foldersFirst, bool byScore)
	{
		std::vector<EsSortedGame> items;
		for (const OldGame& game : games)
			items.push_back({ game.metadata.fields(), view(game.name), view(game.system), view(game.created), game.isFolder, game.isFavorite, game.score });

		std::vector<EsText> articles;
		if (OldFileSorts::ignoresArticles)
			articles = { view("A"), view("AN"), view("THE") };
		const EsSortRules rules{ favoritesFirst, foldersFirst, byScore, { articles.data(), articles.size() } };
		std::vector<uint32_t> places(games.size());
		es_game_order({ items.data(), items.size() }, sort, &rules, places.data());

		std::vector<const OldGame*> result;
		for (const uint32_t place : places)
			result.push_back(&games[place]);
		return result;
	}

	std::vector<const OldGame*> pointers(const std::vector<OldGame>& games)
	{
		std::vector<const OldGame*> result;
		for (const OldGame& game : games)
			result.push_back(&game);
		return result;
	}

	void compare(const std::vector<OldGame>& games, unsigned int sort, bool favoritesFirst, bool foldersFirst, bool byScore)
	{
		std::vector<const OldGame*> old = pointers(games);
		if (byScore)
			OldFileSorts::sortByScore(old, sort);
		else
			OldFileSorts::sort(old, sort, favoritesFirst, foldersFirst);

		const std::vector<const OldGame*> now = sorted(games, sort, favoritesFirst, foldersFirst, byScore);
		if (old == now || ++failures > 5)
			return;
		printf("FAILED sort %u, favorites %d, folders %d, score %d, articles %d\n", sort, favoritesFirst, foldersFirst, byScore, OldFileSorts::ignoresArticles);
		for (size_t i = 0; i < old.size(); i++)
			printf("  %zd %zd\n", old[i] - games.data(), now[i] - games.data());
	}

	void testOrders()
	{
		constexpr unsigned int SORTS = 2 * std::size(OldFileSorts::COMPARISONS);
		for (int i = 0; i < 1500; i++)
		{
			// With SNES and snes, the old sorts by system and year contradicted themselves
			const bool hasSameSystems = i % 4 < 2;
			const std::vector<OldGame> games = randomGames(generator() % 40, i % 2, hasSameSystems);
			for (unsigned int sort = 0; sort < (hasSameSystems ? 24 : SORTS); sort++)
			{
				OldFileSorts::ignoresArticles = generator() % 2;
				// The old comparison found any played game equal to any folder: mixed, their order made no sense
				const bool isPlayed = sort / 2 == 2 || sort / 2 == 11;
				const bool foldersFirst = generator() % 2 || (isPlayed && i % 2);
				compare(games, sort, generator() % 2, foldersFirst, false);
				if (!isPlayed || i % 2 == 0)
					compare(games, sort, false, false, true);
			}
		}
	}

	void measure()
	{
		using Clock = std::chrono::steady_clock;
		OldFileSorts::ignoresArticles = true;
		const std::vector<OldGame> games = randomGames(10000, false);
		for (const unsigned int sort : { 0U, 2U, 25U })
		{
			std::vector<const OldGame*> old = pointers(games);
			const auto start = Clock::now();
			OldFileSorts::sort(old, sort, true, true);
			const auto middle = Clock::now();
			const auto now = sorted(games, sort, true, true, false);
			const auto end = Clock::now();
			using Milliseconds = std::chrono::duration<double, std::milli>;
			printf("10000 games, sort %u: old %.1f ms, new %.1f ms\n", sort, Milliseconds(middle - start).count(), Milliseconds(end - middle).count());
		}
	}
}   // namespace

int main()
{
	MetaDataList::initMetadata();
	testOrders();
	measure();
	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
