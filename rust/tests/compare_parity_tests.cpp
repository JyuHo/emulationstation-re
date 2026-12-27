// Compares the comparisons and the numbers computed in Rust, through Utils::String, with the C++ code
// they replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/StringUtil.h"
#include "utils/StringUtil.h"
#include "utils/StringUtilInternal.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>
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
#define SAME(call, text) CHECK(Utils::String::call == Reference::String::call, (text))

	std::mt19937 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string randomText(const std::vector<std::string>& pieces, size_t maxPieces)
	{
		std::string text;
		for (size_t count = generator() % (maxPieces + 1); count > 0; --count)
			text += pieces[generator() % pieces.size()];

		return text;
	}

	// The old code read after the end of a text whose last character is cut: such texts get an end.
	std::string withEnd(std::string text)
	{
		const std::string tail = text.substr(text.size() - std::min<size_t>(3, text.size()));
		if (std::any_of(tail.begin(), tail.end(), [](char c) { return static_cast<unsigned char>(c) >= 0xC0; }))
			text += "aaa";

		return text;
	}

	// The old startsWithIgnoreCase did not ignore the case of the letters out of ASCII whose code has a
	// zero at bit 7, such as the Russian ones.
	bool isMissed(unsigned int code)
	{
		return code >= 0x80 && (code & 0x80) == 0;
	}

	bool hasMissedLetter(const std::string& text)
	{
		for (size_t cursor = 0; cursor < text.size();)
			if (isMissed(Utils::String::chars2Unicode(text, cursor)))
				return true;

		return false;
	}

	void testComparison(const std::string& a, const std::string& b)
	{
		const std::string both = a + "|" + b;
		SAME(compareIgnoreCase(a, b), both);
		SAME(containsIgnoreCase(a, b), both);
		SAME(containsIgnoreCasePinyin(a, b), both);

		// the old code never stopped at the end of two equal texts
		if (Reference::String::compareIgnoreCase(a, b) == 0)
			CHECK(Utils::String::startsWithIgnoreCase(a, b), both);
		else if (Utils::String::startsWithIgnoreCase(a, b) != Reference::String::startsWithIgnoreCase(a, b))
			CHECK(Utils::String::startsWithIgnoreCase(a, b) && (hasMissedLetter(a) || hasMissedLetter(b)), both);
	}

	void testComparisons()
	{
		const std::vector<std::string> pieces = {
			"a", "A", "b", "B", "z", "Z", "i", "I", "s", "g", "1", "2", " ", "-", "[", "_", "~", std::string(1, '\0'),
			"\xC3\xA9", "\xC3\x89", "\xD1\x85", "\xD0\xA5", "\xE1\xBB\x87", "\xE1\xBB\x86", "\xC4\xB1", "\xEF\xBD\x81",
			"\xE4\xB8\x89", "\xE5\x9B\xBD", "\xE5\xBF\x97", "\xE3\x80\x87", "\xE4\xB8\x86", "\xED\x95\x9C", "\xF0\x9F\x8E\xAE",
			"\xFF", "\xC3", "\xE6", "\xF0", "\x80", "\xC1\x81"
		};
		const std::vector<std::string> initials = { "s", "g", "z", "G", "l", "a", "1", " " };

		for (int i = 0; i < 300000; ++i)
		{
			const std::string a = withEnd(randomText(pieces, 8));
			const std::string b = withEnd(randomText(pieces, 3));
			testComparison(a, b);
			testComparison(a, withEnd(a.substr(0, a.size() / 2) + b));
			testComparison(a, randomText(initials, 3));
		}
	}

	// Every character against its neighbours and against letters: this is the order of the games.
	void testCharacters()
	{
		std::string previous = "a";
		for (unsigned int code = 1; code <= 0x10FFFF; ++code)
		{
			const std::string letter = Utils::String::unicode2Chars(code);
			SAME(compareIgnoreCase(letter, previous), letter);
			SAME(compareIgnoreCase(letter, "m"), letter);
			SAME(compareIgnoreCase(letter, "\xC3\xA9"), letter);
			for (const char* initial : { "a", "g", "l", "s", "y", "z" })
				SAME(containsIgnoreCasePinyin(letter, initial), letter);

			// the start of a text is found in both cases
			const std::string upper = Utils::String::unicode2Chars(Utils::String::toupperUnicode(static_cast<wchar_t>(code)));
			CHECK(Utils::String::startsWithIgnoreCase(letter + "x", upper), letter);
			CHECK(Utils::String::startsWithIgnoreCase(upper + "x", letter), letter);
			CHECK((Reference::String::startsWithIgnoreCase(letter + "x", upper)) == (letter == upper || !isMissed(code)), letter);

			previous = letter;
		}
	}

	// The bits are compared: -0 is not 0, and the last decimal counts.
	template <typename T>
	bool sameBits(T a, T b)
	{
		return std::memcmp(&a, &b, sizeof(T)) == 0;
	}

	void testNumber(const std::string& text)
	{
		SAME(toInteger(text), text);
		CHECK(sameBits(Utils::String::toFloat(text), Reference::String::toFloat(text)), text);
		CHECK(sameBits(Utils::String::toDouble(text), Reference::String::toDouble(text)), text);
	}

	void testNumbers()
	{
		const std::vector<std::string> pieces = {
			"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "00", "99", ".", " ", "-", "+", "\r", "\n", "x", ",", "e", std::string(1, '\0')
		};
		const std::vector<std::string> digits = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
		const std::vector<std::string> hexadecimal = { "0", "1", "7", "9", "a", "b", "F", "C", "e", "x", "X", " ", "g" };

		for (int i = 0; i < 500000; ++i)
		{
			testNumber(randomText(pieces, 7));

			const std::string sign = std::vector<std::string>{ "", "-", "+", " ", "  -" }[generator() % 5];
			testNumber(sign + randomText(digits, 18));
			testNumber(sign + randomText(digits, 10) + "." + randomText(digits, 18));

			std::string text = randomText(hexadecimal, 8);   // the old code is undefined beyond 8 digits
			SAME(fromHexString(text), text);
		}

		// more decimals than an int64 can hold: the old code gave a wrong number
		CHECK(Utils::String::toDouble("0.50000000000000000000000000") == 0.5, "0.5");
		CHECK(Utils::String::toFloat("0.33333333333333333333333333") == 1.0f / 3.0f, "0.333");
	}

	// Sorting a list of names must give the same list.
	void testSort()
	{
		const std::vector<std::string> pieces = { "Super ", "super ", "Mario", "MARIO", "Zelda", "\xC3\x89", "\xC3\xA9", "\xD0\xA5", "2", "3", " ", "(USA)", "\xE4\xB8\x89" };
		std::vector<std::string> names;
		for (int i = 0; i < 20000; ++i)
			names.push_back(randomText(pieces, 5));

		auto expected = names;
		std::stable_sort(names.begin(), names.end(), [](const auto& a, const auto& b) { return Utils::String::compareIgnoreCase(a, b) < 0; });
		std::stable_sort(expected.begin(), expected.end(), [](const auto& a, const auto& b) { return Reference::String::compareIgnoreCase(a, b) < 0; });
		CHECK(names == expected, "sort");
	}
}   // namespace

int main()
{
	testComparisons();
	testCharacters();
	testNumbers();
	testSort();

	if (failures == 0)
		std::printf("Comparison and number parity tests passed\n");

	return failures == 0 ? 0 : 1;
}
