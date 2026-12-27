#include "guis/GuiOnline.h"

#include <cmath>
#include <numeric>

// How the home of ES-ONLINE looks
namespace
{
	constexpr float LABEL = 690;   // where the names start

	float between(float closed, float open, float openness)
	{
		return closed + (open - closed) * openness;
	}

	float smooth(float value)
	{
		return value * value * (3 - 2 * value);
	}

	// Darker when the panel is closed
	unsigned int shade(unsigned int color, float openness)
	{
		return Renderer::mixColors(color, OnlineColor::GROUND, between(0.45F, 0, openness));
	}
}   // namespace

void GuiOnline::draw(OnlineCanvas& canvas)
{
	const OnlineArea screen = canvas.screen();
	// while one opens and another one closes, they still fill the screen
	std::vector<float> widths;
	widths.reserve(mOpenness.size());
	for (const float openness : mOpenness)
		widths.push_back(between(360, 840, smooth(openness)));
	const float ratio = screen.w / std::accumulate(widths.cbegin(), widths.cend(), 0.0F);

	float left = screen.x;
	for (size_t i = 0; i < mPanels.size(); i++)
	{
		const float width = widths[i] * ratio;
		const OnlineArea area = { left, screen.y, width, screen.h };
		drawPanel(canvas, mPanels[i], area, smooth(mOpenness[i]));
		onClick(area, [this, i]
		    {
			    if (mCursor == i)
				    choose();
			    else
				    mCursor = i; });
		left += width;
	}
	drawHeader(canvas, "ES-ONLINE");
}

void GuiOnline::drawPanel(OnlineCanvas& canvas, const Panel& panel, const OnlineArea& area, float openness)
{
	const float floor = LABEL - 30;
	canvas.fill({ area.x, area.y, area.w, floor - area.y }, shade(panel.color, openness));
	canvas.stripes({ area.x, area.y, area.w, floor - area.y }, 90);
	const float width = between(270, 640, openness);
	const float height = between(260, 400, openness);
	panel.drawPicture(canvas, { area.x + (area.w - width) / 2, floor - height, width, height });

	const float margin = between(30, 80, openness);
	const float room = area.w - 2 * margin;
	const bool isOpen = openness > 0.5F;
	// steps, so that the letters are not made again for each frame
	const float size = isOpen ? 110 : 46;
	canvas.text(panel.name, { area.x + margin, LABEL, room, isOpen ? 130.0F : 60.0F }, { size, isOpen ? OnlineColor::LIGHT : OnlineColor::GREY, ALIGN_LEFT, true });
	if (openness == 0)
		canvas.paragraph(panel.details, { area.x + margin, LABEL + 64, room, 90 }, { 29, OnlineColor::GREY });
	else if (openness == 1)
	{
		canvas.text(panel.details, { area.x + margin, LABEL + 138, room, 50 }, { 38, OnlineColor::LIGHT });
		if (&panel == &mPanels.front() && !mWaiting.empty())
		{
			canvas.fill({ area.x + margin, LABEL + 208, 20, 20 }, OnlineColor::GREEN);
			canvas.text(mWaiting, { area.x + margin + 36, LABEL + 196, room - 36, 44 }, { 32, OnlineColor::LIGHT });
		}
	}
}
