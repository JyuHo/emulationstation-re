#pragma once
// The C++ code that es-utils/src/glyphs.rs and text_drawing.rs replaced: parts of FontTexture.cpp, FontTextCache.cpp,
// FontShapedCache.cpp, FontRender.cpp, FontMetrics.cpp and FontBidi.cpp. FreeType is replaced by letters that are made up,
// and the parts that were already in Rust are asked to it: they have their own tests.

#include "es_rust.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace OldLetters
{
	constexpr int GLYPH_PADDING = 6;

	inline EsText view(const std::string& text)
	{
		return { reinterpret_cast<const uint8_t*>(text.data()), text.size() };
	}

	struct Texture
	{
		int width, height;
		int writePos[2] = { 0, 0 };
		int rowHeight = 0;

		bool findEmpty(int w, int h, int& x, int& y)
		{
			if (w >= width || h >= height)
				return false;

			if (writePos[0] + w + GLYPH_PADDING >= width && writePos[1] + rowHeight + h + GLYPH_PADDING < height)
			{
				writePos[0] = 0;
				writePos[1] = writePos[1] + rowHeight + GLYPH_PADDING;
				rowHeight = 0;
			}

			if (writePos[0] + w + GLYPH_PADDING >= width || writePos[1] + h + GLYPH_PADDING >= height)
				return false;

			x = writePos[0];
			y = writePos[1];
			writePos[0] += w + GLYPH_PADDING;

			if (h > rowHeight)
				rowHeight = h;

			return true;
		}
	};

	inline int atlasSize(int size, int w, int h)
	{
		return std::min(1024, std::max(size * 6, std::max(w, h) + GLYPH_PADDING * 2));
	}

	inline float round(float value)
	{
		return (float)(int)(value + 0.5f);
	}

	inline EsVertex vertex(float x, float y, float u, float v, uint32_t color)
	{
		return { { x, y, u, v }, color, 1.0f, 0.0f, nullptr };
	}

	inline void shapedCorners(const EsGlyph& glyph, float glyphX, float glyphY, uint32_t color, bool subpixel, EsVertex (&vertices)[6])
	{
		const float* place = glyph.place;
		vertices[1] = vertex(glyphX, glyphY, place[0], place[1], color);
		vertices[2] = vertex(glyphX, glyphY + glyph.size[1], place[0], place[1] + place[3], color);
		vertices[3] = vertex(glyphX + glyph.size[0], glyphY, place[0] + place[2], place[1], color);
		vertices[4] = vertex(glyphX + glyph.size[0], glyphY + glyph.size[1], place[0] + place[2], place[1] + place[3], color);

		for (int i = 1; i < 5; ++i)
			if (!subpixel)
			{
				vertices[i].place[0] = round(vertices[i].place[0]);
				vertices[i].place[1] = round(vertices[i].place[1]);
			}

		vertices[0] = vertices[1];
		vertices[5] = vertices[4];
	}

	inline std::vector<EsVertex> gradient(const std::vector<EsVertex>& verts, uint32_t colorTop, uint32_t colorBottom)
	{
		std::vector<EsVertex> vxs(verts.size());
		float maxY = -1;

		for (int i = 0; i < (int)verts.size(); i += 6)
			if (maxY == -1 || maxY < verts[i + 2].place[1])
				maxY = verts[i + 2].place[1];

		for (int i = 0; i < (int)verts.size(); i += 6)
		{
			float topOffset = verts[i + 1].place[1];
			float bottomOffset = verts[i + 2].place[1];

			float topPercent = (maxY == 0 ? 1.0 : topOffset / maxY);
			float bottomPercent = (maxY == 0 ? 1.0 : bottomOffset / maxY);

			const unsigned int colorT = es_color_mix(colorTop, colorBottom, topPercent);
			const unsigned int colorB = es_color_mix(colorTop, colorBottom, bottomPercent);

			for (int j = 1; j < 5; ++j)
			{
				vxs[i + j] = verts[i + j];
				vxs[i + j].color = j % 2 == 1 ? colorT : colorB;
			}

			vxs[i + 0] = vxs[i + 1];
			vxs[i + 5] = vxs[i + 4];
		}
		return vxs;
	}

	// The letters that are made up
	struct Letter
	{
		bool exists;
		EsGlyph shape;
		int texture;
		int face;
		unsigned int index;
	};
	struct Fonts
	{
		Letter (*letter)(uint32_t letter);
		float (*kerning)(unsigned int before, unsigned int index);
		bool (*picture)(uint32_t letter, float (*size)[2]);
	};

	struct Drawn
	{
		std::map<int, std::vector<EsVertex>> letters;
		std::vector<EsRect> pictures;
	};

	inline float lineWidth(const std::string& text, EsFont font)
	{
		return es_text_size(view(text), &font).width;
	}

	inline float getNewlineStartOffset(const std::string& text, unsigned int charStart, float xLen, int alignment, const EsFont& font)
	{
		size_t endChar = text.find('\n', charStart);
		const std::string line = text.substr(charStart, endChar != std::string::npos ? endChar - charStart : endChar);
		if (alignment == 1)
			return (xLen - lineWidth(line, font)) / 2.0f;
		if (alignment == 2)
			return xLen - lineWidth(line, font);
		return 0;
	}

	inline Drawn buildTextCache(const std::string& text, const float (&offset)[2], uint32_t color, float xLen, int alignment, float yTop, float gap, const EsFont& font, const Fonts& fonts)
	{
		Drawn drawn;
		const float letterSpacing = font.letters;
		float x = offset[0] + (xLen != 0 ? getNewlineStartOffset(text, 0, xLen, alignment, font) : 0);

		float yBot = font.line;
		float yDecal = (yBot + yTop) / 2.0f;
		float y = offset[1] + (yBot + yTop) / 2.0f;

		std::vector<float> tabStops;
		size_t tabIndex = 0;

		if (alignment == 0 && text.find('\t') != std::string::npos)
			es_text_tab_stops(view(text), x, gap, &font, &tabStops, [](void* out, float stop)
			    { static_cast<std::vector<float>*>(out)->push_back(stop); });

		bool inParenthesis = false;
		bool inBlock = false;

		int previousFace = -1;
		unsigned int previousGlyphIndex = 0;

		size_t cursor = 0;
		while (cursor < text.length())
		{
			unsigned int character = es_text_code(view(text), &cursor);

			float imgSize[2];
			if (fonts.picture(character, &imgSize))
			{
				auto padding = (yTop / 4.0f);

				const EsRect rect = { (int)x, (int)(y - yDecal + padding), (int)(yBot - (2.0f * padding)), (int)(yBot - padding) };
				auto sz = es_picture_fit_pixels({ (int)imgSize[0], (int)imgSize[1] }, { rect.width, rect.height }, false);

				drawn.pictures.push_back({ (int)(rect.x + (rect.width / 2.0f) - (sz.width / 2.0f)), (int)(rect.y + (rect.height / 2.0f) - (sz.height / 2.0f)), sz.width, sz.height });
				x += yBot - (2.0f * padding);
				continue;
			}

			if (character == 0)
				continue;

			if (character == '\r')
				continue;

			if (character == '\n')
			{
				tabIndex = 0;
				previousFace = -1;
				previousGlyphIndex = 0;
				y += yBot;
				x = offset[0] + (xLen != 0 ? getNewlineStartOffset(text, (unsigned int)cursor, xLen, alignment, font) : 0);
				continue;
			}

			if (character == '\t')
			{
				if (tabIndex < tabStops.size())
				{
					x = tabStops[tabIndex++];
					previousFace = -1;
					previousGlyphIndex = 0;
					continue;
				}

				character = ' ';
			}

			if (character == '(')
				inParenthesis = true;
			else if (character == ')')
				inParenthesis = false;

			if (character == '[')
				inBlock = true;
			else if (character == ']')
				inBlock = false;

			const Letter glyph = fonts.letter(character);
			if (!glyph.exists)
				continue;

			float kerning = 0.0f;
			if (glyph.face >= 0 && previousFace == glyph.face && previousGlyphIndex != 0 && glyph.index != 0)
				kerning = fonts.kerning(previousGlyphIndex, glyph.index);

			std::vector<EsVertex>& verts = drawn.letters[glyph.texture];
			const float* place = glyph.shape.place;
			const float* size = glyph.shape.size;
			const float glyphStartX = x + kerning + glyph.shape.bearing[0];
			const float top = y - glyph.shape.bearing[1];

			EsVertex vertices[6];
			vertices[1] = vertex(glyphStartX, top, place[0], place[1], color);
			vertices[2] = vertex(glyphStartX, top + size[1], place[0], place[1] + place[3], color);
			vertices[3] = vertex(glyphStartX + size[0], top, place[0] + place[2], place[1], color);
			vertices[4] = vertex(glyphStartX + size[0], top + size[1], place[0] + place[2], place[1] + place[3], color);

			for (int i = 1; i < 5; ++i)
			{
				vertices[i].place[0] = round(vertices[i].place[0]);
				vertices[i].place[1] = round(vertices[i].place[1]);
				vertices[i].saturation = inParenthesis || inBlock || character == ']' || character == ')' ? 0.0f : 1.0f;
			}

			vertices[0] = vertices[1];
			vertices[5] = vertices[4];
			verts.insert(verts.end(), vertices, vertices + 6);

			x += kerning + glyph.shape.advance + letterSpacing;

			previousFace = glyph.face;
			previousGlyphIndex = glyph.index;
		}
		return drawn;
	}

	inline bool isBidiChar(char c)
	{
		return (c & 0xE0) == 0xC0 && (c & 0x10) == 0x10;
	}

	inline std::string tryFastBidi(const std::string& text)
	{
		std::string ret = "";

		size_t lastCursor = 0;
		size_t i = 0;
		while (i < text.length())
		{
			const char& c = text[i];

			if ((c & 0xE0) == 0xC0)
			{
				if (isBidiChar(c))
				{
					ret.insert(lastCursor, text.substr(i + 1, 1));
					ret.insert(lastCursor, text.substr(i, 1));
					i += 2;
				}
				else
				{
					ret += text[i++];
					ret += text[i++];
					lastCursor = i;
				}
			}
			else if ((c & 0xF0) == 0xE0)
			{
				ret += text[i++];
				ret += text[i++];
				ret += text[i++];
				lastCursor = i;
			}
			else if ((c & 0xF8) == 0xF0)
			{
				ret += text[i++];
				ret += text[i++];
				ret += text[i++];
				ret += text[i++];
				lastCursor = i;
			}
			else
			{
				if (c == 32 && i + 1 < text.length() && isBidiChar(text[i + 1]) && i > 1 && isBidiChar(text[i - 2]))
				{
					ret.insert(lastCursor, text.substr(i, 1));
					i++;
				}
				else
				{
					ret += text[i++];
					lastCursor = i;
				}
			}
		}

		return ret;
	}
}   // namespace OldLetters
