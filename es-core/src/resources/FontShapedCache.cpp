#include "resources/Font.h"

#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "math/Misc.h"
#include "LocaleES.h"

#include "ResourceManager.h"
#include "TextureResource.h"   // shaped cache
#include "Settings.h"
#include "ImageIO.h"
#include <algorithm>
#include "math/Transform4x4f.h"   // shaped cache

#ifdef HAVE_FRIBIDI   // shaped cache
#include <fribidi.h>
#endif   // shaped cache

#ifdef HAVE_HARFBUZZ   // shaped cache
#include <hb.h>
#include <hb-ft.h>
#endif   // shaped cache

#include "es_rust.h"
#include "renderers/VertexRust.h"
#include "resources/FontInternal.h"

#ifdef HAVE_HARFBUZZ   // shaped cache

TextCache* Font::buildShapedTextCache(const std::string& text, Vector2f offset, unsigned int color, float xLen, Alignment alignment, float lineSpacing, float letterSpacing)   // shaped cache
{
	const float lineHeight = getHeight(lineSpacing);
	const float yTop = getTopOfLetters();
	float y = offset[1] + (lineHeight + yTop) / 2.0f;

	std::map<FontTexture*, std::vector<Renderer::Vertex>> vertMap;   // shaped cache
	const unsigned int convertedColor = Renderer::convertColor(color);

	size_t start = 0;
	while (start <= text.length())   // shaped cache
	{
		const size_t end = text.find('\n', start);                                                                 // shaped cache
		const std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);   // shaped cache

		int faceIndex = 0;
		FT_Face face = nullptr;
		size_t cursor = 0;
		while (cursor < line.length())
		{
			const unsigned int cp = Utils::String::chars2Unicode(line, cursor);
			if (es_code_is_arabic(cp))   // shaped cache
			{
				face = getFaceForChar(cp, &faceIndex);   // shaped cache
				break;
			}
		}

		if (face != nullptr)   // shaped cache
		{
			std::vector<ShapedGlyph> shaped;     // shaped cache
			if (shapeLine(line, face, shaped))   // shaped cache
			{
				float width = 0.0f;
				for (const ShapedGlyph& glyph : shaped)        // shaped cache
					width += glyph.xAdvance + letterSpacing;   // shaped cache

				float x = offset[0];
				if (xLen > 0.0f)   // shaped cache
				{
					if (alignment == ALIGN_CENTER)   // shaped cache
						x += (xLen - width) / 2.0f;
					else if (alignment == ALIGN_RIGHT)   // shaped cache
						x += xLen - width;
				}

				for (const ShapedGlyph& shapedGlyph : shaped)   // shaped cache
				{
					Glyph* glyph = getGlyphForIndex(faceIndex, shapedGlyph.glyphIndex);
					if (glyph == nullptr)
						continue;

					std::vector<Renderer::Vertex>& verts = vertMap[glyph->texture];
					const float glyphX = x + shapedGlyph.xOffset + glyph->shape.bearing[0];
					const float glyphY = y - shapedGlyph.yOffset - glyph->shape.bearing[1];

					EsVertex corners[6];
					es_glyph_corners(&glyph->shape, glyphX, glyphY, convertedColor, !Settings::getInstance()->getBool("TextSubpixel"), &corners);
					verts.insert(verts.end(), Renderer::fromRust(corners), Renderer::fromRust(corners) + 6);

					x += shapedGlyph.xAdvance + letterSpacing;
				}
			}
		}

		y += lineHeight;

		if (end == std::string::npos)
			break;
		start = end + 1;
	}

	TextCache* cache = new TextCache();
	cache->metrics = { measureShapedText(text, lineSpacing, letterSpacing) };
	cache->setLetters(vertMap);

	clearFaceCache();
	return cache;
}
#endif
