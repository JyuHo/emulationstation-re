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

#include "resources/FontInternal.h"

#ifdef HAVE_HARFBUZZ   // shaped cache

TextCache* Font::buildShapedTextCache(const std::string& text, Vector2f offset, unsigned int color, float xLen, Alignment alignment, float lineSpacing, float letterSpacing)   // shaped cache
{
	const float lineHeight = getHeight(lineSpacing);
	auto sampleGlyph = getGlyph('S');                                    // shaped cache
	const float yTop = sampleGlyph ? sampleGlyph->bearing.y() : 35.0f;   // shaped cache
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
			if ((cp >= 0x0600 && cp <= 0x06FF) || (cp >= 0x0750 && cp <= 0x077F) ||   // shaped cache
			    (cp >= 0x08A0 && cp <= 0x08FF) || (cp >= 0xFB50 && cp <= 0xFDFF) ||
			    (cp >= 0xFE70 && cp <= 0xFEFF))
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
					const size_t oldSize = verts.size();
					verts.resize(oldSize + 6);
					Renderer::Vertex* vertices = verts.data() + oldSize;

					const float glyphX = x + shapedGlyph.xOffset + glyph->bearing.x();
					const float glyphY = y - shapedGlyph.yOffset - glyph->bearing.y();

					vertices[1] = { { glyphX, glyphY }, { glyph->texPos.x(), glyph->texPos.y() }, convertedColor };
					vertices[2] = { { glyphX, glyphY + glyph->glyphSize.y() }, { glyph->texPos.x(), glyph->texPos.y() + glyph->texSize.y() }, convertedColor };
					vertices[3] = { { glyphX + glyph->glyphSize.x(), glyphY }, { glyph->texPos.x() + glyph->texSize.x(), glyph->texPos.y() }, convertedColor };
					vertices[4] = { { glyphX + glyph->glyphSize.x(), glyphY + glyph->glyphSize.y() }, { glyph->texPos.x() + glyph->texSize.x(), glyph->texPos.y() + glyph->texSize.y() }, convertedColor };

					for (int i = 1; i < 5; ++i)
						if (!Settings::getInstance()->getBool("TextSubpixel"))
							vertices[i].pos.round();

					vertices[0] = vertices[1];
					vertices[5] = vertices[4];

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
	cache->vertexLists.resize(vertMap.size());
	cache->metrics = { measureShapedText(text, lineSpacing, letterSpacing) };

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
#endif
