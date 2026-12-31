// The texts and the pictures of the panel shown over a game: their places, and what they show now.
#include "guis/GuiControlCenter.h"

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "guis/GuiControlCenterColors.h"
#include "guis/GuiControlCenterSystemInfo.h"
#include "guis/SettingsRow.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "es_rust_control_center.h"

namespace
{
	void place(TextComponent& text, float x, float y, float width, float height)
	{
		text.setPosition(x, y);
		text.setSize(width, height);
	}

	void place(TextComponent& text, const EsPanelRect& rect)
	{
		place(text, rect.x, rect.y, rect.width, rect.height);
	}

	float fontHeight(const std::shared_ptr<TextComponent>& text)
	{
		return text->getFont()->getHeight();
	}
}   // namespace

void GuiControlCenter::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	refresh();
}

void GuiControlCenter::update(int deltaTime)
{
	GuiComponent::update(deltaTime);
	if (!es_control_center_refresh_due(&mStatsElapsed, deltaTime))
		return;

	const auto known = [this]
	{ return std::pair(mRam.usage.total > 0, mVram.usage.total > 0); };
	const auto before = known();
	readMemory();
	if (known() != before)
		refresh();
}

void GuiControlCenter::readMemory()
{
	mRam.usage = es_memory_of_machine();
	mVram.usage = ControlCenterSystem::readGpuVram();
	for (const Memory& memory : { mRam, mVram })
		memory.value->setText(ControlCenterSystem::formatUsage(memory.usage));
}

void GuiControlCenter::refresh()
{
	refreshLayout();
	refreshHeader();

	mMainRows[static_cast<size_t>(EsPanelRow::Volume)].value->setText(std::to_string(mPanel.volume) + "%");
	mMainRows[static_cast<size_t>(EsPanelRow::SaveStates)].value->setText(std::to_string(mSaveStates.size()));
	for (const EsPanelRow row : { EsPanelRow::Volume, EsPanelRow::SaveStates, EsPanelRow::Shortcuts, EsPanelRow::Quit, EsPanelRow::Resume })
		refreshMainRow(row);
	refreshMemory(mRam, mLayout.memoryY);
	refreshMemory(mVram, mLayout.vramY);

	const bool isSaves = mPanel.page == EsPanelPage::SaveStates;
	place(*mEmptyStates, es_side_panel_empty_save(&mLayout));
	mEmptyStates->setVisible(isSaves && es_panel_seen_save(&mPanel, 0) == ES_PANEL_NO_SAVE);
	for (int seen = 0; seen < ES_PANEL_SEEN_SAVES; ++seen)
		refreshSaveRow(seen);
	for (int index = 0; index < static_cast<int>(mShortcuts.size()); ++index)
		refreshShortcut(index);
	updateHelpPrompts();
}

void GuiControlCenter::refreshLayout()
{
	EsPanelContent content = {};
	content.screen[0] = Renderer::getScreenWidth();
	content.screen[1] = Renderer::getScreenHeight();
	content.titleFont = fontHeight(mTitle);
	content.gameFont = fontHeight(mGame);
	content.hintFont = fontHeight(mHint);
	content.rowFont = fontHeight(mMainRows[0].label);
	content.memoryFont = fontHeight(mRam.label);
	content.saveFont = fontHeight(mSaveRows[0].text);
	content.shortcutFont = fontHeight(mShortcuts[0].label);
	content.hasGame = !mGame->getText().empty();
	content.hasRam = mRam.usage.total > 0;
	content.hasVram = mVram.usage.total > 0;
	es_panel_fill_content(&mPanel, &content);
	mLayout = es_side_panel_layout(&content);
	es_panel_follow_layout(&mPanel, &mLayout);
}

void GuiControlCenter::refreshHeader()
{
	place(*mTitle, es_side_panel_header_title(&mLayout));
	place(*mGame, es_side_panel_header_game(&mLayout));
	mGame->setVisible(!mGame->getText().empty());
	place(*mHint, es_side_panel_header_hint(&mLayout, Renderer::getScreenHeight()));

	const EsPanelWords words = es_panel_words(&mPanel);
	mTitle->setText(settingsRowText(words.title));
	mTitle->setColor(words.isWarning ? ControlCenterColors::WARNING : ControlCenterColors::title());
	mHint->setText(settingsRowText(words.hint));
	mHint->setColor(words.isWarning ? ControlCenterColors::WARNING : ControlCenterColors::hint());
}

void GuiControlCenter::refreshMainRow(EsPanelRow row)
{
	const MainRow& shown = mMainRows[static_cast<size_t>(row)];
	const int at = es_panel_place(&mPanel, row);
	const bool isVisible = mPanel.page == EsPanelPage::Main && at >= 0;
	const bool isSelected = at == mPanel.row;

	// The bar of the volume is under its text
	const EsPanelRowPlace rowPlace = es_side_panel_main_row(&mLayout, at, row == EsPanelRow::Volume, shown.labelShare);

	place(*shown.label, rowPlace.label);
	shown.label->setColor(isSelected ? ControlCenterColors::selected() : ControlCenterColors::text());
	shown.label->setVisible(isVisible);
	if (shown.value == nullptr)
		return;
	place(*shown.value, rowPlace.value);
	shown.value->setColor(isSelected ? ControlCenterColors::selected() : shown.valueColor);
	shown.value->setVisible(isVisible);
}

void GuiControlCenter::refreshSaveRow(int seen)
{
	const SaveRow& row = mSaveRows[seen];
	const int save = es_panel_seen_save(&mPanel, seen);
	const bool isVisible = mPanel.page == EsPanelPage::SaveStates && save != ES_PANEL_NO_SAVE;
	row.text->setVisible(isVisible);
	row.thumbnail->setVisible(false);
	if (!isVisible)
		return;

	const EsPanelSaveRowPlace rowPlace = es_side_panel_save_row(&mLayout, seen);
	place(*row.text, rowPlace.text);
	row.text->setColor(mPanel.firstSave + seen == mPanel.saveRow ? ControlCenterColors::selected() : ControlCenterColors::text());
	if (save == ES_PANEL_NEW_SAVE)
	{
		row.text->setText(_("CREATE NEW STATE"));
		return;
	}

	const ControlCenterSaveState& state = mSaveStates[save];
	row.text->setText(state.label + "\n" + state.date);
	if (state.thumbnail.empty() || !Utils::FileSystem::exists(state.thumbnail))
		return;
	row.thumbnail->setPosition(rowPlace.thumbX, rowPlace.thumbY);
	row.thumbnail->setMaxSize(rowPlace.thumbWidth, rowPlace.thumbHeight);
	if (row.thumbnail->getImagePath() != state.thumbnail)
		row.thumbnail->setImage(state.thumbnail);
	row.thumbnail->setVisible(true);
}

void GuiControlCenter::refreshShortcut(int index)
{
	const Shortcut& shortcut = mShortcuts[index];
	const int seen = index - mLayout.firstShortcut;
	const bool isVisible = mPanel.page == EsPanelPage::Shortcuts && seen >= 0 && seen < mLayout.seenShortcuts;
	for (size_t button = 0; button < shortcut.buttons.size(); ++button)
	{
		const EsPanelRect place = es_side_panel_shortcut_button(&mLayout, seen, button);
		shortcut.buttons[button]->setPosition(place.x, place.y);
		shortcut.buttons[button]->setMaxSize(place.width, place.height);
		shortcut.buttons[button]->setVisible(isVisible);
	}

	place(*shortcut.label, es_side_panel_shortcut_label(&mLayout, seen, shortcut.buttons.size()));
	shortcut.label->setVisible(isVisible);
}

void GuiControlCenter::refreshMemory(const Memory& memory, float y)
{
	const bool isVisible = mPanel.page == EsPanelPage::Main && memory.usage.total > 0;
	const EsPanelRowPlace rowPlace = es_side_panel_memory_row(&mLayout, y);
	place(*memory.label, rowPlace.label);
	place(*memory.value, rowPlace.value);
	memory.label->setVisible(isVisible);
	memory.value->setVisible(isVisible);
}
