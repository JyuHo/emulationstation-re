#include "guis/GuiControlCenter.h"

#include "es_rust_panel_drawing.h"
#include "renderers/Renderer.h"

#include <algorithm>
#include <vector>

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
	EsPanelState state = {};
	state.height = mSize.y();
	state.selector = mSelectorColor;
	state.selected = mSelectedColor;
	state.warning = mWarningColor;
	state.volume = mVolume;
	state.ram = mRamAvailable ? std::max(mRamPercent, 0) : -1;
	state.vram = mVramAvailable ? std::max(mVramPercent, 0) : -1;
	state.saves = std::min(VisibleSaveRows, saveItemCount());
	state.hasNewSave = canCreateState() && mSaveOffset == 0;
	state.isDeleting = mConfirmDelete;
	state.page = static_cast<uint8_t>(mPage);
	state.selectedRow = -1;
	if (mPage == Page::Main && mainRowCount() > 0)
		state.selectedRow = mMainSelected;
	else if (mPage == Page::SaveStates && saveItemCount() > 0)
		state.selectedRow = mSaveSelected - mSaveOffset;

	const auto volumeRow = std::find(mMainRows.cbegin(), mMainRows.cend(), Row::Volume);
	state.volumeRow = mVolumeAvailable && volumeRow != mMainRows.cend() ? static_cast<int>(volumeRow - mMainRows.cbegin()) : -1;

	std::vector<uint32_t> buttons;
	for (int i = mLayout.firstShortcut; i < std::min(mLayout.firstShortcut + mLayout.seenShortcuts, shortcutCount()); ++i)
		buttons.push_back(static_cast<uint32_t>(mShortcutIcons[i].size()));

	const Transform4x4f trans = parentTrans * getTransform();
	Renderer::setMatrix(trans);

	// A light scrim keeps the panel readable without hiding the game.
	Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x00000030);
	es_side_panel_under(&mLayout, &state, { buttons.data(), buttons.size() }, drawShape);

	GuiComponent::render(parentTrans);

	Renderer::setMatrix(trans);
	es_side_panel_over(&mLayout, &state, drawShape);
}
