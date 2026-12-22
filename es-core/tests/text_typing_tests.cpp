// Typing in a text field, with the texts that keyboards and input methods send.
// Built with -DES_TESTS=ON, run with ctest.

#include "utils/TextTyping.h"

#include <cstdio>
#include <string>
#include <vector>

namespace
{
	int failures = 0;

	// Types each text in turn, from a text whose cursor is where | is, and compares the result written likewise
	void check(int line, const std::string& start, const std::vector<const char*>& typed, const std::string& expected)
	{
		std::string text = start;
		auto cursor = static_cast<unsigned int>(text.find('|'));
		text.erase(cursor, 1);
		for (const char* part : typed)
			Utils::TextTyping::type(part, text, cursor);

		text.insert(cursor, "|");
		if (text != expected)
		{
			++failures;
			std::fprintf(stderr, "%s:%d: \"%s\" instead of \"%s\"\n", __FILE__, line, text.c_str(), expected.c_str());
		}
	}

#define CHECK(...) check(__LINE__, __VA_ARGS__)

	void testLatin()
	{
		CHECK("|", { "a", "é", "b" }, "aéb|");
		CHECK("a|c", { "b" }, "ab|c");
		CHECK("|", { "Zelda" }, "Zelda|");   // several characters at once
		CHECK("a|", { "\r\n", "b" }, "a\r\nb|");
		CHECK("é|a", { "\b" }, "|a");
		CHECK("|a", { "\b" }, "|a");
	}

	void testKoreanLetters()   // the keyboard on the screen
	{
		CHECK("|", { "ㅎ", "ㅏ", "ㄴ", "ㄱ", "ㅡ", "ㄹ" }, "한글|");
		CHECK("|", { "ㅎ", "ㅏ", "ㄴ", "ㅏ" }, "하나|");
		CHECK("a|b", { "ㄱ", "ㅏ" }, "a가|b");
		CHECK("한|", { "\b" }, "|");
		CHECK("é|", { "ㄱ" }, "éㄱ|");
	}

	void testKoreanSyllables()   // the input method of the system
	{
		CHECK("|", { "한", "글" }, "한글|");
		CHECK("|", { "한글", "게임" }, "한글게임|");
		CHECK("한|임", { "글", "게" }, "한글게|임");
		CHECK("ㅎ|", { "한" }, "ㅎ한|");
		CHECK("한글|", { " ", "2" }, "한글 2|");
		CHECK("|", { "하", "ㄴ" }, "한|");   // one, then the other
	}
}   // namespace

int main()
{
	testLatin();
	testKoreanLetters();
	testKoreanSyllables();

	if (failures == 0)
		std::printf("Text typing tests passed\n");

	return failures == 0 ? 0 : 1;
}
