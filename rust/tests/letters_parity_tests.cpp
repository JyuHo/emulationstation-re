// Compares the place of the letters in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldLetters.h"

#include <cstdio>
#include <cstring>
#include <iterator>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	using OldLetters::Letter;
	using OldLetters::view;

	// A letter that is always the same for its number
	Letter letterOf(uint32_t letter)
	{
		const auto part = [letter](uint32_t by, int limit)
		{ return static_cast<float>((letter * 2654435761u >> by) % static_cast<uint32_t>(limit)); };
		const EsGlyph shape = { { part(3, 64) / 64.0f, part(5, 64) / 64.0f, part(7, 9) / 64.0f, part(9, 9) / 64.0f }, { part(4, 30), part(6, 40) }, { part(8, 400) / 64.0f - 2.0f, part(10, 2000) / 64.0f }, part(12, 1500) / 64.0f };
		return { letter % 11 != 3, shape, static_cast<int>(letter % 3), static_cast<int>(letter % 2) - (letter % 13 == 0 ? 2 : 0), letter % 7 };
	}

	float kerningOf(unsigned int before, unsigned int index)
	{
		return -static_cast<float>(before * 3 + index) / 16.0f;
	}

	bool pictureOf(uint32_t letter, float (*size)[2])
	{
		(*size)[0] = static_cast<float>(letter % 97) * 3.5f + 1.0f;
		(*size)[1] = static_cast<float>(letter % 53) * 4.5f + 1.0f;
		return letter >= 0xF300 && letter < 0xF310;
	}

	bool advanceOf(void*, uint32_t letter, float* advance)
	{
		const Letter found = letterOf(letter);
		if (found.exists)
			*advance = found.shape.advance;
		return found.exists;
	}

	bool isPicture(void*, uint32_t letter)
	{
		float size[2];
		return pictureOf(letter, &size);
	}

	// As FontTextCache.cpp does it
	struct Drawing
	{
		const EsFont* font;
		int lastFace;
		unsigned int lastIndex;
		int texture;
		OldLetters::Drawn drawn;
	};

	OldLetters::Drawn draw(const std::string& text, const EsTextStyle& style, const EsFont& font)
	{
		Drawing drawing = { &font, -1, 0, 0, {} };
		auto glyph = [](void* canvas, uint32_t letter, bool follows, EsGlyph* shape, float* kerning)
		{
			auto* drawing = static_cast<Drawing*>(canvas);
			const Letter found = letterOf(letter);
			if (!found.exists)
				return false;
			*shape = found.shape;
			*kerning = follows && found.face >= 0 && drawing->lastFace == found.face && drawing->lastIndex != 0 && found.index != 0 ? kerningOf(drawing->lastIndex, found.index) : 0.0f;
			drawing->texture = found.texture;
			drawing->lastFace = found.face;
			drawing->lastIndex = found.index;
			return true;
		};
		auto picture = [](void*, uint32_t letter, float (*size)[2])
		{ return pictureOf(letter, size); };
		auto width = [](void* canvas, EsText line)
		{ return es_text_size(line, static_cast<Drawing*>(canvas)->font).width; };
		auto addLetter = [](void* canvas, const EsVertex(*corners)[6])
		{
			auto* drawing = static_cast<Drawing*>(canvas);
			auto& letters = drawing->drawn.letters[drawing->texture];
			letters.insert(letters.end(), *corners, *corners + 6);
		};
		auto addPicture = [](void* canvas, EsRect area)
		{ static_cast<Drawing*>(canvas)->drawn.pictures.push_back(area); };

		const EsCanvas canvas = { &drawing, glyph, picture, width, addLetter, addPicture };
		es_text_draw(view(text), &style, &font, &canvas);
		return drawing.drawn;
	}

	bool same(const std::vector<EsVertex>& a, const std::vector<EsVertex>& b)
	{
		return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const EsVertex& x, const EsVertex& y)
		                                   { return std::equal(x.place, x.place + 4, y.place) && x.color == y.color && x.saturation == y.saturation && x.cornerRadius == y.cornerRadius && x.shader == y.shader; });
	}

	bool same(const OldLetters::Drawn& a, const OldLetters::Drawn& b)
	{
		return std::equal(a.letters.begin(), a.letters.end(), b.letters.begin(), b.letters.end(), [](const auto& x, const auto& y)
		           { return x.first == y.first && same(x.second, y.second); }) &&
		    a.pictures.size() == b.pictures.size() && (a.pictures.empty() || memcmp(a.pictures.data(), b.pictures.data(), a.pictures.size() * sizeof(EsRect)) == 0);
	}

	std::string text()
	{
		static const char* PARTS[] = { "a", "B", "word", " ", " ", "\n", "\n", "\t", "\t", "\r", "(", ")", "[", "]", "é", "Ж", "א", "ב", "日", "😀", "\xEF\x8C\x80", "\xEF\x8C\x85", "\xEF\x8C\x9F" };
		std::string result;
		for (int i = below(16); i > 0; --i)
			result += PARTS[below(std::size(PARTS))];
		if (below(30) == 0)
			result += '\0';
		return result;
	}

	void checkText()
	{
		const std::string words = text();
		const float letterSpacing = below(3) == 0 ? static_cast<float>(below(40) - 10) / 8.0f : 0.0f;
		const EsFont font = { nullptr, advanceOf, isPicture, letterSpacing, static_cast<float>(below(600)) / 10.0f };
		const EsTextStyle style = { { static_cast<float>(below(2000) - 500) / 7.0f, static_cast<float>(below(2000) - 500) / 7.0f }, below(3) == 0 ? 0.0f : static_cast<float>(below(5000)) / 9.0f,
			static_cast<float>(below(400)) / 10.0f, static_cast<float>(below(200)) / 10.0f, static_cast<uint32_t>(generator()), static_cast<uint8_t>(below(5)) };

		const auto old = OldLetters::buildTextCache(words, style.place, style.color, style.width, style.alignment, style.top, style.columnGap, font, { letterOf, kerningOf, pictureOf });
		const auto now = draw(words, style, font);
		check(same(old, now), "text " + words + ", alignment " + std::to_string(style.alignment));

		const uint32_t top = generator();
		const uint32_t bottom = generator();
		for (const auto& [texture, letters] : old.letters)
		{
			std::vector<EsVertex> colored(letters.size());
			es_glyphs_gradient({ letters.data(), letters.size() }, top, bottom, colored.data());
			check(same(OldLetters::gradient(letters, top, bottom), colored), "gradient");
		}

		std::string turned;
		es_text_from_right(view(words), &turned, [](void* out, const uint8_t* data, size_t length)
		    { static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length); });
		check(turned == OldLetters::tryFastBidi(words), "from the right " + words);
	}

	void checkGlyph()
	{
		const Letter letter = letterOf(generator());
		const float left = static_cast<float>(below(20000) - 5000) / 7.0f;
		const float top = static_cast<float>(below(20000) - 5000) / 7.0f;
		const bool subpixel = below(2) == 0;
		EsVertex old[6], now[6];
		OldLetters::shapedCorners(letter.shape, left, top, 0x12345678, subpixel, old);
		es_glyph_corners(&letter.shape, left, top, 0x12345678, !subpixel, &now);
		check(same(std::vector<EsVertex>(old, old + 6), std::vector<EsVertex>(now, now + 6)), "corners");
	}

	void checkAtlas()
	{
		const int size = 1 + below(200);
		const int largest = 1 + below(below(5) == 0 ? 1100 : 60);
		const int side = es_atlas_side(size, largest, largest / 2);
		check(side == OldLetters::atlasSize(size, largest, largest / 2) && es_atlas_side(size, largest / 2, largest) == side, "side of an atlas");

		OldLetters::Texture old = { side, side };
		EsAtlas now = { side, side, 0, 0, 0 };
		for (int i = 0; i < 60; ++i)
		{
			const int width = below(largest + 1);
			const int height = below(largest + 1);
			int oldPlace[2] = { -1, -1 };
			int place[2] = { -1, -1 };
			const bool found = old.findEmpty(width, height, oldPlace[0], oldPlace[1]);
			check(found == es_atlas_place(&now, width, height, &place[0], &place[1]) && oldPlace[0] == place[0] && oldPlace[1] == place[1] &&
			        old.writePos[0] == now.x && old.writePos[1] == now.y && old.rowHeight == now.rowHeight,
			    "place in an atlas of " + std::to_string(side));
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 100000; ++i)
	{
		checkText();
		checkGlyph();
	}
	for (int i = 0; i < 20000; ++i)
		checkAtlas();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
