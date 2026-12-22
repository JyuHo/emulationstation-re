// Compares the characters, the cursors and the Korean input computed in Rust, through Utils::String,
// with the C++ code they replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/StringUtil.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdio>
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

	std::mt19937 generator(20261224);   // always the same data, so a failure can be reproduced

	// Reads both texts to their end. A character cut by the end of the text used to send the cursor after it.
	void testReading(const std::string& text)
	{
		size_t cursor = 0, expected = 0;
		while (expected < text.size())
		{
			const size_t left = text.size() - expected;
			const auto lead = static_cast<unsigned char>(text[expected]);
			if (left == 1 && lead >= 0xF0)   // the old code read three bytes after the end
				break;

			const unsigned int code = Utils::String::chars2Unicode(text, cursor);
			CHECK(code == Reference::String::chars2Unicode(text, expected), text);
			CHECK(cursor == std::min(expected, text.size()), text);
		}
	}

	void testCursors(const std::string& text)
	{
		for (size_t cursor = 0; cursor <= text.size(); ++cursor)
		{
			SAME(nextCursor(text, cursor), text);
			SAME(prevCursor(text, cursor), text);
			for (int amount = -4; amount <= 4; ++amount)
				SAME(moveCursor(text, cursor, amount), text);
		}
	}

	void testTexts()
	{
		const std::vector<std::string> pieces = {
			"a", "Z", " ", "\n", std::string(1, '\0'), "\xC3\xA9", "\xE6\x97\xA5", "\xED\x95\x9C", "\xE3\x85\x8E", "\xF0\x9F\x8E\xAE",
			"\xFF", "\xC3", "\xE6", "\xE6\x97", "\xF0", "\xF0\x9F", "\x80", "\xBF\xBF"
		};
		for (int i = 0; i < 100000; ++i)
		{
			std::string text;
			for (size_t count = generator() % 8; count > 0; --count)
				text += pieces[generator() % pieces.size()];

			testReading(text);
			testCursors(text);
		}
	}

	void testCharacters()
	{
		for (unsigned int code = 0; code <= 0x200010; ++code)
		{
			if (code == 0xFFFF)   // the old code wrote it on four bytes
			{
				CHECK(Utils::String::unicode2Chars(code) == "\xEF\xBF\xBF", "U+FFFF");
				continue;
			}

			const std::string letter = Utils::String::unicode2Chars(code);
			CHECK(letter == Reference::String::unicode2Chars(code), letter);
			SAME(isKorean(code), letter);
			SAME(isKorean(letter.c_str(), true), letter);
			SAME(isKorean(("a" + letter).c_str(), false), letter);
			CHECK(int(Utils::String::getKoreanCharType(letter.c_str())) == int(Reference::String::getKoreanCharType(letter.c_str())), letter);
		}

		SAME(isKorean(nullptr, true), "null");
		CHECK(!Utils::String::isKorean("", true) && !Utils::String::isKorean("ab", false), "short");
	}

	std::vector<std::string> koreanCharacters(unsigned int first, unsigned int last)
	{
		std::vector<std::string> characters;
		for (unsigned int code = first; code <= last; ++code)
			characters.push_back(Utils::String::unicode2Chars(code));

		return characters;
	}

	void testSplit(const std::string& character)
	{
		const char* parts[3] = { "", "", "" };
		const char* expected[3] = { "", "", "" };
		CHECK(Utils::String::splitHangulSyllable(character.c_str(), &parts[0], &parts[1], &parts[2]), character);
		Reference::String::splitHangulSyllable(character.c_str(), &expected[0], &expected[1], &expected[2]);
		for (int i = 0; i < 3; ++i)
			CHECK(std::string(parts[i]) == expected[i], character);

		// as the lists of games call it, for the first letter only
		const char* initial = nullptr;
		const char* expectedInitial = nullptr;
		Utils::String::splitHangulSyllable(character.c_str(), &initial);
		Reference::String::splitHangulSyllable(character.c_str(), &expectedInitial);
		CHECK((initial == nullptr) == (expectedInitial == nullptr), character);
		CHECK(initial == nullptr || std::string(initial) == expectedInitial, character);
	}

	void testTyping(const std::string& before, const std::string& character, const std::string& after, const std::string& typed)
	{
		std::string text = before + character + after;
		std::string expected = text;
		auto cursor = static_cast<unsigned int>(before.size() + character.size());
		auto expectedCursor = cursor;
		Utils::String::koreanTextInput(typed.c_str(), text, cursor);
		Reference::String::koreanTextInput(typed.c_str(), expected, expectedCursor);
		CHECK(text == expected && cursor == expectedCursor, before + character + after + "|" + typed);
	}

	// Every letter typed after every letter and every syllable
	void testKorean()
	{
		const auto letters = koreanCharacters(0x3131, 0x3163);
		auto characters = koreanCharacters(0xAC00, 0xD7A3);
		characters.insert(characters.end(), letters.begin(), letters.end());

		for (const auto& character : characters)
		{
			testSplit(character);
			for (const auto& letter : letters)
				testTyping("", character, "", letter);

			testTyping("a\xC3\xA9", character, "\xEA\xB0\x80z", letters[generator() % letters.size()]);
			testTyping("", character, "z", "\xEA\xB0\x80");   // a whole syllable
			testTyping("", character, "", "ab");
		}

		// the old code stopped the program on these
		const char* initial = nullptr;
		CHECK(!Utils::String::splitHangulSyllable("abc", &initial) && initial == nullptr, "abc");
		std::string text = "\xEA\xB0\x80";
		unsigned int cursor = 0;
		Utils::String::koreanTextInput("\xE3\x84\xB1", text, cursor);
		CHECK(text == "\xEA\xB0\x80" && cursor == 0, "cursor at the start");
	}
}   // namespace

int main()
{
	testTexts();
	testCharacters();
	testKorean();

	if (failures == 0)
		std::printf("Unicode and Korean parity tests passed\n");

	return failures == 0 ? 0 : 1;
}
