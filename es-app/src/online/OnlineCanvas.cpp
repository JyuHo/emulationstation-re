#include "online/OnlineCanvas.h"

#include "math/Vector2i.h"

#include <algorithm>
#include <array>
#include <cmath>

using Renderer::Vertex;

namespace
{
	// "points" go around a shape without a hollow
	template <size_t Count>
	void drawShape(const std::array<Vector2f, Count>& points, unsigned int color)
	{
		std::array<Vertex, Count> vertices;
		for (size_t i = 0; i < Count; i++)
			vertices[i] = Vertex(points[i], Vector2f::Zero(), Renderer::convertColor(color));
		Renderer::bindTexture(0);
		Renderer::drawTriangleFan(vertices.data(), static_cast<unsigned int>(Count));
	}
}   // namespace

void OnlineCanvas::begin(const Transform4x4f& transform)
{
	const auto width = static_cast<float>(Renderer::getScreenWidth());
	const auto height = static_cast<float>(Renderer::getScreenHeight());
	mTransform = transform;
	mUnit = std::min(width / WIDTH, height / HEIGHT);
	mLeft = std::floor((width - WIDTH * mUnit) / 2);
	mTop = std::floor((height - HEIGHT * mUnit) / 2);
	Renderer::setMatrix(mTransform);
}

OnlineArea OnlineCanvas::screen() const
{
	const float left = mLeft / mUnit;
	const float top = mTop / mUnit;
	return { -left - 1, -top - 1, WIDTH + 2 * left + 2, HEIGHT + 2 * top + 2 };
}

Renderer::Rect OnlineCanvas::toScreen(const OnlineArea& area) const
{
	const auto pixel = [](float value)
	{ return static_cast<int>(std::lround(value)); };
	const int left = pixel(mLeft + area.x * mUnit);
	const int top = pixel(mTop + area.y * mUnit);
	return { left, top, pixel(mLeft + (area.x + area.w) * mUnit) - left, pixel(mTop + (area.y + area.h) * mUnit) - top };
}

void OnlineCanvas::fill(const OnlineArea& area, unsigned int color) const
{
	const auto place = toScreen(area);
	Renderer::drawRect(static_cast<float>(place.x), static_cast<float>(place.y), static_cast<float>(place.w), static_cast<float>(place.h), color);
}

void OnlineCanvas::card(const OnlineArea& area, unsigned int color, float cut) const
{
	const auto place = toScreen(area);
	const auto left = static_cast<float>(place.x);
	const auto top = static_cast<float>(place.y);
	const float right = left + static_cast<float>(place.w);
	const float bottom = top + static_cast<float>(place.h);
	const float corner = cut * mUnit;
	drawShape<6>({ { { left + corner, top }, { right, top }, { right, bottom - corner }, { right - corner, bottom }, { left, bottom }, { left, top + corner } } }, color);
}

void OnlineCanvas::stripes(const OnlineArea& area, float width) const
{
	constexpr unsigned int shade = 0x0000001CU;
	const float lean = area.h * 0.32F;
	Renderer::pushClipRect(toScreen(area));
	const int count = static_cast<int>((area.w + lean) / (2 * width)) + 1;
	for (int i = 0; i < count; i++)
	{
		const float left = mLeft + (area.x + static_cast<float>(2 * i) * width) * mUnit;
		const float top = mTop + area.y * mUnit;
		const float bottom = top + area.h * mUnit;
		drawShape<4>({ { { left, top }, { left + width * mUnit, top }, { left + (width - lean) * mUnit, bottom }, { left - lean * mUnit, bottom } } }, shade);
	}
	Renderer::popClipRect();
}

void OnlineCanvas::slope(const OnlineArea& area, float top, float bottom, unsigned int color) const
{
	const float right = mLeft + (area.x + area.w) * mUnit;
	const float high = mTop + area.y * mUnit;
	const float low = high + area.h * mUnit;
	drawShape<4>({ { { mLeft + top * mUnit, high }, { right, high }, { right, low }, { mLeft + bottom * mUnit, low } } }, color);
}
