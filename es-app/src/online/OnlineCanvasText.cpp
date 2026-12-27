#include "online/OnlineCanvas.h"

#include <algorithm>
#include <cmath>

// The texts of the pages. They are only built again when they change
namespace
{
	constexpr const char* TITLE_FONT = ":/ChakraPetch-Bold.ttf";
	constexpr float SPACING = 1.2F;   // between two lines
	constexpr size_t MOST_LINES = 200;
}   // namespace

const std::shared_ptr<Font>& OnlineCanvas::font(const OnlineStyle& style, float size)
{
	const int pixels = std::max(8, static_cast<int>(size * mUnit));
	auto& font = mFonts[{ pixels, style.isTitle }];
	if (font == nullptr)
		font = Font::get(pixels, style.isTitle ? TITLE_FONT : Font::getDefaultPath());
	return font;
}

const OnlineCanvas::Line& OnlineCanvas::line(const std::string& text, const OnlineStyle& style, float width, bool isWrapped)
{
	// a counter would add a text each second
	if (mLines.size() > MOST_LINES)
		mLines.clear();

	Line& line = mLines[{ text, style.color, static_cast<int>(style.size * mUnit * 4), static_cast<int>(width * mUnit), isWrapped }];
	if (line.cache != nullptr && line.font->getPath() == font(style, style.size)->getPath())
		return line;

	const float room = width * mUnit;
	std::string shown = text;
	line.font = font(style, style.size);
	if (isWrapped)
		shown = line.font->wrapText(text, room * 0.92F);   // it measures the letters a little too short
	else if (const float length = line.font->sizeText(text, SPACING).x(); length > room)
		line.font = font(style, style.size * room / length);
	line.size = line.font->sizeText(shown, SPACING);
	line.cache.reset(line.font->buildTextCache(shown, Vector2f::Zero(), style.color, isWrapped ? room : 0.0F, isWrapped ? style.align : ALIGN_LEFT, SPACING));
	return line;
}

void OnlineCanvas::draw(const Line& line, float x, float y) const
{
	Transform4x4f place = mTransform;
	place.translate(std::round(x), std::round(y));
	Renderer::setMatrix(place);
	line.font->renderTextCache(line.cache.get());
	Renderer::setMatrix(mTransform);
}

void OnlineCanvas::text(const std::string& text, const OnlineArea& area, const OnlineStyle& style)
{
	if (text.empty())
		return;
	const Line& made = line(text, style, area.w, false);
	const float left = mLeft + area.x * mUnit;
	const float rest = area.w * mUnit - made.size.x();
	const float shift = style.align == ALIGN_CENTER ? rest / 2 : (style.align == ALIGN_RIGHT ? rest : 0);
	draw(made, left + shift, mTop + area.y * mUnit + (area.h * mUnit - made.size.y()) / 2);
}

float OnlineCanvas::paragraph(const std::string& text, const OnlineArea& area, const OnlineStyle& style)
{
	if (text.empty())
		return 0;
	const Line& made = line(text, style, area.w, true);
	draw(made, mLeft + area.x * mUnit, mTop + area.y * mUnit);
	return made.size.y() / mUnit;
}
