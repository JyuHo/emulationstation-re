// Asks the Rust code and the C++ code that it replaced (reference/OldGameProperties.h) what a theme shows of the same
// games, then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_game_properties.h"
#include "reference/OldGameProperties.h"

#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

namespace
{
	using Utils::RustText::view;

	std::mt19937_64 generator(20261231);   // always the same data, so a failure can be reproduced
	size_t failures = 0;

	std::string text(const std::vector<std::string>& pieces)
	{
		std::string text;
		for (size_t count = generator() % 5; count > 0; count--)
			text += pieces[generator() % pieces.size()];
		return text;
	}

	void check(bool isSame, const char* what, const std::string& of)
	{
		if (!isSame && ++failures <= 10)
			printf("%s: \"%s\"\n", what, of.c_str());
	}

	void compare()
	{
		const std::string name = text({ "Game", " ", "(Europe)", "[!]", "(", "]", "l'été", "ドラゴン", ")" });
		const size_t place = es_game_extra_place(view(name));
		check(name.substr(0, place) == old_properties::nameShort(name), "short name", name);
		check(name.substr(place) == old_properties::nameExtra(name), "extra name", name);

		const std::string rating = generator() % 2 == 0 ? std::to_string(static_cast<double>(generator() % 1200) / 1000) : text({ "0", ".", "1", "5", "-", "9", " ", "a", "0.3" });
		check(es_game_stars(view(rating)) == old_properties::stars(rating), "stars", rating);

		const std::string players = text({ "1", "-", "+", "4", "16", " ", "a", "0" });
		std::string part;
		const int count = es_game_players(view(players), &part, Utils::RustText::append);
		const auto old = old_properties::playerCount(players);
		check(count == 0 ? old == std::variant<int, std::string>(part) : old == std::variant<int, std::string>(count), "players", players);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 200000; i++)
		compare();

	printf("200000 games, %zu different\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
