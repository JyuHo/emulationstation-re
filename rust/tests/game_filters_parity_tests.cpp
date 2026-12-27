// Compares the filters of the lists of games in Rust with the C++ code they replaced (reference/): the values of the
// menu, the games that pass, and the files of the dynamic collections. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldFilters.h"

#include "GameVersions.h"
#include "Paths.h"
#include "Settings.h"
#include "utils/RustText.h"

#include <chrono>
#include <cstdio>
#include <memory>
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

	std::vector<int> types()
	{
		std::vector<int> list;
		int32_t type = 0;
		for (size_t i = 0; es_filter_at(i, &type); i++)
			list.push_back(type);
		return list;
	}

	std::string joined(const auto& values)
	{
		std::string text;
		for (const auto& value : std::set<std::string>(values.begin(), values.end()))
			text += "[" + value + "]";
		return text;
	}

	struct Pair
	{
		OldFilters::CollectionFilter old;
		std::unique_ptr<EsFilters, void (*)(EsFilters*)> now{ es_filters_new(), es_filters_close };

		Pair()
		{
			std::vector<EsText> tags;
			for (const std::string& tag : OldFilters::tags)
				tags.push_back(view(tag));
			es_filters_reset(now.get(), { tags.data(), tags.size() }, OldFilters::hasRomm);
		}

		std::vector<std::string> values(int type, bool onlyChosen) const
		{
			std::vector<std::string> list;
			es_filters_values(now.get(), type, onlyChosen, &list, Utils::RustText::addItem);
			return list;
		}

		void choose(int type, const std::vector<std::string>& values)
		{
			std::vector<std::string> copy = values;
			old.setFilter(static_cast<FilterIndexType>(type), &copy);
			std::vector<EsText> texts;
			for (const std::string& value : values)
				texts.push_back(view(value));
			es_filters_choose(now.get(), type, { texts.data(), texts.size() });
		}

		void index(OldGame& game, bool isRemoved)
		{
			if (isRemoved)
				old.removeFromIndex(&game);
			else
				old.addToIndex(&game);
			es_filters_index(now.get(), game.metadata.fields(), OldFilters::genreNames, isRemoved);
		}

		int score(const OldGame& game) const
		{
			const EsFilteredGame filtered{ game.metadata.fields(), view(game.name), view(game.system), game.type == GAME, &game,
				[](const void* context, EsGameTrait what)
				{ return static_cast<const OldGame*>(context)->has(what); },
				[](const void* context, EsText key)
				{ return static_cast<const OldGame*>(context)->medias.count(Utils::RustText::text(key)) > 0; } };
			return es_filters_score(now.get(), &filtered, OldFilters::genreNames, OldFilters::isChinese);
		}

		void compare(const std::string& what)
		{
			check(old.isFiltered() ? "filtered" : "", es_filters_is_filtered(now.get()) ? "filtered" : "", what);
			check(old.getTextFilter() + (old.hasRelevency() ? "!" : ""), Utils::RustText::text(es_filters_text(now.get())) + (es_filters_is_by_relevance(now.get()) ? "!" : ""), what + ", text");
			std::string decls;
			std::string nowDecls;
			for (const auto& decl : old.getFilterDataDecls())
			{
				decls += std::to_string(decl.type) + " ";
				const std::string name = what + ", " + decl.menuLabel;
				std::vector<std::string> known;
				for (const auto& [value, count] : *decl.allIndexKeys)
					known.push_back(value);
				check(joined(known), joined(values(decl.type, false)), name + ", known");
				check(joined(*decl.currentFilteredKeys), joined(values(decl.type, true)), name + ", chosen");
				check(*decl.filteredByRef ? "active" : "", es_filters_is_active(now.get(), decl.type) ? "active" : "", name);
			}
			for (const int type : types())
				nowDecls += std::to_string(type) + " ";
			check(decls, nowDecls, "filters");
		}
	};

	void readGenres(const std::string& path)
	{
		std::string error;
		OldFilters::genreNames = es_genres_open(view(path), nullptr, [](void*, const EsGenre* genre)
		    { OldFilters::genres[genre->id] = { genre->parentId, Utils::RustText::text(genre->nameEn) }; }, &error, Utils::RustText::append);
		check("", error, path);
	}

	OldGame randomGame()
	{
		static const std::vector<std::string> names = { "Zelda", "The Legend of Zelda", "Mario", "super mario", "Pok\xC3\xA9mon", "\xE9\x92\xA2\xE9\x93\x81", "", "a" };
		static const std::vector<std::string> words = { "", "Nintendo", "nintendo", "SEGA", "\xC3\xA9t\xC3\xA9", "unknown", "true", "false" };
		static const std::vector<std::string> lists = { "", "eu", "EU,us", "jp,,kr", "liked,Slow", "in progress", "unknown", "," };
		static const std::vector<std::string> numbers = { "", "0", "0.05", "0.2", "0.29", "0.3", "0.5", "0.7", "1", "2", "-1", "x", "1-4", "2+", "-3", "0-2", "4-2", "1-2-8", "+", "10" };
		static const std::vector<std::string> dates = { "", "19940321T000000", "20200101T000000", "30000101T000000", "199", "not-a-date-time" };

		OldGame game;
		game.type = below(12) ? GAME : PLACEHOLDER;
		game.name = pick(names);
		game.system = pick({ "snes", "nes", "" });
		for (const MetaDataId id : { MetaDataId::Family, MetaDataId::Publisher, MetaDataId::Developer, MetaDataId::Favorite, MetaDataId::KidGame })
			game.metadata.set(id, pick(words));
		for (const MetaDataId id : { MetaDataId::Tags, MetaDataId::Language, MetaDataId::Region })
			game.metadata.set(id, pick(lists));
		for (const MetaDataId id : { MetaDataId::Rating, MetaDataId::Players, MetaDataId::PlayCount })
			game.metadata.set(id, pick(numbers));
		game.metadata.set(MetaDataId::ReleaseDate, pick(dates));

		std::string genres;
		for (size_t i = below(4); i > 0; i--)
			genres += (genres.empty() ? "" : ",") + (below(6) ? std::to_string(std::next(OldFilters::genres.begin(), below(OldFilters::genres.size()))->first) : pick({ "99999", "x", "" }));
		game.metadata.set(MetaDataId::GenreIds, genres);

		for (const char* media : { "image", "video", "map", "manual" })
			if (below(2))
				game.medias.insert(media);
		for (int i = 0; i <= static_cast<int>(EsGameTrait::AnyMedia); i++)
			if (below(2))
				game.traits.insert(static_cast<EsGameTrait>(i));
		return game;
	}

	std::vector<std::string> savedLines(const Utils::Xml::Node& root)
	{
		std::vector<std::string> lines;
		for (Utils::Xml::Node node = root.firstChild(); node; node = node.next())
			lines.push_back(node.name() + "=" + node.text());
		std::ranges::sort(lines);   // the old order was the one of a hash table
		return lines;
	}

	void testCollectionFile(Pair& filters, const std::string& what)
	{
		Utils::Xml::Document oldFile;
		Utils::Xml::Document newFile;
		Utils::Xml::Node oldRoot = oldFile.root().appendChild("filter");
		Utils::Xml::Node newRoot = newFile.root().appendChild("filter");
		filters.old.save(oldRoot);
		es_filters_save(filters.now.get(), newRoot.document(), newRoot.index(), [](EsText id, void* out, EsAppend append)
		    {
			const std::string name = OldFilters::genreStringFromIds({ Utils::RustText::text(id) });
			append(out, view(name).data, name.size()); });
		check(joined(savedLines(oldRoot)), joined(savedLines(newRoot)), what + ", saved");

		Pair loaded;
		newRoot.appendChild(pick({ "genre", "ratings", "hasMedia", "other", "system" })).setText(pick({ "Action", "nothing", "TRUE", "FALSE", "4 STARS" }));
		loaded.old.load(newRoot);
		es_filters_load(loaded.now.get(), newRoot.document(), newRoot.index(), OldFilters::genreNames);
		loaded.compare(what + ", loaded");
		for (int i = 0; i < 5; i++)
		{
			OldGame game = randomGame();
			check(std::to_string(loaded.old.showFile(&game)), std::to_string(loaded.score(game)), what + ", loaded, shown");
		}
	}

	void testFilters(int count)
	{
		static const std::vector<std::string> searches = { "", "zelda", "MARIO", "mario,zelda", "legend zelda", "gt", "\xC3\x89" };
		const std::vector<int> all = types();
		int shown = 0;
		for (int i = 0; i < count; i++)
		{
			const std::string what = "list " + std::to_string(i);
			OldFilters::isChinese = below(2);
			OldFilters::hasRomm = below(2);
			Pair filters;
			filters.compare(what + ", empty");

			std::vector<OldGame> games;
			for (size_t game = below(12); game > 0; game--)
				games.push_back(randomGame());
			for (OldGame& game : games)
				filters.index(game, false);
			for (OldGame& game : games)
				if (below(3) == 0)
					filters.index(game, true);
			filters.compare(what + ", indexed");

			for (size_t choice = below(4); choice > 0; choice--)
			{
				const int type = all[below(all.size())];
				std::vector<std::string> values;
				const std::vector<std::string> known = filters.values(type, false);
				for (size_t value = below(4); value > 0 && !known.empty(); value--)
					if (const std::string& name = pick(known); name != "1 STAR")   // the old filter found no game with it
						values.push_back(name);
				if (below(20) == 0)
					values.push_back("nothing");
				filters.choose(type, values);
			}
			const std::string search = below(3) ? "" : pick(searches);
			const bool byRelevance = below(2);
			filters.old.setTextFilter(search, byRelevance);
			es_filters_set_text(filters.now.get(), view(search), byRelevance);
			for (const char* system : { "snes", "nes", "snes" })
				if (below(5) == 0)
				{
					const bool isChosen = below(3);
					filters.old.setSystemSelected(system, isChosen);
					es_filters_choose_system(filters.now.get(), view(system), isChosen);
				}
			filters.compare(what + ", chosen");

			for (int game = 0; game < 10; game++)
			{
				OldGame other = randomGame();
				const int score = filters.old.showFile(&other);
				shown += score != 0;
				check(std::to_string(score), std::to_string(filters.score(other)), what + ", shown");
			}
			testCollectionFile(filters, what);

			Pair other;
			for (OldGame& game : games)
				other.index(game, false);
			other.old.importIndex(&filters.old);   // it forgot the tags, but all the lists have the same ones
			es_filters_import(other.now.get(), filters.now.get());
			other.compare(what + ", imported");
			Pair copy;
			copy.old.copyFrom(&filters.old);
			es_filters_copy(copy.now.get(), filters.now.get());
			copy.compare(what + ", copied");
			filters.old.clearAllFilters();
			es_filters_clear(filters.now.get());
			filters.compare(what + ", cleared");
		}
		printf("%d games shown of %d\n", shown, 10 * count);
	}

	void measure()
	{
		using Clock = std::chrono::steady_clock;
		using Milliseconds = std::chrono::duration<double, std::milli>;
		std::vector<OldGame> games;
		for (int i = 0; i < 10000; i++)
			games.push_back(randomGame());
		Pair filters;
		auto start = Clock::now();
		for (OldGame& game : games)
			filters.old.addToIndex(&game);
		auto middle = Clock::now();
		for (OldGame& game : games)
			es_filters_index(filters.now.get(), game.metadata.fields(), OldFilters::genreNames, false);
		auto end = Clock::now();
		printf("10000 games indexed: old %.1f ms, new %.1f ms\n", Milliseconds(middle - start).count(), Milliseconds(end - middle).count());

		filters.choose(GENRE_FILTER, { std::to_string(OldFilters::genres.begin()->first) });
		filters.choose(PUBDEV_FILTER, { "NINTENDO" });
		int sum = 0;
		start = Clock::now();
		for (OldGame& game : games)
			sum += filters.old.showFile(&game);
		middle = Clock::now();
		for (const OldGame& game : games)
			sum -= filters.score(game);
		end = Clock::now();
		printf("10000 games filtered: old %.1f ms, new %.1f ms\n", Milliseconds(middle - start).count(), Milliseconds(end - middle).count());
		check("0", std::to_string(sum), "shown games");
	}
}   // namespace

int main(int argc, char** argv)
{
	OldFilters::tags = { "FINISHED", "IN PROGRESS", "SLOW", "LIKED" };
	MetaDataList::initMetadata();
	readGenres(argc > 1 ? argv[1] : ES_GENRES_FILE);
	if (OldFilters::genres.empty())
		return 1;
	testFilters(3000);
	measure();
	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
