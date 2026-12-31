#include "guis/GuiOnline.h"

// How the home of ES-ONLINE looks
namespace
{
	OnlineArea toArea(const EsOnlineArea& area)
	{
		return { area.x, area.y, area.w, area.h };
	}
}   // namespace

void GuiOnline::draw(OnlineCanvas& canvas)
{
	const OnlineArea screen = canvas.screen();
	const EsOnlineArea esScreen = { screen.x, screen.y, screen.w, screen.h };

	std::vector<uint32_t> colors;
	colors.reserve(mPanels.size());
	for (const Panel& panel : mPanels)
		colors.push_back(panel.color);

	std::vector<EsOnlineHomePanel> layouts;
	layouts.reserve(mPanels.size());
	es_online_home_layout(esScreen, colors.data(), mOpenness.data(), std::min(colors.size(), mOpenness.size()), !mWaiting.empty(), &layouts,
	    [](void* out, size_t, const EsOnlineHomePanel* panel)
	    { static_cast<std::vector<EsOnlineHomePanel>*>(out)->push_back(*panel); });

	for (size_t i = 0; i < mPanels.size() && i < layouts.size(); i++)
	{
		const OnlineArea area = toArea(layouts[i].area);
		drawPanel(canvas, mPanels[i], layouts[i]);
		onClick(area, [this, i]
		    {
			    if (mCursor == i)
				    choose();
			    else
				    mCursor = i; });
	}
	drawHeader(canvas, "ES-ONLINE");
}

void GuiOnline::drawPanel(OnlineCanvas& canvas, const Panel& panel, const EsOnlineHomePanel& layout)
{
	const OnlineArea body = toArea(layout.body);
	canvas.fill(body, layout.shade);
	canvas.stripes(body, 90);
	panel.drawPicture(canvas, toArea(layout.picture));

	const unsigned int nameColor = layout.isOpen ? OnlineColor::LIGHT : OnlineColor::GREY;
	canvas.text(panel.name, toArea(layout.name), { layout.nameSize, nameColor, ALIGN_LEFT, true });
	if (layout.detailsKind == EsOnlineDetailsKind::Closed)
		canvas.paragraph(panel.details, toArea(layout.details), { layout.detailsSize, OnlineColor::GREY });
	else if (layout.detailsKind == EsOnlineDetailsKind::Open)
	{
		canvas.text(panel.details, toArea(layout.details), { layout.detailsSize, OnlineColor::LIGHT });
		if (layout.waitingShown)
		{
			canvas.fill(toArea(layout.waitingDot), OnlineColor::GREEN);
			canvas.text(mWaiting, toArea(layout.waitingText), { 32, OnlineColor::LIGHT });
		}
	}
}
