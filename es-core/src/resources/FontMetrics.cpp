#include "resources/Font.h"

#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "math/Misc.h"
#include "LocaleES.h"

#include "ResourceManager.h"
#include "TextureResource.h"   // measure
#include "Settings.h"
#include "ImageIO.h"
#include <algorithm>
#include "math/Transform4x4f.h"   // measure

#ifdef HAVE_FRIBIDI   // measure
#include <fribidi.h>
#endif   // measure

#ifdef HAVE_HARFBUZZ   // measure
#include <hb.h>
#include <hb-ft.h>
#endif   // measure

#include "resources/FontInternal.h"

Vector2f Font::sizeText(const std::string& text, float lineSpacing, float letterSpacing)   // text metric
{
#ifdef HAVE_HARFBUZZ                                                  // measure
	if (needsShaping(text))                                           // Arabic/Hangul shaping
		return measureShapedText(text, lineSpacing, letterSpacing);   // text metric
#endif                                                                // measure

	float lineWidth = 0.0f;      // text metric
	float highestWidth = 0.0f;   // text metric

	const float lineHeight = getHeight(lineSpacing);   // text metric

	float y = lineHeight;   // text metric

	size_t i = 0;
	while (i < text.length())   // measure
	{
		unsigned int character = Utils::String::chars2Unicode(text, i);   // advances i

		if (substituableChars.find(character) != substituableChars.cend())   // fallback glyph
		{
			lineWidth += lineHeight + letterSpacing;   // text metric
			continue;
		}

		if (character == '\n')   // line break
		{
			if (lineWidth > highestWidth)   // widest line
				highestWidth = lineWidth;   // text metric

			lineWidth = 0.0f;   // text metric
			y += lineHeight;    // text metric
		}

		Glyph* glyph = getGlyph(character);   // text metric
		if (glyph)                            // text metric
		{
			lineWidth += glyph->advance.x();   // text metric
			if (character != '\n')             // measure
				lineWidth += letterSpacing;    // text metric
		}
	}

	if (lineWidth > highestWidth)   // text metric
		highestWidth = lineWidth;   // text metric

	return Vector2f(highestWidth, y);   // text metric
}

float Font::getHeight(float lineSpacing) const   // text metric
{
	return mMaxGlyphHeight * lineSpacing;   // font height
}

float Font::getLetterHeight()
{
	Glyph* glyph = getGlyph('S');
	if (glyph != nullptr)              // measure
		return glyph->glyphSize.y();   // measure

	return mSize;   // measure
}

// Thanks eagle0wl'PR @ Retropie EmulationStation https://github.com/RetroPie/EmulationStation/pull/269/files
// Breaks up a normal string with newlines to make it fit xLen
std::string Font::wrapText(std::string text, float maxWidth, float letterSpacing)   // measure
{
	std::string out;

	int lastCursor = 0;

	while (text.length() > 0)   // find next cut-point
	{
		size_t cursor = 0;
		float lineWidth = 0.0f;
		size_t lastWhiteSpace = 0;
		while (lineWidth < maxWidth && cursor < text.length())   // measure
		{
			lastCursor = cursor;
			unsigned int c = Utils::String::chars2Unicode(text, cursor);   // measure

			if (c == (unsigned int)'\n' || c == (unsigned int)'\r')   // explicit break
				lineWidth = 0.0f;
			else
			{
				Glyph* glyph = getGlyph(c);
				if (glyph)                                             // measure
					lineWidth += glyph->advance.x() + letterSpacing;   // measure
			}

			if (isWhiteSpace(c))   // wrap point
				lastWhiteSpace = cursor;
		}

		if (cursor == text.length())   // arrived at end of text.
		{
			out += text;    // measure
			text.erase();   // measure
		}
		else   // need to cut at last whitespace or lacking that, the previous cursor.
		{
			size_t cut = (lastWhiteSpace != 0) ? lastWhiteSpace : lastCursor;
			if (cut == 0)
				break;

			out += text.substr(0, cut) + "\n";
			text.erase(0, cut);
			lineWidth = 0.0f;   // NOLINT(clang-analyzer-deadcode.DeadStores): reset for the next line
		}
	}

	return out;
}

Vector2f Font::sizeWrappedText(const std::string& text, float xLen, float lineSpacing, float letterSpacing)
{
	auto wrapped = wrapText(text, xLen, letterSpacing);
	return sizeText(wrapped, lineSpacing, letterSpacing);
}

Vector2f Font::getWrappedTextCursorOffset(const std::string& text, float xLen, size_t stop, float lineSpacing, float letterSpacing)
{
	std::string wrappedText = wrapText(text, xLen, letterSpacing);

	float lineWidth = 0.0f;
	float y = 0.0f;

	size_t wrapCursor = 0;
	size_t cursor = 0;
	while (cursor < stop)
	{
		unsigned int wrappedCharacter = Utils::String::chars2Unicode(wrappedText, wrapCursor);
		unsigned int character = Utils::String::chars2Unicode(text, cursor);

		if (wrappedCharacter == '\n' && character != '\n')
		{
			// this is where the wordwrap inserted a newline
			// reset lineWidth and increment y, but don't consume a cursor character
			lineWidth = 0.0f;
			y += getHeight(lineSpacing);

			cursor = Utils::String::prevCursor(text, cursor);   // unconsume
			continue;
		}

		if (character == '\n')
		{
			lineWidth = 0.0f;
			y += getHeight(lineSpacing);
			continue;
		}

		Glyph* glyph = getGlyph(character);
		if (glyph)
			lineWidth += glyph->advance.x() + letterSpacing;
	}

	return Vector2f(lineWidth, y);
}

//=============================================================================================================
// TextCache
//=============================================================================================================

float Font::getNewlineStartOffset(const std::string& text, const unsigned int& charStart, const float& xLen, const Alignment& alignment, float letterSpacing)
{
	switch (alignment)
	{
	case ALIGN_LEFT:
		return 0;
	case ALIGN_CENTER:
	{
		size_t endChar = text.find('\n', charStart);
		return (xLen - sizeText(text.substr(charStart, endChar != std::string::npos ? endChar - charStart : endChar), 1.5f, letterSpacing).x()) / 2.0f;
	}
	case ALIGN_RIGHT:
	{
		size_t endChar = text.find('\n', charStart);
		return xLen - (sizeText(text.substr(charStart, endChar != std::string::npos ? endChar - charStart : endChar), 1.5f, letterSpacing).x());
	}
	default:
		return 0;
	}
}
