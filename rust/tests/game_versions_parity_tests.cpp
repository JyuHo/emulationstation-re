// Compares the groups of versions of the games in Rust with the C++ code they replaced (reference/): the parent of each
// game, and the games that a list hides. Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldVersions.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <chrono>
#include <cstdio>
#include <memory>
#include <random>

namespace
{
	using OldVersions::Game;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261224);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(bool isSame, const char* what, int list)
	{
		if (!isSame && ++failures <= 10)
			printf("FAILED list %d: %s\n", list, what);
	}

	std::vector<int64_t> newParents(const std::vector<Game*>& games)
	{
		std::vector<std::vector<EsText>> extensions;
		extensions.reserve(games.size());
		std::vector<EsVersion> versions;
		for (const Game* game : games)
		{
			auto& texts = extensions.emplace_back();
			for (const std::string& extension : game->system->mSearchExtensions)
				texts.push_back(view(extension));
			versions.push_back({ view(game->path), view(game->parentPath), game->system->isArcade ? view(game->cloneOf) : view(""), view(game->system->mStartPath), { texts.data(), texts.size() } });
		}
		std::vector<int64_t> places(games.size());
		es_versions_parents({ versions.data(), versions.size() }, places.data());
		return places;
	}

	std::unordered_set<Game*> newHidden(const std::vector<Game*>& games, bool isCollection)
	{
		const auto number = [](const Game* game)
		{ return reinterpret_cast<uintptr_t>(game); };
		std::vector<EsListedVersion> list;
		for (const Game* game : games)
			list.push_back({ number(game), number(game->parent), number(game->parent->defaultVersion) });
		const auto answers = std::make_unique<bool[]>(games.size());
		es_versions_hidden({ list.data(), list.size() }, isCollection, answers.get());
		std::unordered_set<Game*> hidden;
		for (size_t i = 0; i < games.size(); i++)
			if (answers[i])
				hidden.insert(games[i]);
		return hidden;
	}

	std::vector<Game> randomGames(const std::vector<OldVersions::System>& systems, size_t count, size_t names)
	{
		static const std::vector<std::string> extensions = { ".zip", ".7z", ".bin", "" };
		const auto name = [names]
		{ return "game" + std::to_string(below(names)); };
		std::vector<Game> games(count);
		for (Game& game : games)
		{
			game.system = &systems[below(systems.size())];
			const auto path = [&]
			{ return game.system->mStartPath + (below(8) ? "/" : "/sub/") + name() + extensions[below(extensions.size())]; };
			game.path = path();
			if (below(4) == 0)
				game.parentPath = path();
			if (below(3))
				game.cloneOf = name();
		}
		return games;
	}

	void testList(const std::vector<OldVersions::System>& systems, int list)
	{
		std::vector<Game> games = randomGames(systems, below(30), 1 + below(20));
		std::vector<Game*> all;
		for (Game& game : games)
			all.push_back(&game);

		auto parents = OldVersions::parentsOf(all);
		const std::vector<int64_t> places = newParents(all);
		for (size_t i = 0; i < all.size(); i++)
		{
			const auto parent = parents.find(all[i]);
			check((parent != parents.cend() ? parent->second : nullptr) == (places[i] < 0 ? nullptr : all[places[i]]), "parent", list);
			all[i]->parent = parent != parents.cend() ? parent->second : all[i];
			all[i]->defaultVersion = all[i];
		}
		for (Game* game : all)
			if (below(3) == 0)
				game->parent->defaultVersion = game;

		// Some of the games, in any order, and sometimes twice
		std::vector<Game*> listed;
		for (Game* game : all)
			for (size_t times = below(8) ? below(2) : 2; times > 0; times--)
				listed.push_back(game);
		std::ranges::shuffle(listed, generator);
		for (const bool isCollection : { false, true })
			check(OldVersions::hiddenVersions(listed, isCollection) == newHidden(listed, isCollection), isCollection ? "hidden in a collection" : "hidden", list);
	}

	void measure(const std::vector<OldVersions::System>& systems)
	{
		using Clock = std::chrono::steady_clock;
		using Milliseconds = std::chrono::duration<double, std::milli>;
		std::vector<Game> games = randomGames(systems, 20000, 15000);
		std::vector<Game*> all;
		for (Game& game : games)
			all.push_back(&game);
		const auto start = Clock::now();
		const size_t old = OldVersions::parentsOf(all).size();
		const auto middle = Clock::now();
		const std::vector<int64_t> places = newParents(all);
		const auto end = Clock::now();
		check(old == static_cast<size_t>(std::ranges::count_if(places, [](int64_t place)
		                  { return place >= 0; })),
		    "big list", 0);
		printf("20000 games, %zu with a parent: old %.1f ms, new %.1f ms\n", old, Milliseconds(middle - start).count(), Milliseconds(end - middle).count());
	}
}   // namespace

int main()
{
	const std::vector<OldVersions::System> systems = {
		{ true, "/roms/mame", { ".zip", ".7z" } },
		{ true, "/roms/neogeo", { ".7z", ".bin" } },
		{ false, "/roms/snes", { ".zip", ".sfc" } },
	};
	for (int list = 0; list < 20000; list++)
		testList(systems, list);
	measure(systems);
	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
