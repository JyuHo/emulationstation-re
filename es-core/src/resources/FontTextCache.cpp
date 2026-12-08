#include "resources/Font.h"

#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "math/Misc.h"
#include "LocaleES.h"

#include "ResourceManager.h"
#include "TextureResource.h"   // text cache
#include "Settings.h"
#include "ImageIO.h"
#include <algorithm>
#include "math/Transform4x4f.h"   // text cache

#ifdef HAVE_FRIBIDI   // text cache
#include <fribidi.h>
#endif   // text cache

#ifdef HAVE_HARFBUZZ   // text cache
#include <hb.h>
#include <hb-ft.h>
#endif   // text cache

#include "resources/FontInternal.h"

TextCache* Font::buildTextCache(const std::string& _text, Vector2f offset, unsigned int color, float xLen, Alignment alignment, float lineSpacing, float letterSpacing)   // text cache
{
#ifdef HAVE_HARFBUZZ                                                                                      // text cache
	if (needsShaping(_text))                                                                              // text cache
		return buildShapedTextCache(_text, offset, color, xLen, alignment, lineSpacing, letterSpacing);   // text cache
#endif                                                                                                    // text cache

#ifdef HAVE_FRIBIDI                                                         // text cache
	std::string text = EsLocale::isRTL() ? processRTLText(_text) : _text;   // text cache
#else
	std::string text = EsLocale::isRTL() ? tryFastBidi(_text) : _text;   // text cache
#endif                                                                                                        // text cache
	float x = offset[0] + (xLen != 0 ? getNewlineStartOffset(text, 0, xLen, alignment, letterSpacing) : 0);   // text cache

	auto glyph = getGlyph('S');                     // text cache
	float yTop = glyph ? glyph->bearing.y() : 35;   // text cache
	float yBot = getHeight(lineSpacing);
	float yDecal = (yBot + yTop) / 2.0f;
	float y = offset[1] + (yBot + yTop) / 2.0f;

	// vertices by texture
	std::map<FontTexture*, std::vector<Renderer::Vertex>> vertMap;   // text cache

	std::map<int, int> tabStops;
	int tabIndex = 0;

	if (alignment == ALIGN_LEFT && text.find('\t') != std::string::npos)   // text cache
	{
		for (const auto& line : Utils::String::split(text, '\n', true))   // text cache
		{
			if (line.find('\t') == std::string::npos)   // text cache
				continue;

			tabIndex = 0;
			int xpos = x;

			size_t pos = 0;
			while (pos < text.length())   // text cache
			{
				unsigned int character = Utils::String::chars2Unicode(text, pos);   // also advances cursor
				if (character == 0 || character == '\r')                            // text cache
					continue;

				if (substituableChars.find(character) != substituableChars.cend())   // text cache
				{
					x += yBot;
					continue;
				}

				if (character == '\t')   // text cache
				{
					auto it = tabStops.find(tabIndex);
					if (it != tabStops.cend())   // text cache
						it->second = Math::max(it->second, xpos);
					else
						tabStops[tabIndex] = xpos;

					tabIndex++;
				}

				auto glyph = getGlyph(character);   // text cache
				if (glyph == nullptr)               // text cache
					continue;

				xpos += glyph->advance.x();   // text cache
			}
		}
	}

	std::vector<TextImageSubstitute> imageSubstitutes;

	bool inParenthesis = false;
	bool inBlock = false;

	FT_Face previousFace = nullptr;
	FT_UInt previousGlyphIndex = 0;

	tabIndex = 0;
	size_t cursor = 0;
	while (cursor < text.length())
	{
		unsigned int character = Utils::String::chars2Unicode(text, cursor);   // also advances cursor

		auto it = substituableChars.find(character);
		if (it != substituableChars.cend() && ResourceManager::getInstance()->fileExists(it->second))
		{
			auto padding = (yTop / 4.0f);

			// MaxSizeInfo mx(yBot - (2.0f * padding), yBot - (2.0f * padding));

			TextImageSubstitute is;
			is.texture = TextureResource::get(it->second, true, true, true, false, true /*, &mx*/);
			if (is.texture != nullptr)
			{
				Renderer::Rect rect(
				    x,
				    y - yDecal + padding,
				    yBot - (2.0f * padding),
				    yBot - padding);

				auto imgSize = is.texture->getPhysicalSize();
				auto sz = ImageIO::adjustPictureSize(Vector2i(imgSize.x(), imgSize.y()), Vector2i(rect.w, rect.h));

				Renderer::Rect rc(
				    rect.x + (rect.w / 2.0f) - (sz.x() / 2.0f),
				    rect.y + (rect.h / 2.0f) - (sz.y() / 2.0f),
				    sz.x(),
				    sz.y());

				unsigned int vertexColor = Renderer::convertColor(0xFFFFFF00u | (color & 0xFFu));

				is.vertex[0] = { { (float)rc.x, (float)rc.y + rc.h }, { 0.0f, 0.0f }, vertexColor };
				is.vertex[1] = { { (float)rc.x, (float)rc.y }, { 0.0f, 1.0f }, vertexColor };
				is.vertex[2] = { { (float)rc.x + rc.w, (float)rc.y + rc.h }, { 1.0f, 0.0f }, vertexColor };
				is.vertex[3] = { { (float)rc.x + rc.w, (float)rc.y }, { 1.0f, 1.0f }, vertexColor };

				imageSubstitutes.push_back(is);

				x += yBot - (2.0f * padding);
				continue;
			}
		}

		Glyph* glyph;

		// invalid character
		if (character == 0)
			continue;

		if (character == '\r')
			continue;

		if (character == '\n')
		{
			tabIndex = 0;
			previousFace = nullptr;
			previousGlyphIndex = 0;
			y += getHeight(lineSpacing);
			x = offset[0] + (xLen != 0 ? getNewlineStartOffset(text, (const unsigned int)cursor /* cursor is already advanced */, xLen, alignment, letterSpacing) : 0);
			continue;
		}

		if (character == '\t')
		{
			auto it = tabStops.find(tabIndex);
			if (it != tabStops.cend())
			{
				x = it->second + Renderer::getScreenWidth() * 0.01f;
				tabIndex++;
				continue;
			}

			character = ' ';
			tabIndex++;
		}

		if (character == '(')
			inParenthesis = true;
		else if (character == ')')
			inParenthesis = false;

		if (character == '[')
			inBlock = true;
		else if (character == ']')
			inBlock = false;

		glyph = getGlyph(character);
		if (glyph == nullptr)
			continue;

		FT_Face glyphFace = getFaceForChar(character);
		FT_UInt glyphIndex = glyphFace != nullptr ? FT_Get_Char_Index(glyphFace, character) : 0;
		float kerning = 0.0f;

		if (glyphFace != nullptr && previousFace == glyphFace && previousGlyphIndex != 0 && glyphIndex != 0)
		{
			FT_Vector delta;
			if (FT_Get_Kerning(glyphFace, previousGlyphIndex, glyphIndex, FT_KERNING_DEFAULT, &delta) == 0)
				kerning = delta.x / 64.0f;
		}

		std::vector<Renderer::Vertex>& verts = vertMap[glyph->texture];
		size_t oldVertSize = verts.size();
		verts.resize(oldVertSize + 6);
		Renderer::Vertex* vertices = verts.data() + oldVertSize;

		const float glyphStartX = x + kerning + glyph->bearing.x();
		const unsigned int convertedColor = Renderer::convertColor(color);

		vertices[1] = { { glyphStartX, y - glyph->bearing.y() }, { glyph->texPos.x(), glyph->texPos.y() }, convertedColor };
		vertices[2] = { { glyphStartX, y - glyph->bearing.y() + (glyph->glyphSize.y()) }, { glyph->texPos.x(), glyph->texPos.y() + glyph->texSize.y() }, convertedColor };
		vertices[3] = { { glyphStartX + glyph->glyphSize.x(), y - glyph->bearing.y() }, { glyph->texPos.x() + glyph->texSize.x(), glyph->texPos.y() }, convertedColor };
		vertices[4] = { { glyphStartX + glyph->glyphSize.x(), y - glyph->bearing.y() + (glyph->glyphSize.y()) }, { glyph->texPos.x() + glyph->texSize.x(), glyph->texPos.y() + glyph->texSize.y() }, convertedColor };

		// round vertices
		for (int i = 1; i < 5; ++i)
		{
			vertices[i].pos.round();

			if (inParenthesis || inBlock || character == ']' || character == ')')
				vertices[i].saturation = 0.0f;
			else
				vertices[i].saturation = 1.0f;
		}

		// make duplicates of first and last vertex so this can be rendered as a triangle strip
		vertices[0] = vertices[1];
		vertices[5] = vertices[4];

		// advance
		x += kerning + glyph->advance.x() + letterSpacing;

		previousFace = glyphFace;
		previousGlyphIndex = glyphIndex;
	}

	// TextCache::CacheMetrics metrics = { sizeText(text, lineSpacing) };

	TextCache* cache = new TextCache();
	cache->vertexLists.resize(vertMap.size());
	cache->metrics = { sizeText(text, lineSpacing, letterSpacing) };
	cache->imageSubstitutes = imageSubstitutes;

	unsigned int i = 0;
	for (auto it = vertMap.cbegin(); it != vertMap.cend(); it++)
	{
		TextCache::VertexList& vertList = cache->vertexLists.at(i);

		vertList.textureIdPtr = &it->first->textureId;
		vertList.verts = it->second;
		i++;
	}

	clearFaceCache();

	return cache;
}
