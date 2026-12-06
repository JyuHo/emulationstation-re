#include "resources/Font.h"

#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "math/Misc.h"
#include "LocaleES.h"

#include "ResourceManager.h"
#include "TextureResource.h"   // shaping step
#include "Settings.h"
#include "ImageIO.h"
#include <algorithm>
#include "math/Transform4x4f.h"   // shaping step

#ifdef HAVE_FRIBIDI   // shaping step
#include <fribidi.h>
#endif   // shaping step

#ifdef HAVE_HARFBUZZ   // shaping step
#include <hb.h>
#include <hb-ft.h>
#endif   // shaping step

#include "resources/FontInternal.h"

#ifdef HAVE_HARFBUZZ   // shaping step

bool Font::needsShaping(const std::string& text) const   // shaping step
{
	bool hasArabic = false;
	size_t cursor = 0;

	while (cursor < text.length())   // shaping step
	{
		unsigned int cp = Utils::String::chars2Unicode(text, cursor);   // shaping step

		if ((cp >= 0x0600 && cp <= 0x06FF) ||   // shaping step
		    (cp >= 0x0750 && cp <= 0x077F) ||
		    (cp >= 0x08A0 && cp <= 0x08FF) ||
		    (cp >= 0xFB50 && cp <= 0xFDFF) ||
		    (cp >= 0xFE70 && cp <= 0xFEFF))
		{
			hasArabic = true;
			continue;
		}

		// HarfBuzz is not a bidi algorithm. Keep mixed Latin/digit lines on
		// the existing FriBidi path instead of reversing the Latin run.
		if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9'))   // shaping step
			return false;                                                                       // shaping step

		if (substituableChars.find(cp) != substituableChars.cend())   // shaping step
			return false;                                             // shaping step
	}

	return hasArabic;   // shaping step
}

bool Font::shapeLine(const std::string& line, FT_Face face, std::vector<ShapedGlyph>& out)   // shaping step
{
	out.clear();
	if (line.empty() || face == nullptr || face->size == nullptr)   // shaping step
		return false;                                               // shaping step

	const float unitsPerEm = face->units_per_EM > 0 ? (float)face->units_per_EM : 1.0f;   // shaping step
	const float ppemX = (float)face->size->metrics.x_ppem;                                // shaping step
	const float ppemY = (float)face->size->metrics.y_ppem;                                // shaping step

	hb_font_t* font = hb_ft_font_create_referenced(face);   // shaping step
	if (font == nullptr)                                    // shaping step
		return false;                                       // shaping step

	hb_buffer_t* buffer = hb_buffer_create();
	hb_buffer_add_utf8(buffer, line.c_str(), (int)line.length(), 0, (int)line.length());
	hb_buffer_set_direction(buffer, HB_DIRECTION_RTL);
	hb_buffer_guess_segment_properties(buffer);

	hb_shape(font, buffer, nullptr, 0);

	unsigned int count = 0;
	hb_glyph_info_t* info = hb_buffer_get_glyph_infos(buffer, &count);
	hb_glyph_position_t* positions = hb_buffer_get_glyph_positions(buffer, &count);

	for (unsigned int i = 0; i < count; i++)
	{
		ShapedGlyph glyph;
		glyph.glyphIndex = info[i].codepoint;
		glyph.xAdvance = positions[i].x_advance * ppemX / unitsPerEm;
		glyph.yAdvance = positions[i].y_advance * ppemY / unitsPerEm;
		glyph.xOffset = positions[i].x_offset * ppemX / unitsPerEm;
		glyph.yOffset = positions[i].y_offset * ppemY / unitsPerEm;
		out.push_back(glyph);
	}

	hb_buffer_destroy(buffer);
	hb_font_destroy(font);
	return !out.empty();
}

Vector2f Font::measureShapedText(const std::string& text, float lineSpacing, float letterSpacing)
{
	const float lineHeight = getHeight(lineSpacing);
	float highestWidth = 0.0f;
	float y = 0.0f;

	size_t start = 0;
	while (start <= text.length())
	{
		const size_t end = text.find('\n', start);
		const std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
		y += lineHeight;

		int faceIndex = 0;
		FT_Face face = nullptr;
		size_t cursor = 0;
		while (cursor < line.length())
		{
			const unsigned int cp = Utils::String::chars2Unicode(line, cursor);
			if ((cp >= 0x0600 && cp <= 0x06FF) || (cp >= 0x0750 && cp <= 0x077F) ||
			    (cp >= 0x08A0 && cp <= 0x08FF) || (cp >= 0xFB50 && cp <= 0xFDFF) ||
			    (cp >= 0xFE70 && cp <= 0xFEFF))
			{
				face = getFaceForChar(cp, &faceIndex);
				break;
			}
		}

		if (face != nullptr)
		{
			std::vector<ShapedGlyph> glyphs;
			if (shapeLine(line, face, glyphs))
			{
				float width = 0.0f;
				for (const ShapedGlyph& glyph : glyphs)
					width += glyph.xAdvance + letterSpacing;
				highestWidth = Math::max(highestWidth, width);
			}
		}

		if (end == std::string::npos)
			break;
		start = end + 1;
	}

	return Vector2f(highestWidth, y);
}
#endif
