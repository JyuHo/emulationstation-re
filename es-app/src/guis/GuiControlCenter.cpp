#include "guis/GuiControlCenter.h"

#include "InputConfig.h"
#include "LocaleES.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "utils/FileSystemUtil.h"

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

namespace
{
	struct MemoryUsage
	{
		bool available = false;
		double usedGB = 0.0;
		double totalGB = 0.0;
		int percent = 0;
	};

	MemoryUsage makeUsage(double usedBytes, double totalBytes)
	{
		MemoryUsage usage;
		if (totalBytes <= 0.0)
			return usage;

		const double gigabytes = 1024.0 * 1024.0 * 1024.0;
		usage.available = true;
		usage.totalGB = totalBytes / gigabytes;
		usage.usedGB = std::clamp(usedBytes, 0.0, totalBytes) / gigabytes;
		usage.percent = static_cast<int>(std::lround(std::clamp(usedBytes / totalBytes, 0.0, 1.0) * 100.0));
		return usage;
	}

	bool readNumberFile(const std::string& path, double& value)
	{
		std::ifstream file(path);
		return static_cast<bool>(file >> value);
	}

	MemoryUsage readSystemRam()
	{
		std::ifstream file("/proc/meminfo");
		std::string key;
		std::string unit;
		double value = 0.0;
		double totalKb = 0.0;
		double availableKb = 0.0;
		double freeKb = 0.0;

		while (file >> key >> value >> unit)
		{
			if (key == "MemTotal:")
				totalKb = value;
			else if (key == "MemAvailable:")
				availableKb = value;
			else if (key == "MemFree:")
				freeKb = value;
		}

		if (availableKb <= 0.0)
			availableKb = freeKb;

		return makeUsage((totalKb - availableKb) * 1024.0, totalKb * 1024.0);
	}

	MemoryUsage readGpuVram()
	{
		// amdgpu and the other DRM drivers expose the dedicated VRAM counters in sysfs.
		double bestTotalBytes = 0.0;
		MemoryUsage best;
		for (int card = 0; card < 8; ++card)
		{
			const std::string base = "/sys/class/drm/card" + std::to_string(card) + "/device/";
			double totalBytes = 0.0;
			double usedBytes = 0.0;
			if (readNumberFile(base + "mem_info_vram_total", totalBytes) &&
			    readNumberFile(base + "mem_info_vram_used", usedBytes) && totalBytes > bestTotalBytes)
			{
				bestTotalBytes = totalBytes;
				best = makeUsage(usedBytes, totalBytes);
			}
		}

		if (best.available)
			return best;

		// NVIDIA does not expose the used VRAM through sysfs.
		FILE* pipe = popen("nvidia-smi --query-gpu=memory.total,memory.used --format=csv,noheader,nounits 2>/dev/null", "r");   // NOLINT(bugprone-command-processor): fixed command
		if (pipe == nullptr)
			return best;

		char line[128];
		if (fgets(line, sizeof(line), pipe) != nullptr)
		{
			std::istringstream values(line);
			double totalMb = 0.0;
			double usedMb = 0.0;
			char comma = 0;
			if (values >> totalMb >> comma >> usedMb && comma == ',')
				best = makeUsage(usedMb * 1024.0 * 1024.0, totalMb * 1024.0 * 1024.0);
		}
		pclose(pipe);
		return best;
	}

	std::string formatUsage(const MemoryUsage& usage)
	{
		char buffer[64];
		std::snprintf(buffer, sizeof(buffer), "%.1f/%.1f GB  %d%%", usage.usedGB, usage.totalGB, usage.percent);
		return buffer;
	}
}   // namespace

GuiControlCenter::GuiControlCenter(Window* window, const std::string& game, int volume, bool volumeAvailable,
    const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable, bool saveStatesCreatable,
    bool saveStatesViaHotkey, const std::function<void(int)>& onVolume, const std::function<void()>& onQuit,
    const std::function<void(int)>& onLoadState, const std::function<void(int)>& onDeleteState,
    const std::function<void()>& onCreateState, const std::function<void(bool)>& onAwaitSave)
    : GuiComponent(window), mSaveStates(saveStates), mMainRows(),
      mOnVolume(onVolume), mOnQuit(onQuit), mOnLoadState(onLoadState),
      mOnDeleteState(onDeleteState), mOnCreateState(onCreateState), mOnAwaitSave(onAwaitSave),
      mVolume(std::clamp(volume, 0, 100)), mVolumeAvailable(volumeAvailable),
      mSaveStatesAvailable(saveStatesAvailable), mSaveStatesCreatable(saveStatesCreatable),
      mSaveStatesViaHotkey(saveStatesViaHotkey)
{
	if (mVolume > 0)
		mRestoreVolume = mVolume;

	if (mVolumeAvailable)
		mMainRows.push_back(Row::Volume);
	if (mSaveStatesAvailable)
		mMainRows.push_back(Row::SaveStates);
	mMainRows.push_back(Row::Shortcuts);
	mMainRows.push_back(Row::Quit);
	mMainRows.push_back(Row::Resume);

	const auto& theme = ThemeData::getMenuTheme();
	mTextColor = theme->Text.color;
	mDimColor = theme->TextSmall.color;
	mTitleColor = theme->Title.color;
	mHintColor = (mTextColor & 0xFFFFFF00u) | 0xB0u;
	mSelectedColor = theme->Text.selectedColor;
	mSelectorColor = theme->Text.selectorColor;

	// The same chords the emulator generators write, with the same button images as the
	// controller configuration screen.
	mShortcuts = {
		{ _("CONTROL CENTER"), { ":/help/button_hotkey.svg", ":/help/button_select.svg" } },
		{ _("QUIT GAME"), { ":/help/button_hotkey.svg", ":/help/button_start.svg" } },
		{ _("MENU / PAUSE"), { ":/help/button_hotkey.svg", InputConfig::buttonImage("b") } },
		{ _("RESET GAME"), { ":/help/button_hotkey.svg", InputConfig::buttonImage("a") } },
		{ _("LOAD STATE"), { ":/help/button_hotkey.svg", InputConfig::buttonImage("x") } },
		{ _("SAVE STATE"), { ":/help/button_hotkey.svg", InputConfig::buttonImage("y") } },
		{ _("STATE SLOT"), { ":/help/button_hotkey.svg", ":/help/dpad_updown.svg" } },
		{ _("REWIND"), { ":/help/button_hotkey.svg", ":/help/dpad_left.svg" } },
		{ _("FAST FORWARD"), { ":/help/button_hotkey.svg", ":/help/dpad_right.svg" } },
		{ _("SCREENSHOT"), { ":/help/button_hotkey.svg", ":/help/button_l.svg" } },
		{ _("SHADERS"), { ":/help/button_hotkey.svg", ":/help/button_lt.svg", ":/help/button_rt.svg" } },
	};

	mTitle = std::make_shared<TextComponent>(mWindow, _("CONTROL CENTER"), theme->Title.font, theme->Title.color, ALIGN_LEFT);
	mTitle->setUppercase(true);

	mGame = std::make_shared<TextComponent>(mWindow, game, theme->TextSmall.font, mDimColor, ALIGN_LEFT);

	mVolumeLabel = std::make_shared<TextComponent>(mWindow, _("VOLUME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mVolumeValue = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, mTextColor, ALIGN_RIGHT);
	mSaveStatesLabel = std::make_shared<TextComponent>(mWindow, _("SAVE STATES"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mSaveStatesCount = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, mDimColor, ALIGN_RIGHT);
	mShortcutsLabel = std::make_shared<TextComponent>(mWindow, _("SHORTCUTS"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mRamLabel = std::make_shared<TextComponent>(mWindow, _("RAM"), theme->TextSmall.font, mDimColor, ALIGN_LEFT);
	mRamValue = std::make_shared<TextComponent>(mWindow, "", theme->TextSmall.font, mTextColor, ALIGN_RIGHT);
	mVramLabel = std::make_shared<TextComponent>(mWindow, _("VRAM"), theme->TextSmall.font, mDimColor, ALIGN_LEFT);
	mVramValue = std::make_shared<TextComponent>(mWindow, "", theme->TextSmall.font, mTextColor, ALIGN_RIGHT);
	mQuit = std::make_shared<TextComponent>(mWindow, _("QUIT GAME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mResume = std::make_shared<TextComponent>(mWindow, _("RESUME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mHint = std::make_shared<TextComponent>(mWindow, "", theme->TextSmall.font, mHintColor, ALIGN_LEFT);
	mHint->setUppercase(true);
	mHint->setLineSpacing(1.15f);
	mEmptyStates = std::make_shared<TextComponent>(mWindow, _("NO SAVE STATES"), theme->TextSmall.font, mDimColor, ALIGN_LEFT);

	addChild(mTitle.get());
	addChild(mGame.get());
	addChild(mVolumeLabel.get());
	addChild(mVolumeValue.get());
	addChild(mSaveStatesLabel.get());
	addChild(mSaveStatesCount.get());
	addChild(mShortcutsLabel.get());
	addChild(mRamLabel.get());
	addChild(mRamValue.get());
	addChild(mVramLabel.get());
	addChild(mVramValue.get());
	addChild(mQuit.get());
	addChild(mResume.get());
	addChild(mHint.get());
	addChild(mEmptyStates.get());

	for (int i = 0; i < VisibleSaveRows; ++i)
	{
		auto row = std::make_shared<TextComponent>(mWindow, "", theme->TextSmall.font, mTextColor, ALIGN_LEFT);
		mSaveRows.push_back(row);
		addChild(row.get());
		row->setVisible(false);

		auto thumb = std::make_shared<ImageComponent>(mWindow);
		mSaveThumbs.push_back(thumb);
		addChild(thumb.get());
		thumb->setVisible(false);
	}

	for (const Shortcut& shortcut : mShortcuts)
	{
		auto label = std::make_shared<TextComponent>(mWindow, shortcut.label, theme->TextSmall.font, mTextColor, ALIGN_LEFT);
		mShortcutLabels.push_back(label);
		addChild(label.get());
		label->setVisible(false);

		std::vector<std::shared_ptr<ImageComponent>> icons;
		for (const std::string& path : shortcut.icons)
		{
			auto icon = std::make_shared<ImageComponent>(mWindow);
			icon->setImage(path);
			icons.push_back(icon);
			addChild(icon.get());
			icon->setVisible(false);
		}
		mShortcutIcons.push_back(icons);
	}

	mEmptyStates->setVisible(false);

	setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	refresh();
	refreshStats();
}

void GuiControlCenter::setSaveStates(const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable)
{
	mSaveStates = saveStates;
	mSaveStatesAvailable = saveStatesAvailable;

	mMainRows.clear();
	if (mVolumeAvailable)
		mMainRows.push_back(Row::Volume);
	if (mSaveStatesAvailable)
		mMainRows.push_back(Row::SaveStates);
	mMainRows.push_back(Row::Shortcuts);
	mMainRows.push_back(Row::Quit);
	mMainRows.push_back(Row::Resume);

	if (mPage == Page::SaveStates && !mSaveStatesAvailable)
		mPage = Page::Main;

	if (saveItemCount() == 0)
	{
		mSaveSelected = 0;
		mSaveOffset = 0;
	}
	else
	{
		mSaveSelected = std::clamp(mSaveSelected, 0, saveItemCount() - 1);
		mSaveOffset = std::min(mSaveOffset, mSaveSelected);
	}

	mMainSelected = std::clamp(mMainSelected, 0, mainRowCount() - 1);
	relayout();
	refresh();
}

int GuiControlCenter::visibleSaveRows() const
{
	return std::max(1, std::min(VisibleSaveRows, saveItemCount()));
}

int GuiControlCenter::hintLineCount() const
{
	if (mAwaitingSave)
		return 2;
	if (mConfirmDelete)
		return 1;
	if (mPage == Page::Main)
		return mVolumeAvailable ? 3 : 2;
	if (mPage == Page::SaveStates)
		return 3;

	return 2;
}

void GuiControlCenter::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	relayout();
}

void GuiControlCenter::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	mStatsElapsed += deltaTime;
	if (mStatsElapsed >= 1000)
	{
		mStatsElapsed = 0;
		refreshStats();
	}
}

void GuiControlCenter::relayout()
{
	const float width = Renderer::getScreenWidth();
	const float height = Renderer::getScreenHeight();

	mPad = std::clamp(height * 0.03f, 12.0f, 32.0f);
	mPanelX = 0;
	mPanelY = 0;
	mPanelW = std::clamp(width * 0.30f, 300.0f, 440.0f);
	mPanelH = height;

	const bool main = mPage == Page::Main;
	const bool savePage = mPage == Page::SaveStates;
	const bool shortcutPage = mPage == Page::Shortcuts;
	const bool gameVisible = !mGame->getText().empty();

	const float titleH = mTitle->getFont()->getHeight() * 1.35f;
	const float gameH = mGame->getFont()->getHeight() * 1.30f;
	const float hintH = mHint->getFont()->getHeight() * (hintLineCount() * 1.15f + 0.2f);
	mHeaderH = mPad + titleH + (gameVisible ? gameH : 0.0f) + mPad * 0.55f;
	mFooterH = mPad * 0.55f + hintH + mPad * 0.75f;

	const float fontH = mQuit->getFont()->getHeight();
	const int rows = savePage ? std::max(3, visibleSaveRows()) : mainRowCount();

	// Stats are anchored above the footer. Reserve their height before placing
	// the rows, otherwise the last row overlaps them on short screens.
	const float statFontH = mRamLabel->getFont()->getHeight();
	mStatH = statFontH * 1.2f;
	const float statBarH = 3.0f;
	const float statGap = std::max(2.0f, mPad * 0.18f);
	const int statRows = (mRamAvailable ? 1 : 0) + (mVramAvailable ? 1 : 0);
	const float statsH = statRows * (mStatH + statBarH + statGap);
	mStatsTop = mPanelH - mFooterH - mPad * 0.15f - statsH;

	mRowsY = mHeaderH + mPad * 0.20f;
	const float contentBottom = main ? mStatsTop - mPad * 0.60f : mPanelH - mFooterH - mPad * 0.20f;
	const float available = std::max(1.0f, contentBottom - mRowsY);

	if (shortcutPage)
	{
		const int count = std::max(1, shortcutCount());
		const float minRowH = std::max(26.0f, fontH * 1.20f);
		mVisibleShortcutRows = std::clamp(static_cast<int>(available / minRowH), 1, count);
		mShortcutRowH = std::min(available / mVisibleShortcutRows, 52.0f);
		mShortcutIconH = std::min(mShortcutRowH * 0.62f, 28.0f);
		mShortcutOffset = std::clamp(mShortcutOffset, 0, std::max(0, shortcutCount() - mVisibleShortcutRows));
	}
	else
	{
		// Keep the rows compact: 2.2x the font instead of 2.9x. On a 480p
		// panel the old maximum alone used more than the available height.
		mRowH = std::min(fontH * 2.2f, std::max(1.0f, available / rows));
	}

	mTitle->setPosition(mPanelX + mPad, mPanelY + mPad);
	mTitle->setSize(mPanelW - 2 * mPad, titleH);

	mGame->setPosition(mPanelX + mPad, mPanelY + mPad + titleH);
	mGame->setSize(mPanelW - 2 * mPad, gameH);
	mGame->setVisible(gameVisible);

	mHint->setPosition(mPanelX + mPad, mPanelH - mPad - hintH);
	mHint->setSize(mPanelW - 2 * mPad, hintH);

	mVolumeLabel->setVisible(main && mVolumeAvailable);
	mVolumeValue->setVisible(main && mVolumeAvailable);
	mSaveStatesLabel->setVisible(main && mSaveStatesAvailable);
	mSaveStatesCount->setVisible(main && mSaveStatesAvailable);
	mShortcutsLabel->setVisible(main);
	mQuit->setVisible(main);
	mResume->setVisible(main);
	mEmptyStates->setVisible(savePage && saveItemCount() == 0);

	for (auto& row : mSaveRows)
		row->setVisible(false);
	for (auto& thumb : mSaveThumbs)
		thumb->setVisible(false);
	for (auto& label : mShortcutLabels)
		label->setVisible(false);
	for (auto& icons : mShortcutIcons)
		for (auto& icon : icons)
			icon->setVisible(false);

	const float textX = mPanelX + mPad;
	const float textW = mPanelW - 2 * mPad;
	const float textH = std::min(mRowH * 0.6f, fontH * 1.5f);

	if (main)
	{
		for (int i = 0; i < mainRowCount(); ++i)
		{
			const float rowY = mRowsY + i * mRowH;
			const float textY = rowY + (mRowH - textH) * 0.5f;
			switch (mainRowAt(i))
			{
			case Row::Volume:
				mVolumeLabel->setPosition(textX, rowY + mRowH * 0.14f);
				mVolumeLabel->setSize(textW * 0.6f, textH);
				mVolumeValue->setPosition(textX + textW * 0.6f, rowY + mRowH * 0.14f);
				mVolumeValue->setSize(textW * 0.4f, textH);
				break;
			case Row::SaveStates:
				mSaveStatesLabel->setPosition(textX, textY);
				mSaveStatesLabel->setSize(textW * 0.75f, textH);
				mSaveStatesCount->setPosition(textX + textW * 0.75f, textY);
				mSaveStatesCount->setSize(textW * 0.25f, textH);
				break;
			case Row::Shortcuts:
				mShortcutsLabel->setPosition(textX, textY);
				mShortcutsLabel->setSize(textW, textH);
				break;
			case Row::Quit:
				mQuit->setPosition(textX, textY);
				mQuit->setSize(textW, textH);
				break;
			case Row::Resume:
				mResume->setPosition(textX, textY);
				mResume->setSize(textW, textH);
				break;
			}
		}
	}
	else if (savePage)
	{
		// Each row gets a small game screenshot on the left, with the label and date stacked
		// beside it. A wider thumbnail would leave too little room for the date.
		mThumbH = std::min(mRowH * 0.70f, 58.0f);
		mThumbW = std::min(mThumbH * 16.0f / 9.0f, textW * 0.34f);
		mThumbH = mThumbW * 9.0f / 16.0f;
		const float thumbGap = std::max(8.0f, mPad * 0.3f);
		const float rowTextX = textX + mThumbW + thumbGap;
		const float rowTextW = std::max(1.0f, textW - mThumbW - thumbGap);
		const float saveTextH = std::min(mRowH * 0.78f, mSaveRows[0]->getFont()->getHeight() * 2.2f);

		const int visible = std::min(VisibleSaveRows, saveItemCount());
		for (int i = 0; i < VisibleSaveRows; ++i)
		{
			if (i >= visible)
				break;

			const float rowY = mRowsY + i * mRowH;
			mSaveRows[i]->setPosition(rowTextX, rowY + (mRowH - saveTextH) * 0.5f);
			mSaveRows[i]->setSize(rowTextW, saveTextH);
			mSaveRows[i]->setVisible(true);

			mSaveThumbs[i]->setPosition(textX, rowY + (mRowH - mThumbH) * 0.5f);
			mSaveThumbs[i]->setMaxSize(mThumbW, mThumbH);
		}

		mEmptyStates->setPosition(textX, mRowsY + (mRowH - textH) * 0.5f);
		mEmptyStates->setSize(textW, textH);

		refreshSaveRows();
	}
	else
	{
		const float gap = std::max(5.0f, mShortcutIconH * 0.28f);
		const float labelFontH = mShortcutLabels.empty() ? fontH : mShortcutLabels[0]->getFont()->getHeight();
		const float labelH = std::min(mShortcutRowH * 0.7f, labelFontH * 1.4f);

		for (int i = 0; i < mVisibleShortcutRows; ++i)
		{
			const int index = mShortcutOffset + i;
			if (index >= shortcutCount())
				break;

			const float rowY = mRowsY + i * mShortcutRowH;
			const float iconY = rowY + (mShortcutRowH - mShortcutIconH) * 0.5f;
			const float comboW = mShortcutIcons[index].size() * mShortcutIconH +
			    (mShortcutIcons[index].size() - 1) * gap;
			const float labelX = textX + comboW + gap * 1.5f;
			const float labelW = std::max(1.0f, textW - comboW - gap * 1.5f);

			for (size_t j = 0; j < mShortcutIcons[index].size(); ++j)
			{
				auto& icon = mShortcutIcons[index][j];
				icon->setPosition(textX + j * (mShortcutIconH + gap), iconY);
				icon->setMaxSize(mShortcutIconH, mShortcutIconH);
				icon->setVisible(true);
			}

			auto& label = mShortcutLabels[index];
			label->setPosition(labelX, rowY + (mShortcutRowH - labelH) * 0.5f);
			label->setSize(labelW, labelH);
			label->setVisible(true);
		}
	}

	// RAM and VRAM of the machine, above the footer on the main page.
	mStatBarW = textW;
	float statY = mStatsTop;
	if (mRamAvailable)
	{
		mRamLabel->setPosition(textX, statY);
		mRamLabel->setSize(textW * 0.25f, mStatH);
		mRamValue->setPosition(textX + textW * 0.25f, statY);
		mRamValue->setSize(textW * 0.75f, mStatH);
		mRamBarY = statY + mStatH + 2;
		statY += mStatH + statBarH + statGap;
	}
	if (mVramAvailable)
	{
		mVramLabel->setPosition(textX, statY);
		mVramLabel->setSize(textW * 0.25f, mStatH);
		mVramValue->setPosition(textX + textW * 0.25f, statY);
		mVramValue->setSize(textW * 0.75f, mStatH);
		mVramBarY = statY + mStatH + 2;
	}

	mRamLabel->setVisible(main && mRamAvailable);
	mRamValue->setVisible(main && mRamAvailable);
	mVramLabel->setVisible(main && mVramAvailable);
	mVramValue->setVisible(main && mVramAvailable);
}

void GuiControlCenter::render(const Transform4x4f& parentTrans)
{
	const Transform4x4f trans = parentTrans * getTransform();
	Renderer::setMatrix(trans);

	// A light scrim keeps the panel readable without hiding the game.
	Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x00000030);

	// The panel is flush with the left edge and full height, with a soft gradient from the
	// screen edge so the game shows through towards the list.
	Renderer::drawRect(mPanelX, mPanelY, mPanelW, mPanelH, 0x0A0B11F0, 0x0A0B11D2, true);
	Renderer::drawRect(mPanelX + mPanelW - 1, mPanelY, 1, mPanelH, 0xFFFFFF18);
	Renderer::drawRect(mPanelX, mPanelY, 3, mPanelH, (mSelectorColor & 0xFFFFFF00u) | 0xA0u);

	const float headerLine = mHeaderH - mPad * 0.45f;
	Renderer::drawRect(mPad, headerLine, mPanelW - 2 * mPad, 1, 0xFFFFFF20);
	Renderer::drawRect(mPad, headerLine, 46, 1, (mSelectorColor & 0xFFFFFF00u) | 0xE0u);

	const float footerLine = mPanelH - mFooterH + mPad * 0.45f;
	Renderer::drawRect(mPad, footerLine, mPanelW - 2 * mPad, 1, 0xFFFFFF12);

	float selectedY = -1;
	if (mPage == Page::Main && mainRowCount() > 0)
		selectedY = mRowsY + mMainSelected * mRowH;
	else if (mPage == Page::SaveStates && saveItemCount() > 0)
		selectedY = mRowsY + (mSaveSelected - mSaveOffset) * mRowH;

	if (selectedY >= 0)
	{
		const unsigned int selectionColor = mConfirmDelete ? mWarningColor : mSelectorColor;
		const float selectorX = mPanelX + mPad * 0.45f;
		const float selectorW = mPanelW - mPad * 0.9f;
		Renderer::drawRoundRect(selectorX, selectedY + mRowH * 0.08f, selectorW, mRowH * 0.84f, 10.0f,
		    (selectionColor & 0xFFFFFF00u) | 0x55u);
		Renderer::drawRoundRect(selectorX, selectedY + mRowH * 0.22f, 3.0f, mRowH * 0.56f, 1.5f,
		    mConfirmDelete ? mWarningColor : mSelectedColor);
	}

	// Volume is the only row with a slider: a thin track keeps the value readable at a glance.
	if (mPage == Page::Main && mVolumeAvailable)
	{
		const int volumeRow = static_cast<int>(std::find(mMainRows.begin(), mMainRows.end(), Row::Volume) - mMainRows.begin());
		if (volumeRow < mainRowCount())
		{
			const float trackY = mRowsY + volumeRow * mRowH + mRowH * 0.76f;
			const float trackW = mPanelW - 2 * mPad;
			Renderer::drawRoundRect(mPanelX + mPad, trackY, trackW, 3.0f, 1.5f, 0xFFFFFF22);
			const float fillW = trackW * mVolume / 100.0f;
			if (fillW > 0)
				Renderer::drawRoundRect(mPanelX + mPad, trackY, fillW, 3.0f, 1.5f, mSelectorColor);
		}
	}

	if (mPage == Page::Main && mStatBarW > 0 && (mRamAvailable || mVramAvailable))
	{
		Renderer::drawRect(mPanelX + mPad, mStatsTop - mPad * 0.3f, mStatBarW, 1, 0xFFFFFF12);

		auto drawBar = [this](float y, int percent)
		{
			Renderer::drawRoundRect(mPanelX + mPad, y, mStatBarW, 4.0f, 2.0f, 0xFFFFFF18);
			const float fill = mStatBarW * std::clamp(percent, 0, 100) / 100.0f;
			if (fill > 0)
				Renderer::drawRoundRect(mPanelX + mPad, y, fill, 4.0f, 2.0f, mSelectorColor);
		};

		if (mRamAvailable)
			drawBar(mRamBarY, mRamPercent);
		if (mVramAvailable)
			drawBar(mVramBarY, mVramPercent);
	}

	if (mPage == Page::Shortcuts && mShortcutIconH > 0)
	{
		const float gap = std::max(5.0f, mShortcutIconH * 0.28f);
		for (int i = 0; i < mVisibleShortcutRows; ++i)
		{
			const int index = mShortcutOffset + i;
			if (index >= shortcutCount())
				break;

			const float cy = mRowsY + i * mShortcutRowH + mShortcutRowH * 0.5f;
			for (size_t j = 0; j + 1 < mShortcutIcons[index].size(); ++j)
			{
				const float cx = mPanelX + mPad + j * (mShortcutIconH + gap) + mShortcutIconH + gap * 0.5f;
				Renderer::drawRect(cx - gap * 0.35f, cy - 1, gap * 0.7f, 2, 0xFFFFFF66);
				Renderer::drawRect(cx - 1, cy - gap * 0.35f, 2, gap * 0.7f, 0xFFFFFF66);
			}
		}
	}

	if (mPage == Page::SaveStates && mThumbW > 0)
	{
		const float thumbX = mPanelX + mPad;
		const int visible = std::min(VisibleSaveRows, saveItemCount());
		for (int i = 0; i < visible; ++i)
		{
			const int index = mSaveOffset + i;
			const float thumbY = mRowsY + i * mRowH + (mRowH - mThumbH) * 0.5f;
			Renderer::drawRect(thumbX, thumbY, mThumbW, mThumbH, 0x00000066);

			if (canCreateState() && index == 0)
			{
				const float cx = thumbX + mThumbW * 0.5f;
				const float cy = thumbY + mThumbH * 0.5f;
				const float arm = std::min(mThumbW, mThumbH) * 0.18f;
				Renderer::drawRect(cx - arm, cy - 1, arm * 2, 2, mSelectorColor);
				Renderer::drawRect(cx - 1, cy - arm, 2, arm * 2, mSelectorColor);
			}
		}
	}

	GuiComponent::render(parentTrans);

	// Draw the thumbnail outline above the image so it stays visible even when the screenshot
	// fills the whole box.
	if (mPage == Page::SaveStates && mThumbW > 0)
	{
		Renderer::setMatrix(trans);
		const float thumbX = mPanelX + mPad;
		const int visible = std::min(VisibleSaveRows, saveItemCount());
		for (int i = 0; i < visible; ++i)
		{
			const float thumbY = mRowsY + i * mRowH + (mRowH - mThumbH) * 0.5f;
			Renderer::drawRect(thumbX - 1, thumbY - 1, mThumbW + 2, 1, 0xFFFFFF20);
			Renderer::drawRect(thumbX - 1, thumbY + mThumbH, mThumbW + 2, 1, 0xFFFFFF20);
			Renderer::drawRect(thumbX - 1, thumbY, 1, mThumbH, 0xFFFFFF20);
			Renderer::drawRect(thumbX + mThumbW, thumbY, 1, mThumbH, 0xFFFFFF20);
		}
	}
}

void GuiControlCenter::refresh()
{
	mVolume = std::clamp(mVolume, 0, 100);
	mVolumeValue->setText(std::to_string(mVolume) + "%");
	mSaveStatesCount->setText(std::to_string(mSaveStates.size()));

	if (mPage == Page::Main)
	{
		mMainSelected = std::clamp(mMainSelected, 0, mainRowCount() - 1);
		mTitle->setColor(mTitleColor);
		mHint->setColor(mHintColor);
		mTitle->setText(_("CONTROL CENTER"));
		mHint->setText(mVolumeAvailable
		        ? _("UP/DOWN  NAVIGATE\nLEFT/RIGHT  VOLUME\nA  SELECT   B  RESUME")
		        : _("UP/DOWN  NAVIGATE\nA  SELECT   B  RESUME"));
		mSaveStatesLabel->setText(_("SAVE STATES"));

		for (int i = 0; i < mainRowCount(); ++i)
		{
			const unsigned int color = i == mMainSelected ? mSelectedColor : mTextColor;
			switch (mainRowAt(i))
			{
			case Row::Volume:
				mVolumeLabel->setColor(color);
				mVolumeValue->setColor(color);
				break;
			case Row::SaveStates:
				mSaveStatesLabel->setColor(color);
				mSaveStatesCount->setColor(i == mMainSelected ? mSelectedColor : mDimColor);
				break;
			case Row::Shortcuts:
				mShortcutsLabel->setColor(color);
				break;
			case Row::Quit:
				mQuit->setColor(color);
				break;
			case Row::Resume:
				mResume->setColor(color);
				break;
			}
		}
	}
	else if (mPage == Page::Shortcuts)
	{
		mTitle->setText(_("SHORTCUTS"));
		mTitle->setColor(mTitleColor);
		mHint->setColor(mHintColor);
		mHint->setText(_("UP/DOWN  SCROLL\nB  BACK"));
	}
	else
	{
		if (mAwaitingSave)
		{
			mTitle->setText(_("SAVE STATE"));
			mTitle->setColor(mTitleColor);
			mHint->setText(_("PRESS HOTKEY + Y TO SAVE\nB  CANCEL"));
			mHint->setColor(mHintColor);
		}
		else if (mConfirmDelete)
		{
			mTitle->setText(_("DELETE SAVE STATE?"));
			mTitle->setColor(mWarningColor);
			mHint->setText(_("A  DELETE   B  CANCEL"));
			mHint->setColor(mWarningColor);
		}
		else
		{
			mTitle->setText(_("SAVE STATES"));
			mTitle->setColor(mTitleColor);
			mHint->setText(_("UP/DOWN  SELECT\nA  LOAD/CREATE\nY  DELETE   B  BACK"));
			mHint->setColor(mHintColor);
		}

		refreshSaveRows();
	}
}

void GuiControlCenter::refreshStats()
{
	const MemoryUsage ram = readSystemRam();
	const MemoryUsage vram = readGpuVram();
	const bool ramWasAvailable = mRamAvailable;
	const bool vramWasAvailable = mVramAvailable;

	mRamAvailable = ram.available;
	mVramAvailable = vram.available;
	mRamPercent = ram.percent;
	mVramPercent = vram.percent;
	mRamValue->setText(ram.available ? formatUsage(ram) : "");
	mVramValue->setText(vram.available ? formatUsage(vram) : "");

	if ((ramWasAvailable != mRamAvailable || vramWasAvailable != mVramAvailable) && mPage == Page::Main)
		relayout();
}

void GuiControlCenter::refreshSaveRows()
{
	if (saveItemCount() == 0)
	{
		mEmptyStates->setVisible(true);
		for (auto& row : mSaveRows)
			row->setVisible(false);
		for (auto& thumb : mSaveThumbs)
			thumb->setVisible(false);
		return;
	}

	mEmptyStates->setVisible(false);
	mSaveSelected = std::clamp(mSaveSelected, 0, saveItemCount() - 1);
	if (mSaveSelected < mSaveOffset)
		mSaveOffset = mSaveSelected;
	if (mSaveSelected >= mSaveOffset + VisibleSaveRows)
		mSaveOffset = mSaveSelected - VisibleSaveRows + 1;

	for (int i = 0; i < VisibleSaveRows; ++i)
	{
		const int index = mSaveOffset + i;
		if (index >= saveItemCount())
		{
			mSaveRows[i]->setVisible(false);
			mSaveThumbs[i]->setVisible(false);
			continue;
		}

		const int stateIndex = index - (canCreateState() ? 1 : 0);
		mSaveThumbs[i]->setVisible(false);
		if (canCreateState() && index == 0)
			mSaveRows[i]->setText(_("CREATE NEW STATE"));
		else if (stateIndex >= 0 && stateIndex < static_cast<int>(mSaveStates.size()))
		{
			const ControlCenterSaveState& state = mSaveStates[stateIndex];
			mSaveRows[i]->setText(state.label + "\n" + state.date);

			if (!state.thumbnail.empty() && Utils::FileSystem::exists(state.thumbnail))
			{
				if (mSaveThumbs[i]->getImagePath() != state.thumbnail)
					mSaveThumbs[i]->setImage(state.thumbnail);
				mSaveThumbs[i]->setVisible(true);
			}
		}
		mSaveRows[i]->setColor(index == mSaveSelected ? mSelectedColor : mTextColor);
		mSaveRows[i]->setVisible(true);
	}
}

bool GuiControlCenter::input(InputConfig* config, Input input)
{
	// The panel holds the pads while it has the focus: hotkey + start still quits the game.
	if (config->isMappedTo("hotkey", input))
	{
		mHotkeyDown = input.value != 0;
		return true;
	}

	if (mHotkeyDown && input.value != 0 && config->isMappedTo("start", input))
	{
		if (mOnQuit)
			mOnQuit();
		close();
		return true;
	}

	if (input.value == 0)
		return true;

	// A/B seemed to reach the game instead of this panel on RetroArch; the debug log
	// shows whether the press arrives here and which action it is mapped to.
	{
		std::string mapped;
		for (const std::string& name : config->getMappedTo(input))
			mapped += (mapped.empty() ? "" : ", ") + name;
		LOG(LogDebug) << "ControlCenter input: " << input.string() << " -> " << (mapped.empty() ? "(unmapped)" : mapped);
	}

	// While the emulator is waiting for its own save chord, the sidebar only accepts a cancel.
	if (mAwaitingSave)
	{
		if (config->isMappedTo("b", input) || config->isMappedTo("select", input) ||
		    (input.type == TYPE_KEY && input.id == SDLK_ESCAPE))
			cancelAwaitingSave();
		return true;
	}

	if (input.type == TYPE_KEY && input.id == SDLK_ESCAPE)
	{
		if (mConfirmDelete)
		{
			mConfirmDelete = false;
			relayout();
			refresh();
		}
		else if (mPage == Page::SaveStates || mPage == Page::Shortcuts)
			backToMain();
		else
			close();
		return true;
	}

	if (mPage == Page::Shortcuts)
	{
		if (config->isMappedLike("up", input))
			moveShortcuts(-1);
		else if (config->isMappedLike("down", input))
			moveShortcuts(1);
		else if (config->isMappedTo("b", input) || config->isMappedTo("select", input))
			backToMain();
		else
			return false;

		return true;
	}

	if (mPage == Page::SaveStates)
	{
		// Deletion is confirmed inline: the sidebar stays visible and the menu remains readable.
		if (mConfirmDelete)
		{
			if (config->isMappedTo("a", input) || config->isMappedTo("start", input))
			{
				const int stateIndex = mSaveSelected - (canCreateState() ? 1 : 0);
				mConfirmDelete = false;
				if (stateIndex >= 0 && stateIndex < static_cast<int>(mSaveStates.size()) && mOnDeleteState)
					mOnDeleteState(stateIndex);
				relayout();
				refresh();
			}
			else if (config->isMappedTo("b", input) || config->isMappedTo("select", input))
			{
				mConfirmDelete = false;
				relayout();
				refresh();
			}
			return true;
		}

		if (config->isMappedLike("up", input))
			moveSave(-1);
		else if (config->isMappedLike("down", input))
			moveSave(1);
		else if (config->isMappedTo("a", input) || config->isMappedTo("start", input))
			loadSelectedState();
		else if (config->isMappedTo("y", input))
		{
			const int stateIndex = mSaveSelected - (canCreateState() ? 1 : 0);
			if (stateIndex >= 0 && stateIndex < static_cast<int>(mSaveStates.size()))
			{
				mConfirmDelete = true;
				relayout();
				refresh();
			}
		}
		else if (config->isMappedTo("b", input) || config->isMappedTo("select", input))
			backToMain();
		else
			return false;

		return true;
	}

	if (config->isMappedLike("up", input))
		moveMain(-1);
	else if (config->isMappedLike("down", input))
		moveMain(1);
	else if (config->isMappedLike("left", input))
		adjust(-5);
	else if (config->isMappedLike("right", input))
		adjust(5);
	else if (config->isMappedTo("a", input) || config->isMappedTo("start", input))
		activate();
	else if (config->isMappedTo("b", input) || config->isMappedTo("select", input))
		close();
	else
		return false;

	return true;
}

void GuiControlCenter::moveMain(int delta)
{
	mMainSelected = (mMainSelected + delta + mainRowCount()) % mainRowCount();
	refresh();
}

void GuiControlCenter::moveSave(int delta)
{
	const int count = saveItemCount();
	if (count <= 0)
		return;

	mSaveSelected = (mSaveSelected + delta + count) % count;
	refresh();
}

void GuiControlCenter::moveShortcuts(int delta)
{
	const int maximum = std::max(0, shortcutCount() - mVisibleShortcutRows);
	mShortcutOffset = std::clamp(mShortcutOffset + delta, 0, maximum);
	relayout();
	refresh();
}

void GuiControlCenter::adjust(int delta)
{
	if (!mVolumeAvailable || mainRowAt(mMainSelected) != Row::Volume)
		return;

	mVolume = std::clamp(mVolume + delta, 0, 100);
	if (mVolume > 0)
		mRestoreVolume = mVolume;
	if (mOnVolume)
		mOnVolume(mVolume);
	refresh();
}

void GuiControlCenter::activate()
{
	switch (mainRowAt(mMainSelected))
	{
	case Row::Volume:
		if (!mVolumeAvailable)
			return;

		mVolume = mVolume > 0 ? 0 : mRestoreVolume;
		if (mOnVolume)
			mOnVolume(mVolume);
		refresh();
		break;

	case Row::SaveStates:
		openSavePage();
		break;

	case Row::Shortcuts:
		openShortcutsPage();
		break;

	case Row::Quit:
		if (mOnQuit)
			mOnQuit();
		close();
		break;

	case Row::Resume:
		close();
		break;
	}
}

void GuiControlCenter::openSavePage()
{
	mConfirmDelete = false;
	mPage = Page::SaveStates;
	mSaveSelected = 0;
	mSaveOffset = 0;
	relayout();
	refresh();
}

void GuiControlCenter::openShortcutsPage()
{
	mShortcutOffset = 0;
	mPage = Page::Shortcuts;
	relayout();
	refresh();
}

void GuiControlCenter::cancelAwaitingSave()
{
	if (!mAwaitingSave)
		return;

	mAwaitingSave = false;
	if (mOnAwaitSave)
		mOnAwaitSave(false);
	relayout();
	refresh();
}

void GuiControlCenter::finishSaveState(const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable)
{
	mAwaitingSave = false;
	setSaveStates(saveStates, saveStatesAvailable);
	mPage = Page::SaveStates;
	mSaveSelected = saveStates.empty() ? 0 : 1;
	mSaveOffset = 0;
	relayout();
	refresh();
}

void GuiControlCenter::backToMain()
{
	mConfirmDelete = false;
	mAwaitingSave = false;
	mPage = Page::Main;
	relayout();
	refresh();
}

void GuiControlCenter::loadSelectedState()
{
	if (canCreateState() && mSaveSelected == 0)
	{
		if (mSaveStatesCreatable)
		{
			if (mOnCreateState)
				mOnCreateState();
			close();
		}
		else
		{
			mAwaitingSave = true;
			if (mOnAwaitSave)
				mOnAwaitSave(true);
			relayout();
			refresh();
		}
		return;
	}

	const int stateIndex = mSaveSelected - (canCreateState() ? 1 : 0);
	if (stateIndex < 0 || stateIndex >= static_cast<int>(mSaveStates.size()) || mOnLoadState == nullptr)
		return;

	mOnLoadState(stateIndex);
	close();
}

std::vector<HelpPrompt> GuiControlCenter::getHelpPrompts()
{
	if (mPage == Page::Shortcuts)
	{
		std::vector<HelpPrompt> prompts;
		prompts.push_back(HelpPrompt("b", _("BACK")));
		return prompts;
	}

	if (mPage == Page::SaveStates)
	{
		std::vector<HelpPrompt> prompts;
		if (mAwaitingSave)
		{
			prompts.push_back(HelpPrompt("b", _("CANCEL")));
			return prompts;
		}
		prompts.push_back(HelpPrompt("up/down", _("SELECT")));
		prompts.push_back(HelpPrompt("a", _("LOAD STATE")));
		prompts.push_back(HelpPrompt("y", _("DELETE")));
		prompts.push_back(HelpPrompt("b", _("BACK")));
		return prompts;
	}

	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt("up/down", _("NAVIGATE")));
	if (mVolumeAvailable)
		prompts.push_back(HelpPrompt("left/right", _("VOLUME")));
	prompts.push_back(HelpPrompt("a", _("SELECT")));
	prompts.push_back(HelpPrompt("b", _("RESUME")));
	return prompts;
}
