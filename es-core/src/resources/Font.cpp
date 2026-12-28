#include "resources/Font.h"

#include "renderers/Renderer.h"
#include "resources/FontHost.h"
#include "resources/FontLibrary.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <map>
#include <utility>

using Utils::RustText::view;

namespace
{
	std::map<std::pair<std::string, int>, std::weak_ptr<Font>> openFonts;

	Vector2f toVector(const EsTextSize& size)
	{
		return Vector2f(size.width, size.height);
	}
}   // namespace

std::shared_ptr<Font> Font::get(int size, const std::string& path, bool menuScaling)
{
	const std::string file = Utils::FileSystem::getCanonicalPath(path);
	const float scale = menuScaling ? Renderer::ScreenSettings::menuFontScale() : Renderer::ScreenSettings::fontScale();
	const auto scaledSize = static_cast<int>(static_cast<float>(size) * scale);

	std::weak_ptr<Font>& known = openFonts[{ file.empty() ? getDefaultPath() : file, scaledSize }];
	std::shared_ptr<Font> font = known.lock();
	if (font == nullptr)
	{
		const int asked = scale > 0.0f ? scaledSize : size;
		font = std::shared_ptr<Font>(new Font(asked == 0 ? 2 : asked, file.empty() ? getDefaultPath() : file));
		known = font;
		ResourceManager::getInstance()->addReloadable(font);
	}
	return font;
}

Font::Font(int size, const std::string& path)
    : mSize(size), mPath(path), mFont(es_font_open(FontHost::fonts(), view(path), size))
{
}

Font::~Font()
{
	es_font_close(mFont);
}

bool Font::unload()
{
	return es_font_unload(mFont);
}

void Font::reload()
{
	es_font_reload(mFont);
}

size_t Font::getMemoryUsage() const
{
	return es_font_memory(mFont);
}

size_t Font::getTotalMemoryUsage()
{
	std::erase_if(openFonts, [](const auto& font)
	    { return font.second.expired(); });

	size_t total = 0;
	for (const auto& [key, font] : openFonts)
		total += font.lock()->getMemoryUsage();
	return total;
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
