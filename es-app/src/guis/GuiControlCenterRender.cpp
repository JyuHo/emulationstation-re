#include "guis/GuiControlCenter.h"

#include "es_rust_ui_more.h"
#include "guis/GuiControlCenterColors.h"
#include "renderers/Renderer.h"

#include <algorithm>

static void drawShape(const EsPanelShape* shape)
{
	const auto& [x, y] = shape->place;
	const auto& [width, height] = shape->size;
	if (shape->radius > 0.0f)
		Renderer::drawRoundRect(x, y, width, height, shape->radius, shape->top);
	else
		Renderer::drawRect(x, y, width, height, shape->top, shape->bottom, true);
}

// What is drawn is decided in Rust, see es_rust_panel_drawing.h.
void GuiControlCenter::render(const Transform4x4f& parentTrans)
{
	const auto percent = [](const EsMemory& usage)
	{ return es_control_center_memory_percent(usage.total, usage.percent); };

	EsPanelState state = {};
	state.height = mSize.y();
	state.selector = ControlCenterColors::selector();
	state.selected = ControlCenterColors::selected();
	state.warning = ControlCenterColors::WARNING;
	state.ram = percent(mRam.usage);
	state.vram = percent(mVram.usage);
	es_panel_fill_state(&mPanel, &state);

	std::vector<uint32_t> buttons;
	const int count = static_cast<int>(mShortcuts.size());
	for (int i = mLayout.firstShortcut; i < std::min(mLayout.firstShortcut + mLayout.seenShortcuts, count); ++i)
		buttons.push_back(static_cast<uint32_t>(mShortcuts[i].buttons.size()));

	const Transform4x4f trans = parentTrans * getTransform();
	Renderer::setMatrix(trans);

	// A light scrim keeps the panel readable without hiding the game.
	Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x00000030);
	es_side_panel_under(&mLayout, &state, { buttons.data(), buttons.size() }, drawShape);

	GuiComponent::render(parentTrans);

	Renderer::setMatrix(trans);
	es_side_panel_over(&mLayout, &state, drawShape);
}
