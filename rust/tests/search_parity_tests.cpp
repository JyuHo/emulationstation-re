// Compares the search of games by name with the C++ code it replaced (reference/Search.cpp), on made-up names. Built with
// -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <string>

int oldTextScore(const std::string& name, const std::string& mTextFilter, bool mUseRelevency, bool isChinese);

namespace
{
	using Utils::RustText::view;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261224);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string randomName()
	{
		std::string name;
		for (size_t count = generator() % 6; count > 0; --count)
			name += pick({ "Super", "super", "Mario", "World", "Kart", "The", "the", "and", "Zelda", "Final", "Fantasy", "VII", "2", "of", "a", "\xE9\xAD\x82\xE6\x96\x97", "\xC3\x89t\xC3\xA9", "Bros.", "mairo" }) + pick({ " ", " ", " ", " - ", ": ", "- ", "", ",", ", ", ".", "  " });
		if (!name.empty() && generator() % 2 == 0)
			name.pop_back();
		return name;
	}

	// What a player writes to find this name, or another one
	std::string randomFilter(const std::string& name)
	{
		std::string filter = generator() % 2 == 0 ? randomName() : name;
		for (size_t count = generator() % 3; count > 0 && !filter.empty(); --count)
			if (const size_t position = generator() % filter.size(); generator() % 2 == 0)
				filter.erase(position, 1 + generator() % 4);
			else
				filter[position] = pick({ "a", "m", "M", " ", "s" })[0];
		return generator() % 6 == 0 ? pick({ "h", "hd", "m", "mario", " ", ",", "a" }) : filter;
	}
}   // namespace

int main()
{
	size_t found = 0;
	size_t close = 0;
	for (int i = 0; i < 30000; ++i)
	{
		const std::string name = randomName();
		const std::string filter = randomFilter(name);
		if (filter.empty())
			continue;   // ES does not search then

		for (const bool isChinese : { false, true })
		{
			const int score = es_search_filter(view(name), view(filter), isChinese);
			CHECK(score == oldTextScore(name, filter, false, isChinese), name + "|" + filter);
			found += score > 0 ? 1 : 0;
		}
		const int score = es_search_relevance(view(name), view(filter));
		CHECK(score == oldTextScore(name, filter, true, false), name + "|" + filter);
		close += score > 1000 ? 1 : 0;
	}
	CHECK(found > 5000 && close > 300, "too few right names");
	std::printf("%zu names found, %zu names that look like the text\n", found, close);
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
