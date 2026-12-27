// Compares the names of the saved states with the C++ code that they replaced (reference/), on made-up names. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/StateNames.h"
#include "utils/RustText.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <string>
#include <vector>

namespace
{
	using Utils::RustText::addItem;
	using Utils::RustText::append;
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

	std::string joined(size_t most, std::initializer_list<const char*> list)
	{
		std::string result;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			result += pick(list);
		return result;
	}

	std::string randomPattern()
	{
		if (generator() % 2 == 0)
			return pick({ "{{romfilename}}.state{{slot}}", "{{romfilename}}.state.auto", "{{ps2serial}} ({{crc}}).{{slot00}}.p2s", "{{dolphinid}}.s{{slot00}}", "{{ps1serial}}_{{slot0}}.sav", "{{pspprefix}}_{{slot0}}.ppst", "{{n64prefix}}.st{{slot0}}", "{{3dsprogramid}}.{{slot2d}}.cst", "{{n64name}}{{slot}}{{gamekey}}" });
		return joined(6, { "{{romfilename}}", "{{gamekey}}", "{{slot}}", "{{slot0}}", "{{slot00}}", "{{slot2d}}", "{{crc}}", "{{other}}", "{{", "}}", "{", ".", "a", "(", "[x]", "+", "*", "\\", "1", ".state" });
	}

	// The name that the pattern gives, or one that looks like it
	std::string randomName(const std::string& pattern)
	{
		const std::string game = joined(3, { "Game", "a", ".", "1", "23", " (USA)", "_", "\xC3\xA9", ".state", "0004000000030600", "\n" });
		std::string name = old_state_names::replaceGameTokens(pattern, game, pick({ "7EA439F5", "7ea439f5", "7EA439F", "" }));
		name = old_state_names::replaceSlotTokens(name, static_cast<int>(generator() % 120) - 5);
		if (!name.empty() && generator() % 3 == 0)
			name.erase(generator() % name.size(), 1);
		if (generator() % 4 == 0)
			name += pick({ ".png", "1", ".", "a", "\n" });
		return name;
	}

	size_t compareStateName()
	{
		const std::string pattern = randomPattern();
		const std::string name = randomName(pattern);

		std::vector<std::string> parts;
		const bool isRight = es_state_name_read(view(pattern), view(name), &parts, addItem);

		std::cmatch matches;
		std::vector<std::string> old;
		if (std::regex_match(name.c_str(), matches, old_state_names::buildStateRegex(pattern)))
			old.assign(matches.begin(), matches.end());
		CHECK(parts == old && isRight == !old.empty(), pattern + " " + name);

		const std::string game = pick({ "Game", "{{crc}}", "a b", "" });
		std::string text;
		es_state_name_game(view(pattern), view(game), view("CRC"), &text, append);
		CHECK(text == old_state_names::replaceGameTokens(pattern, game, "CRC"), pattern);

		const int slot = static_cast<int>(generator() % 130) - 10;
		text.clear();
		es_state_name_slot(view(pattern), slot, &text, append);
		CHECK(text == old_state_names::replaceSlotTokens(pattern, slot), pattern + " " + std::to_string(slot));
		return isRight ? 1 : 0;
	}
}   // namespace

int main()
{
	size_t names = 0;
	for (int i = 0; i < 20000; ++i)
	{
		names += compareStateName();
	}
	CHECK(names > 5000, "too few right cases");
	std::printf("%zu names of states\n", names);
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
