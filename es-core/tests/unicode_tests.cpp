// Every character of Unicode, written then read again, whole and cut by the end of the text.
// Built with -DES_TESTS=ON, run with ctest.

#include "utils/StringUtil.h"

#include <cstdio>
#include <string>

namespace
{
	int failures = 0;

	void check(bool result, const char* what, unsigned int code)
	{
		if (!result && ++failures <= 10)
			std::fprintf(stderr, "FAILED: %s, character %x\n", what, code);
	}

	// Where the reading stops, one character after the other
	size_t readAll(const std::string& text)
	{
		size_t cursor = 0;
		while (cursor < text.size())
			Utils::String::chars2Unicode(text, cursor);
		return cursor;
	}

	void testCharacter(unsigned int code)
	{
		const std::string text = Utils::String::unicode2Chars(code);
		size_t cursor = 0;
		check(Utils::String::chars2Unicode(text, cursor) == code, "comes back as it was", code);
		check(cursor == text.size(), "read whole", code);

		for (size_t cut = 1; cut < text.size(); ++cut)
			check(readAll(text.substr(0, cut)) == cut, "ends with the text when it is cut", code);
	}
}   // namespace

int main()
{
	for (unsigned int code = 1; code <= 0x10FFFF; ++code)
		testCharacter(code);

	if (failures == 0)
		std::puts("all tests passed");

	return failures == 0 ? 0 : 1;
}
