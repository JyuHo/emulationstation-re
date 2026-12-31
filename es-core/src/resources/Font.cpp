#include "resources/Font.h"

#include "renderers/Renderer.h"
#include "resources/FontHost.h"
#include "resources/FontLibrary.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "es_rust_core_socle.h"

using Utils::RustText::view;

namespace
{
	Vector2f toVector(const EsTextSize& size)
	{
		return Vector2f(size.width, size.height);
	}
}   // namespace

std::shared_ptr<Font> Font::get(int size, const std::string& path, bool menuScaling)
{
	const std::string file = Utils::FileSystem::getCanonicalPath(path);
	const float scale = menuScaling ? Renderer::ScreenSettings::menuFontScale() : Renderer::ScreenSettings::fontScale();

	EsCoreFontChoice choice = {};
	std::string fontPath;
	es_core_font_choice(size, scale, view(file), view(getDefaultPath()), &choice, &fontPath, Utils::RustText::append);
	return std::shared_ptr<Font>(new Font(choice.size, choice.drawn, fontPath));
}

Font::Font(int size, int drawn, const std::string& path)
    : mSize(drawn), mPath(path), mFont(es_font_share(FontHost::fonts(), view(path), size, drawn))
{
}

Font::~Font()
{
	es_font_close(mFont);
}

void Font::unloadAll()
{
	es_fonts_unload_all(FontHost::fonts());
}

void Font::reloadAll()
{
	es_fonts_reload_all(FontHost::fonts());
}

void Font::reload()
{
	es_font_reload(mFont);
}

void Font::keepOnce() const
{
	es_fonts_keep_once(FontHost::fonts(), mFont);
}

bool Font::isSame(const Font& other) const
{
	return es_font_is_same(mFont, other.mFont);
}

size_t Font::getTotalMemoryUsage()
{
	return es_fonts_memory(FontHost::fonts());
}

int Font::getSize() const
{
	return mSize;
}

float Font::getHeight(float lineSpacing) const
{
	return es_font_line(mFont, lineSpacing);
}

float Font::getLetterHeight()
{
	return es_font_letter_height(mFont);
}

float Font::getAlphabetWidth()
{
	if (mAlphabetWidth < 0.0f)
		mAlphabetWidth = sizeText("ABCDEFGHIJKLMNOPQRSTUVWXYZ").x();
	return mAlphabetWidth;
}

Vector2f Font::sizeText(const std::string& text, float lineSpacing, float letterSpacing)
{
	return toVector(es_font_text_size(mFont, view(text), lineSpacing, letterSpacing));
}

std::string Font::wrapText(const std::string& text, float xLen, float letterSpacing)
{
	std::string out;
	es_font_wrap(mFont, view(text), xLen, letterSpacing, &out, Utils::RustText::append);
	return out;
}

Vector2f Font::sizeWrappedText(const std::string& text, float xLen, float lineSpacing, float letterSpacing)
{
	return sizeText(wrapText(text, xLen, letterSpacing), lineSpacing, letterSpacing);
}

Vector2f Font::getWrappedTextCursorOffset(const std::string& text, float xLen, size_t cursor, float lineSpacing, float letterSpacing)
{
	return toVector(es_font_cursor_place(mFont, view(text), cursor, xLen, lineSpacing, letterSpacing));
}

std::string Font::processRTLText(const std::string& text)
{
	return FontLibrary::orderFromRight(text);
}
