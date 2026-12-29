#include "resources/Font.h"

#include "Log.h"
#include "es_rust_fonts.h"
#include "math/Transform4x4f.h"
#include "components/RustCanvas.h"
#include "utils/RustText.h"

TextCache* Font::buildTextCache(const std::string& text, float offsetX, float offsetY, unsigned int color, float letterSpacing)
{
	return buildTextCache(text, Vector2f(offsetX, offsetY), color, 0.0f, ALIGN_LEFT, 1.5f, letterSpacing);
}

TextCache* Font::buildTextCache(const std::string& text, Vector2f offset, unsigned int color, float xLen, Alignment alignment, float lineSpacing, float letterSpacing)
{
	const EsTextStyle style = { { offset.x(), offset.y() }, xLen, lineSpacing, letterSpacing, color, static_cast<uint8_t>(alignment) };
	return new TextCache(es_font_write(mFont, Utils::RustText::view(text), &style));
}

void Font::renderTextCache(TextCache* cache, bool verticesChanged)
{
	if (cache != nullptr)
		es_drawn_text_draw(cache->mText, cache->shader(), verticesChanged);
	else
		LOG(LogError) << "Attempted to draw nullptr TextCache!";
}

void Font::renderTextCacheEx(TextCache* cache, const Transform4x4f& parentTrans, unsigned int mGlowSize, unsigned int mGlowColor, Vector2f& mGlowOffset, unsigned char mOpacity)
{
	const EsTextGlow glow = { mGlowSize, mGlowColor, { mGlowOffset.x(), mGlowOffset.y() }, mOpacity };
	using Matrix = float[16];
	const auto* matrix = reinterpret_cast<const Matrix*>(rustNumbers(parentTrans));
	es_drawn_text_draw_at(cache->mText, matrix, &glow, cache->shader());
}

void Font::renderGradientTextCache(TextCache* cache, unsigned int colorTop, unsigned int colorBottom, bool /*horz*/)
{
	if (cache != nullptr)
		es_drawn_text_draw_gradient(cache->mText, colorTop, colorBottom);
	else
		LOG(LogError) << "Attempted to draw nullptr TextCache!";
}

TextCache::TextCache(EsDrawnText* text)
    : mText(text)
{
	const EsTextSize size = es_drawn_text_size(text);
	metrics.size = Vector2f(size.width, size.height);
}

TextCache::~TextCache()
{
	es_drawn_text_close(mText);
}

void TextCache::setColor(unsigned int color)
{
	es_drawn_text_set_color(mText, color, nullptr);
}

void TextCache::setColors(unsigned int color, unsigned int extraColor)
{
	es_drawn_text_set_color(mText, color, &extraColor);
}

void TextCache::setCustomShader(Renderer::ShaderInfo* shader)
{
	if (shader != nullptr)
		mShader = *shader;
	else
		mShader.path.clear();
}

const Renderer::ShaderInfo* TextCache::shader() const
{
	return mShader.path.empty() ? nullptr : &mShader;
}
