// Compares what is computed for the collections of games in Rust with the C++ code it replaced (reference/). Built with
// -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldCollections.h"

#include "GameVersions.h"
#include "Paths.h"
#include "Settings.h"
#include "utils/RustText.h"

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
	using OldFilters::OldGame;
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261224);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	const std::string& pick(const std::vector<std::string>& list)
	{
		return list[below(list.size())];
	}

	void check(const std::string& old, const std::string& now, const std::string& what)
	{
		if (old != now && ++failures <= 10)
			printf("FAILED %s\n--- old\n%s\n--- new\n%s\n", what.c_str(), old.c_str(), now.c_str());
	}

	std::string joined(const std::vector<std::string>& items)
	{
		std::string result;
		for (const std::string& item : items)
			result += "[" + item + "]";
		return result;
	}

	void readGenres(const std::string& path)
	{
		std::string error;
		OldFilters::genreNames = es_genres_open(view(path), nullptr, [](void*, const EsGenre* genre)
		    { OldFilters::genres[genre->id] = { genre->parentId, Utils::RustText::text(genre->nameEn) }; }, &error, Utils::RustText::append);
		check("", error, path);
	}

	OldGame randomGame()
	{
		static const std::vector<std::string> numbers = { "", "0", "00", "0.5", "0.75", "1", "2", "3", "10", "-1", "x", "1-4", "2+", "-3", "0-2", "0-4", "4-2", "3-5" };
		static const std::vector<std::string> words = { "", "Sega", "SEGA", "Nintendo", "None", "Various" };
		OldGame game;
		for (const MetaDataId id : { MetaDataId::PlayCount, MetaDataId::Players, MetaDataId::Rating })
			game.metadata.set(id, pick(numbers));
		for (const MetaDataId id : { MetaDataId::Developer, MetaDataId::Genre })
			game.metadata.set(id, pick(words));
		game.metadata.set(MetaDataId::Favorite, pick({ "true", "false", "" }));
		game.metadata.set(MetaDataId::ArcadeSystemName, pick({ "cps1", "cps2", "" }));
		game.metadata.set(MetaDataId::ReleaseDate, pick({ "", "19940321T000000", "20200101T000000", "Z" }));
		std::string genres;
		for (size_t i = below(4); i > 0; i--)
			genres += (genres.empty() ? "" : ",") + std::to_string(std::next(OldFilters::genres.begin(), below(OldFilters::genres.size()))->first);
		game.metadata.set(MetaDataId::GenreIds, genres);
		for (int i = 0; i <= static_cast<int>(EsGameTrait::AnyMedia); i++)
			if (below(2))
				game.traits.insert(static_cast<EsGameTrait>(i));
		return game;
	}

	void testAutomaticCollections(int count)
	{
		std::vector<int> types = { 999, 1000, 1005, 9999, 20000, 10000 };
		for (int type = 0; type <= OldCollections::CUSTOM_COLLECTION; type++)
			types.push_back(type);
		for (const auto& [id, genre] : OldFilters::genres)
			types.push_back(10000 + id);

		const auto has = [](const void* game, EsGameTrait what)
		{ return static_cast<const OldGame*>(game)->has(what); };
		std::vector<int> found(types.size());
		for (int i = 0; i < count; i++)
		{
			const OldGame game = randomGame();
			for (size_t type = 0; type < types.size(); type++)
				for (const bool isArcade : { false, true })
				{
					const bool isIn = OldCollections::includes(types[type], "cps1", &game, isArcade);
					found[type] += isIn;
					check(isIn ? "in" : "out", es_collection_has(types[type], view("cps1"), game.metadata.fields(), isArcade, OldFilters::genreNames, &game, has) ? "in" : "out", "game " + std::to_string(i) + ", collection " + std::to_string(types[type]));
				}
		}
		printf("%zu collections, %zu without any game\n", types.size(), static_cast<size_t>(std::ranges::count(found, 0)));
	}

	void testNames(int count)
	{
		for (const auto& [id, genre] : OldFilters::genres)
		{
			std::string name;
			es_collection_genre_name(view(genre.name), &name, Utils::RustText::append);
			check(OldCollections::genreName(genre.name), name, genre.name);
		}

		static const std::vector<std::string> names = { "Mine", "my/games", "\xC3\xA9", "", "New Collection", "A (1)", "a_b [c]" };
		for (int i = 0; i < count; i++)
		{
			// From 10 the old code damaged the name
			const std::string& wanted = pick(names);
			std::vector<std::string> used;
			for (size_t copies = below(9); copies > 0; copies--)
			{
				const std::string name = OldCollections::getValidNewCollectionName(pick(names), used);
				if (below(5))
					used.push_back(name);
			}
			std::vector<EsText> texts;
			for (const std::string& name : used)
				texts.push_back(view(name));
			std::string name;
			es_collection_new_name(view(wanted), { texts.data(), texts.size() }, &name, Utils::RustText::append);
			check(OldCollections::getValidNewCollectionName(wanted, used), name, "new name of " + wanted + ", used " + joined(used));
		}

		for (const std::string file : { "custom-Mine.cfg", "custom-.cfg", "custom-a.cfg.cfg", "custom-.xcc", "custom-a.xcc", "Dynamic.xcc", "a.b.xcc", ".xcc", "notes.txt", "custom-a.CFG", "custom-cfg", "" })
			check(OldCollections::nameOfFile(file), text(es_collection_name_of_file(view(file))), "file " + file);
	}

	void testFiles(int count)
	{
		static const std::vector<std::string> parts = { "\n", "\r\n", "\n\n", "0", "#", " ", "\t", "./snes/a.zip", "~/b c.zip", "/roms/\xC3\xA9.zip" };
		for (int i = 0; i < count; i++)
		{
			std::string content;
			for (size_t part = below(20); part > 0; part--)
				content += pick(parts);
			std::vector<std::string> games;
			es_collection_games(view(content), &games, Utils::RustText::addItem);
			check(joined(OldCollections::games(content)), joined(games), "file of a collection " + std::to_string(i));
		}
	}

	void testSummaries(int count)
	{
		for (int i = 0; i < count; i++)
		{
			std::vector<OldGame> games;
			for (size_t game = below(7); game > 0; game--)
				games.push_back(randomGame());
			std::vector<const EsMetadata*> fields;
			for (const OldGame& game : games)
				fields.push_back(game.metadata.fields());
			std::vector<std::string> summary;
			es_collection_summary({ fields.data(), fields.size() }, view("None"), view("Various"), &summary, [](void* out, const EsCollectionSummary* found)
			    { *static_cast<std::vector<std::string>*>(out) = { text(found->rating), text(found->players), text(found->releaseDate), text(found->developer), text(found->genre) }; });
			check(joined(OldCollections::summary(games)), joined(summary), "summary " + std::to_string(i));
		}
	}
}   // namespace

int main()
{
	MetaDataList::initMetadata();
	readGenres(ES_GENRES_FILE);
	if (OldFilters::genres.empty())
		return 1;
	testAutomaticCollections(3000);
	testNames(5000);
	testFiles(5000);
	testSummaries(5000);
	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
