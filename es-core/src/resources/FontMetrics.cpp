#include "resources/Font.h"

#include "es_rust.h"
#include "resources/FontInternal.h"
#include "utils/RustText.h"

namespace
{
	Vector2f toVector(const EsTextSize& size)
	{
		return Vector2f(size.width, size.height);
	}
}   // namespace

// What the Rust code asks to this font (es-utils/src/text_layout.rs)
EsFont Font::layoutFont(float lineSpacing, float letterSpacing)
{
	auto advance = [](void* font, uint32_t letter, float* out)
	{
		const Glyph* glyph = static_cast<Font*>(font)->getGlyph(letter);
		if (glyph != nullptr)
			*out = glyph->advance.x();
		return glyph != nullptr;
	};

	return { this, advance, isSubstituable, letterSpacing, getHeight(lineSpacing) };
}

Vector2f Font::sizeText(const std::string& text, float lineSpacing, float letterSpacing)
{
#ifdef HAVE_HARFBUZZ
	if (needsShaping(text))   // Arabic
		return measureShapedText(text, lineSpacing, letterSpacing);
#endif

	const EsFont font = layoutFont(lineSpacing, letterSpacing);
	return toVector(es_text_size(Utils::RustText::view(text), &font));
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

// Breaks up a normal string with newlines to make it fit maxWidth
std::string Font::wrapText(const std::string& text, float maxWidth, float letterSpacing)
{
	const EsFont font = layoutFont(1.0f, letterSpacing);
	std::string out;
	es_text_wrap(Utils::RustText::view(text), maxWidth, &font, &out, Utils::RustText::append);
	return out;
}

Vector2f Font::sizeWrappedText(const std::string& text, float xLen, float lineSpacing, float letterSpacing)
{
	auto wrapped = wrapText(text, xLen, letterSpacing);
	return sizeText(wrapped, lineSpacing, letterSpacing);
}

Vector2f Font::getWrappedTextCursorOffset(const std::string& text, float xLen, size_t stop, float lineSpacing, float letterSpacing)
{
	const EsFont font = layoutFont(lineSpacing, letterSpacing);
	return toVector(es_text_cursor_place(Utils::RustText::view(text), stop, xLen, &font));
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
