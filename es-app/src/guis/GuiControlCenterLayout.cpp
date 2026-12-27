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

namespace
{
	void place(TextComponent& text, float x, float y, float width, float height)
	{
		text.setPosition(x, y);
		text.setSize(width, height);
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
	mStatsElapsed += deltaTime;
	if (mStatsElapsed < 1000)
		return;
	mStatsElapsed = 0;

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
	place(*mEmptyStates, mLayout.padding, mLayout.rowsY + (mLayout.rowHeight - mLayout.textHeight) * 0.5f, mLayout.width - 2 * mLayout.padding, mLayout.textHeight);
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
	const float width = mLayout.width - 2 * mLayout.padding;
	place(*mTitle, mLayout.padding, mLayout.padding, width, mLayout.titleHeight);
	place(*mGame, mLayout.padding, mLayout.padding + mLayout.titleHeight, width, mLayout.gameHeight);
	mGame->setVisible(!mGame->getText().empty());
	place(*mHint, mLayout.padding, Renderer::getScreenHeight() - mLayout.padding - mLayout.hintHeight, width, mLayout.hintHeight);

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
	const float above = row == EsPanelRow::Volume ? mLayout.rowHeight * 0.14f : (mLayout.rowHeight - mLayout.textHeight) * 0.5f;
	const float y = mLayout.rowsY + at * mLayout.rowHeight + above;
	const float width = mLayout.width - 2 * mLayout.padding;
	const float labelWidth = width * shown.labelShare;

	place(*shown.label, mLayout.padding, y, labelWidth, mLayout.textHeight);
	shown.label->setColor(isSelected ? ControlCenterColors::selected() : ControlCenterColors::text());
	shown.label->setVisible(isVisible);
	if (shown.value == nullptr)
		return;
	place(*shown.value, mLayout.padding + labelWidth, y, width * (1.0f - shown.labelShare), mLayout.textHeight);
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

	const float y = mLayout.rowsY + seen * mLayout.rowHeight;
	place(*row.text, mLayout.saveX, y + (mLayout.rowHeight - mLayout.saveHeight) * 0.5f, mLayout.saveWidth, mLayout.saveHeight);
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
	row.thumbnail->setPosition(mLayout.padding, y + (mLayout.rowHeight - mLayout.thumb[1]) * 0.5f);
	row.thumbnail->setMaxSize(mLayout.thumb[0], mLayout.thumb[1]);
	if (row.thumbnail->getImagePath() != state.thumbnail)
		row.thumbnail->setImage(state.thumbnail);
	row.thumbnail->setVisible(true);
}

void GuiControlCenter::refreshShortcut(int index)
{
	const Shortcut& shortcut = mShortcuts[index];
	const int seen = index - mLayout.firstShortcut;
	const bool isVisible = mPanel.page == EsPanelPage::Shortcuts && seen >= 0 && seen < mLayout.seenShortcuts;
	const float y = mLayout.rowsY + seen * mLayout.shortcutHeight;

	float x = mLayout.padding;
	for (const auto& button : shortcut.buttons)
	{
		button->setPosition(x, y + (mLayout.shortcutHeight - mLayout.icon) * 0.5f);
		button->setMaxSize(mLayout.icon, mLayout.icon);
		button->setVisible(isVisible);
		x += mLayout.icon + mLayout.iconGap;
	}
	x += mLayout.iconGap * 0.5f;

	place(*shortcut.label, x, y + (mLayout.shortcutHeight - mLayout.shortcutLabelHeight) * 0.5f, std::max(1.0f, mLayout.width - mLayout.padding - x), mLayout.shortcutLabelHeight);
	shortcut.label->setVisible(isVisible);
}

void GuiControlCenter::refreshMemory(const Memory& memory, float y)
{
	const bool isVisible = mPanel.page == EsPanelPage::Main && memory.usage.total > 0;
	const float width = mLayout.width - 2 * mLayout.padding;
	place(*memory.label, mLayout.padding, y, width * 0.25f, mLayout.memoryHeight);
	place(*memory.value, mLayout.padding + width * 0.25f, y, width * 0.75f, mLayout.memoryHeight);
	memory.label->setVisible(isVisible);
	memory.value->setVisible(isVisible);
}
