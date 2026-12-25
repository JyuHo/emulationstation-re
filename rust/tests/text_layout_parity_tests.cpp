// Compares the layout of the texts in Rust with the C++ code it replaced (reference/): their size, their lines and the
// place of the cursor, on made-up fonts. Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldTextLayout.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <iterator>
#include <random>

namespace
{
	using OldTextLayout::Size;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	std::string shown(const std::string& text) { return text; }
	std::string shown(const Size& size) { return std::to_string(size.first) + " x " + std::to_string(size.second); }
	std::string shown(bool value) { return value ? "true" : "false"; }

	// The numbers have to be exactly the same: a text that fills its place must not be cut
	template <typename T>
	void check(const T& old, const T& now, const std::string& what)
	{
		if (old != now && ++failures <= 10)
			printf("FAILED %s\n--- old\n%s\n--- new\n%s\n", what.c_str(), shown(old).c_str(), shown(now).c_str());
	}

	const unsigned int LETTERS[] = { 'a', 'i', 'W', 'S', '7', '.', '-', ' ', ' ', ' ', '\t', '\v', '\f', '\r', '\n', '\n', 0xe9, 0x5d0, 0x5ff, 0x600, 0x628, 0x645,
		0x6ff, 0x700, 0x750, 0x77f, 0x780, 0x8a0, 0x8ff, 0x900, 0x3042, 0x4e2d, 0x6587, 0xac00, 0xf000, 0xf001, 0xfb50, 0xfdff, 0xfe6f, 0xfe70, 0xfeff, 0xff00, 0x1f3ae };

	OldTextLayout::Font madeUpFont()
	{
		OldTextLayout::Font font;
		font.fixed = true;
		font.height = static_cast<float>(1 + below(60));
		for (unsigned int letter : LETTERS)
			if (below(12) != 0)
				font.advances[letter] = static_cast<float>(below(40 * 64)) / 64.0f;
		for (unsigned int letter : { 0xf000U, 0xf001U, 0x4e2dU })
			if (below(3) == 0)
				font.substituableChars[letter] = "picture.svg";
		return font;
	}

	// Mostly letters of one kind, as in a real text
	std::string madeUpText()
	{
		const size_t start = below(std::size(LETTERS));
		const size_t kinds = 1 + below(std::size(LETTERS));
		std::string text;
		for (size_t count = below(60); count > 0; --count)
			text += Utils::String::unicode2Chars(LETTERS[(start + below(kinds)) % std::size(LETTERS)]);
		return text;
	}

	bool advance(void* font, uint32_t letter, float* out)
	{
		const auto& advances = static_cast<OldTextLayout::Font*>(font)->advances;
		const auto it = advances.find(letter);
		if (it != advances.cend())
			*out = it->second;
		return it != advances.cend();
	}

	bool isPicture(void* font, uint32_t letter)
	{
		return static_cast<OldTextLayout::Font*>(font)->substituableChars.contains(letter);
	}

	Size size(const EsTextSize& size)
	{
		return { size.width, size.height };
	}
}   // namespace

int main()
{
	int emptyLines = 0;
	for (int i = 0; i < 30000; ++i)
	{
		OldTextLayout::Font old = madeUpFont();
		const std::string text = madeUpText();
		const float lineSpacing = static_cast<float>(below(5)) * 0.45f;
		const float letters = below(2) == 0 ? 0.0f : static_cast<float>(below(9)) - 2.3f;
		const EsFont font{ &old, advance, isPicture, letters, old.getHeight(lineSpacing) };

		const Size full = old.sizeText(text, lineSpacing, letters);
		check(full, size(es_text_size(view(text), &font)), "size of " + text);
		check(old.needsShaping(text), es_text_is_joined(view(text), &old, isPicture), "letters of " + text);

		// Also exactly the size of the text, and none
		const float widths[] = { full.first, 0.0f, -1.0f, static_cast<float>(below(400)) };
		for (const float width : widths)
		{
			std::string lines;
			es_text_wrap(view(text), width, &font, &lines, Utils::RustText::append);
			const std::string expected = old.wrapText(text, width, letters);
			check(expected, lines, "lines of " + text);

			const size_t cursor = below(text.size() + 3);
			check(old.getWrappedTextCursorOffset(text, width, cursor, lineSpacing, letters),
			    size(es_text_cursor_place(view(text), cursor, width, &font)), "cursor " + std::to_string(cursor) + " of " + text);

			old.fixed = false;
			emptyLines += old.wrapText(text, width, letters) != expected ? 1 : 0;
			old.fixed = true;
		}
	}

	for (unsigned int letter = 0; letter < 0x11000; ++letter)
		check(OldTextLayout::Font().needsShaping(Utils::String::unicode2Chars(letter)), es_code_is_arabic(letter), "letter " + std::to_string(letter));

	if (failures == 0)
		printf("OK: the same as the C++ code, that added empty lines in %d cases\n", emptyLines);
	return failures == 0 ? 0 : 1;
}
