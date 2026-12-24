#include "online/OnlineCanvas.h"
#include "resources/TextureResource.h"

#include <algorithm>
#include <array>

// The pictures of the pages: ours, and the ones of the games
const std::shared_ptr<TextureResource>& OnlineCanvas::texture(const std::string& file, bool isSharp)
{
	auto& texture = mTextures[file];
	if (texture == nullptr)
		texture = TextureResource::get(file, false, !isSharp, isSharp);
	return texture;
}

void OnlineCanvas::quad(const OnlineArea& area, const OnlineArea& source, unsigned int tint) const
{
	const float left = mLeft + area.x * mUnit;
	const float top = mTop + area.y * mUnit;
	const float right = left + area.w * mUnit;
	const float bottom = top + area.h * mUnit;
	const unsigned int color = Renderer::convertColor(tint);
	// the first line of a picture is the last one of its texture
	const float high = 1 - source.y;
	const float low = 1 - source.y - source.h;
	const std::array<Renderer::Vertex, 4> corners = { {
		{ { left, top }, { source.x, high }, color },
		{ { left, bottom }, { source.x, low }, color },
		{ { right, top }, { source.x + source.w, high }, color },
		{ { right, bottom }, { source.x + source.w, low }, color },
	} };
	Renderer::drawTriangleStrips(corners.data(), static_cast<unsigned int>(corners.size()));
}

void OnlineCanvas::sprite(const std::string& file, const OnlineArea& area, bool isMirrored, unsigned int tint)
{
	const auto& image = texture(file, true);
	if (!image->bind() || image->getSize().x() == 0)
		return;
	const auto width = static_cast<float>(image->getSize().x());
	const auto height = static_cast<float>(image->getSize().y());
	const float scale = std::min(area.w / width, area.h / height);
	const OnlineArea place = { area.x + (area.w - width * scale) / 2, area.y + area.h - height * scale, width * scale, height * scale };
	quad(place, isMirrored ? OnlineArea{ 1, 0, -1, 1 } : OnlineArea{ 0, 0, 1, 1 }, tint);
}

bool OnlineCanvas::picture(const std::string& file, const OnlineArea& area, unsigned int tint)
{
	if (file.empty())
		return false;
	const auto& image = texture(file, false);
	if (!image->bind() || image->getSize().x() == 0)
		return false;
	const float shape = static_cast<float>(image->getSize().x()) / static_cast<float>(image->getSize().y());
	const float wanted = area.w / area.h;
	OnlineArea source = { 0, 0, 1, 1 };
	if (shape > wanted)
	{
		source.w = wanted / shape;
		source.x = (1 - source.w) / 2;
	}
	else
	{
		source.h = shape / wanted;
		source.y = (1 - source.h) / 2;
	}
	quad(area, source, tint);
	return true;
}
