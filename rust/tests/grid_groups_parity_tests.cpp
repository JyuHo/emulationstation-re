// Compares the order of the tiles of the grids of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldGridGroups.h"

#include "es_rust.h"

#include "utils/RustTexts.h"

#include <cstdio>
#include <random>

using Utils::RustText::view;
using Utils::RustText::views;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	std::string label()
	{
		static const char* const LABELS[] = { "a", "A", "b", "B", "favorites", "Favorites", "other", "", "é", "É", "a b", "ab", "10" };
		return LABELS[below(13)];
	}

	std::string value(bool isNumber)
	{
		static const char* const NUMBERS[] = { "0", "-3", "+5", ".5", "1.10", "1.5", "007", "7", "12", "1e2", "0x1F", "" };
		if (isNumber)
			return NUMBERS[below(12)];

		// A number among texts is always a whole one: with decimals or 0x too, C++ had no real order
		static const char* const PIECES[] = { "a", "A", "z", " ", "é", "0", "00", "2", "10", "19", "y" };
		std::string text;
		for (int i = below(5); i > 0; --i)
			text += PIECES[below(11)];
		return text;
	}

	void order()
	{
		OldGridGroups::Order old;
		old.grouped = below(3) != 0;
		old.mGroupSortByLabel = below(3) != 0;
		old.hasSort = below(3) != 0;
		old.mSortDescending = below(2) == 0;
		for (int i = below(4); i > 0; --i)
			old.mGroupsAtStart.push_back(label());
		for (int i = below(4); i > 0; --i)
			old.mGroupsAtEnd.push_back(label());

		const bool isNumber = below(2) == 0;
		std::vector<OldGridGroups::Entry> entries(below(20));
		std::vector<int> added(entries.size());
		std::iota(added.begin(), added.end(), 0);
		if (below(2) == 0)
			std::shuffle(added.begin(), added.end(), generator);
		std::vector<EsGridTile> tiles;
		for (size_t i = 0; i < entries.size(); ++i)
			entries[i] = { label(), value(isNumber), added[i] };
		for (const auto& entry : entries)
			tiles.push_back({ view(entry.group), view(entry.value), entry.sourceIndex });

		const auto first = views(old.mGroupsAtStart);
		const auto last = views(old.mGroupsAtEnd);
		const EsGridOrder rules = { old.grouped, old.mGroupSortByLabel, { first.data(), first.size() }, { last.data(), last.size() }, old.hasSort, old.mSortDescending };
		const std::vector<int> expected = old.arrange(entries);
		std::vector<int> sorted(entries.size());
		const bool isChanged = es_grid_sort({ tiles.data(), tiles.size() }, &rules, sorted.data());
		check(isChanged != std::is_sorted(expected.begin(), expected.end()), "whether the order changes");
		check(!isChanged || expected == sorted, "order of the tiles");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 100000; ++i)
	{
		order();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
