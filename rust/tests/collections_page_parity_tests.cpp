// Compares the lists of the page of the collections, and what it writes, with the C++ code they replaced:
// GuiCollectionSystemsOptions{Display,Collections}.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_collections_page.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using Utils::RustText::view;
using Names = std::vector<std::string>;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	std::string joined(const Names& names, const std::string& separator)
	{
		std::string text;
		for (const std::string& name : names)
			text += (text.empty() ? "" : separator) + name;
		return text;
	}

	void check(const Names& expected, const Names& found, const char* what)
	{
		if (expected != found && ++failures <= 10)
			printf("FAILED %s: \"%s\" instead of \"%s\"\n", what, joined(found, "|").c_str(), joined(expected, "|").c_str());
	}

	Names someOf(const Names& names)
	{
		Names result;
		std::ranges::copy_if(names, std::back_inserter(result), [](const std::string&)
		    { return below(2) == 0; });
		std::ranges::shuffle(result, generator);
		return result;
	}

	const Names SYSTEMS = { "nes", "snes", "gb", "gba", "n64", "Sega", "gg", "ports" };

	void compareCollections()
	{
		struct Collection
		{
			int type;
			bool isAlwaysShown, hasGames;
		};
		std::vector<Collection> collections;
		std::vector<EsListedCollection> listed;
		for (size_t count = below(12); count > 0; --count)
		{
			static const std::vector<int> types = { 0, 2, 6, 12, 13, 999, 1000, 1500, 9999, 10000, 12000, 19999, 20000 };
			collections.push_back({ types[below(types.size())], below(3) == 0, below(2) == 0 });
			listed.push_back({ collections.back().type, collections.back().isAlwaysShown, collections.back().hasGames });
		}

		Names expected;
		bool hasGroup = false, hasGenreGroup = false;
		for (size_t i = 0; i < collections.size(); ++i)
		{
			const auto& [type, isAlwaysShown, hasGames] = collections[i];
			if (isAlwaysShown)
				expected.push_back(std::to_string(i));
			else if (type >= 10000 && type < 20000)
			{
				expected.push_back(hasGenreGroup ? std::to_string(i) : "PER GENRE" + std::to_string(i));
				hasGenreGroup = true;
			}
			else if (type >= 1000 && type < 10000 && hasGames)
			{
				expected.push_back(hasGroup ? std::to_string(i) : "ARCADE SYSTEMS" + std::to_string(i));
				hasGroup = true;
			}
		}

		Names found;
		es_collections_shown({ listed.data(), listed.size() }, &found, [](void* out, size_t place, EsRowLabel group)
		    { static_cast<Names*>(out)->push_back(Utils::RustText::text(group.text) + std::to_string(place)); });
		check(expected, found, "collections");
	}

	void compareGroup()
	{
		const std::string group = SYSTEMS[below(SYSTEMS.size())];
		const Names systems = someOf(SYSTEMS);
		const bool isSystem = below(2) == 0, hidesUnique = below(2) == 0;

		Names expected = systems;
		std::ranges::sort(expected);
		const auto others = std::ranges::count_if(expected, [&group](const std::string& name)
		    { return name != group; });
		if (hidesUnique && others == 1 && !isSystem)
			expected.clear();
		std::erase(expected, group);

		const auto texts = Utils::RustText::views(systems);
		Names found;
		es_grouped_systems(view(group), isSystem, { texts.data(), texts.size() }, hidesUnique, &found, Utils::RustText::addItem);
		check(expected, found, "group");
	}

	Names sorted(const std::string& text, char separator)
	{
		Names names;
		std::istringstream stream(text);
		for (std::string name; std::getline(stream, name, separator);)
			names.push_back(name);
		std::ranges::sort(names);
		return names;
	}

	// The old code only wrote the names that were chosen: it lost those that were not in the list
	void compareSetting()
	{
		const Names listed = someOf(SYSTEMS), chosen = someOf(listed), before = someOf(SYSTEMS);
		const std::string setting = joined(before, ";");

		Names expected = chosen;
		std::ranges::copy_if(before, std::back_inserter(expected), [&listed](const std::string& name)
		    { return std::ranges::find(listed, name) == listed.cend(); });
		std::ranges::sort(expected);

		const auto listedTexts = Utils::RustText::views(listed), chosenTexts = Utils::RustText::views(chosen);
		std::string found;
		const bool isChanged = es_names_after(view(setting), ';', { listedTexts.data(), listedTexts.size() }, { chosenTexts.data(), chosenTexts.size() }, &found, Utils::RustText::append);
		check(expected, sorted(isChanged ? found : setting, ';'), "setting");
		if (isChanged == (expected == sorted(setting, ';')))
			check({ "changed" }, { "not changed" }, "setting");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 50000; ++i)
	{
		compareCollections();
		compareGroup();
		compareSetting();
	}
	printf(failures == 0 ? "OK\n" : "%d FAILURES\n", failures);
	return failures == 0 ? 0 : 1;
}
