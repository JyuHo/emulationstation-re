// Compares the text functions computed in Rust, through Utils::String, with the C++ code they
// replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/StringUtil.h"
#include "reference/StringUtilInternal.h"
#include "utils/StringUtil.h"
#include "utils/StringUtilInternal.h"

#include <cstdio>
#include <random>
#include <set>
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

	std::mt19937 generator(20261222);   // always the same data, so a failure can be reproduced

	// Text made of pieces that matter to the functions, so that the cases that are hard to get right are frequent
	std::string randomText(const std::vector<std::string>& pieces, size_t maxPieces)
	{
		std::string text;
		for (size_t count = generator() % (maxPieces + 1); count > 0; --count)
			text += pieces[generator() % pieces.size()];

		return text;
	}

	const std::vector<std::string> PIECES = {
		" ", "\t", "\r", "\n", "a", "b", "ab", "aab", "A", "Z", "z", "(", ")", "[", "]", "<", ">", ",", ";", "|", "'", "\"", "\\", "$", "`", "~", "#",
		"\xC3\xA9", "\xC3\x89", "\xD0\x96", "\xCE\xB1", "\xE6\x97\xA5", "\xED\x95\x9C", "\xF0\x9F\x8E\xAE", "\xFF", "\xC3", "1", "."
	};

	void testRandomTexts()
	{
		for (int i = 0; i < 200000; ++i)
		{
			const std::string text = randomText(PIECES, 14);
			const std::string one = randomText(PIECES, 2);
			const std::string two = randomText(PIECES, 2);
			const bool flag = (generator() & 1) != 0;
			const char separator = ",;a( "[generator() % 5];

			SAME(trim(text), text);
			SAME(replace(text, one, two), text);
			SAME(shellQuote(text), text);
			SAME(shellEscape(text), text);
			SAME(startsWith(text, one), text);
			SAME(startsWith(text, text.substr(0, 3)), text);
			SAME(endsWith(text, one), text);
			SAME(endsWith(text, text.substr(text.size() / 2)), text);
			SAME(removeParenthesis(text), text);
			SAME(removeHtmlTags(text), text);
			SAME(split(text, separator, flag), text);
			SAME(splitAny(text, one, flag), text);
			SAME(commaStringToVector(text), text);
			SAME(extractStrings(text, one, two, flag), text);
			SAME(extractString(text, one, two, flag), text);
		}
	}

	void testZeroBytes()
	{
		const std::vector<std::string> pieces = { std::string(1, '\0'), "a", ",", "ab", " " };
		for (int i = 0; i < 20000; ++i)
		{
			const std::string text = randomText(pieces, 6);
			const std::string one = randomText(pieces, 3);
			SAME(trim(text), text);
			SAME(startsWith(text, one), text);
			SAME(endsWith(text, one), text);
			SAME(split(text, ',', false), text);
			SAME(splitAny(text, one, false), text);
			SAME(replace(text, one, "x"), text);
		}
	}

	// Capitals whose lowercase the old code did not find, because its table was not sorted
	const std::set<unsigned int> MISSED_CAPITALS = {
		0x012C, 0x012E, 0x0178, 0x0181, 0x0186, 0x018A, 0x018E, 0x018F, 0x0190, 0x0193, 0x0194, 0x0196,
		0x0197, 0x019C, 0x019D, 0x019F, 0x01A9, 0x01AE, 0x01B1, 0x01B2, 0x01B7, 0x020E, 0x0210, 0x0212,
		0x0214, 0x0216, 0x038C, 0x038E, 0x038F, 0x0401, 0x0402, 0x0403, 0x0404, 0x0405, 0x0406, 0x0407,
		0x0408, 0x0409, 0x040A, 0x040B, 0x040C, 0x040E, 0x040F, 0x0425, 0x0426, 0x0427, 0x0428, 0x0429,
		0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F
	};

	// Every character, one by one and inside a text. The old code spoiled the letters below; it is
	// right everywhere else, so there the results must be the same.
	void testCase()
	{
		int fixed = 0;
		for (unsigned int code = 1; code <= 0x10FFFF; ++code)
		{
			if (code >= 0xD800 && code <= 0xDFFF)   // not characters
				continue;

			const std::string letter = Utils::String::unicode2Chars(code);
			if (code == 0xFFFF)   // unicode2Chars writes it on four bytes
				continue;

			const std::string text = "aB" + letter + "Cd";
			const auto lower = Utils::String::tolowerUnicode(static_cast<wchar_t>(code));
			const auto upper = Utils::String::toupperUnicode(static_cast<wchar_t>(code));

			// what is expected of any letter: the conversion of the table, and nothing else touched
			if (code >= 0x80)
			{
				CHECK(Utils::String::toLower(text) == "ab" + Utils::String::unicode2Chars(lower) + "cd", text);
				CHECK(Utils::String::toUpper(text) == "AB" + Utils::String::unicode2Chars(upper) + "CD", text);
			}

			const bool lowerWasWrong = lower != static_cast<wchar_t>(code) && (code >= 0x800 || Reference::String::tolowerUnicode(static_cast<wchar_t>(code)) != lower);
			const bool upperWasWrong = upper != static_cast<wchar_t>(code) && (code >= 0x800 || code == 0x131);
			fixed += lowerWasWrong + upperWasWrong;

			CHECK((Utils::String::toLower(text) == Reference::String::toLower(text)) == !lowerWasWrong, text);
			CHECK((Utils::String::toUpper(text) == Reference::String::toUpper(text)) == !upperWasWrong, text);

			if (Reference::String::toupperUnicode(static_cast<wchar_t>(code)) != upper)
				CHECK(false, text);

			const bool wasMissed = MISSED_CAPITALS.count(code) > 0;
			CHECK((Reference::String::tolowerUnicode(static_cast<wchar_t>(code)) != lower) == wasMissed, text);
		}

		CHECK(fixed == 631, std::to_string(fixed));
		SAME(toLower(std::string()), "");
	}
}   // namespace

int main()
{
	testRandomTexts();
	testZeroBytes();
	testCase();

	if (failures == 0)
		std::printf("Text parity tests passed\n");

	return failures == 0 ? 0 : 1;
}
