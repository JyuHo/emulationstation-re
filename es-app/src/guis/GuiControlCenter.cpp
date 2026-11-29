#include "guis/GuiControlCenter.h"

#include "InputConfig.h"
#include "LocaleES.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "guis/GuiMsgBox.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "utils/FileSystemUtil.h"

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <cmath>

GuiControlCenter::GuiControlCenter(Window* window, const std::string& game, const std::string& artwork, int volume, bool volumeAvailable,
    const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable, bool saveStatesCreatable,
    const std::function<void(int)>& onVolume, const std::function<void()>& onQuit,
    const std::function<void(int)>& onLoadState, const std::function<void(int)>& onDeleteState,
    const std::function<void()>& onCreateState)
    : GuiComponent(window), mSaveStates(saveStates), mMainRows(), mArtwork(artwork),
      mOnVolume(onVolume), mOnQuit(onQuit), mOnLoadState(onLoadState),
      mOnDeleteState(onDeleteState), mOnCreateState(onCreateState),
      mVolume(std::clamp(volume, 0, 100)), mVolumeAvailable(volumeAvailable),
      mSaveStatesAvailable(saveStatesAvailable), mSaveStatesCreatable(saveStatesCreatable)
{
	if (mVolume > 0)
		mRestoreVolume = mVolume;

	if (mVolumeAvailable)
		mMainRows.push_back(Row::Volume);
	if (mSaveStatesAvailable)
		mMainRows.push_back(Row::SaveStates);
	mMainRows.push_back(Row::Quit);
	mMainRows.push_back(Row::Resume);

	const auto& theme = ThemeData::getMenuTheme();
	mTextColor = theme->Text.color;
	mDimColor = theme->TextSmall.color;
	mSelectedColor = theme->Text.selectedColor;
	mSelectorColor = theme->Text.selectorColor;

	mTitle = std::make_shared<TextComponent>(mWindow, _("CONTROL CENTER"), theme->Title.font, theme->Title.color, ALIGN_CENTER);
	mTitle->setUppercase(true);

	mGame = std::make_shared<TextComponent>(mWindow, game, theme->Text.font, theme->Text.color, ALIGN_CENTER);

	mVolumeLabel = std::make_shared<TextComponent>(mWindow, _("VOLUME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mVolumeValue = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, mTextColor, ALIGN_RIGHT);
	mSaveStatesLabel = std::make_shared<TextComponent>(mWindow, _("SAVE STATES"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mQuit = std::make_shared<TextComponent>(mWindow, _("QUIT GAME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mResume = std::make_shared<TextComponent>(mWindow, _("RESUME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mHint = std::make_shared<TextComponent>(mWindow, "", theme->TextSmall.font, mDimColor, ALIGN_CENTER);
	mHint->setUppercase(true);
	mEmptyStates = std::make_shared<TextComponent>(mWindow, _("NO SAVE STATES"), theme->Text.font, mDimColor, ALIGN_CENTER);
	mPreview = std::make_shared<ImageComponent>(mWindow);

	addChild(mTitle.get());
	addChild(mGame.get());
	addChild(mVolumeLabel.get());
	addChild(mVolumeValue.get());
	addChild(mSaveStatesLabel.get());
	addChild(mQuit.get());
	addChild(mResume.get());
	addChild(mHint.get());
	addChild(mEmptyStates.get());
	addChild(mPreview.get());
	mPreview->setVisible(false);

	for (int i = 0; i < VisibleSaveRows; ++i)
	{
		auto row = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, mTextColor, ALIGN_LEFT);
		mSaveRows.push_back(row);
		addChild(row.get());
		row->setVisible(false);
	}

	mEmptyStates->setVisible(false);

	setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	refresh();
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

void GuiControlCenter::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	relayout();
}

void GuiControlCenter::relayout()
{
	const float width = Renderer::getScreenWidth();
	const float height = Renderer::getScreenHeight();

	mPad = std::max(14.0f, height * 0.025f);
	const float titleH = mTitle->getFont()->getHeight() * 1.7f;
	const float gameH = mGame->getFont()->getHeight() * 1.5f;
	mRowH = mQuit->getFont()->getHeight() * 2.4f;
	const float hintH = mHint->getFont()->getHeight() * 2.0f;

	const bool hasArtwork = !mArtwork.empty() && Utils::FileSystem::exists(mArtwork);
	const bool savePage = mPage == Page::SaveStates;
	const bool showPreview = savePage || hasArtwork;
	const int rows = savePage ? std::max(3, visibleSaveRows()) : mainRowCount();
	mCardW = (savePage || hasArtwork) ? std::min(width * 0.88f, 1120.0f) : std::min(width * 0.78f, 960.0f);
	const float previewW = showPreview ? mCardW * (savePage ? 0.30f : 0.25f) : 0.0f;
	const float textW = mCardW - 4 * mPad - previewW;
	mCardH = mPad * 2 + titleH + gameH + mRowH * rows + hintH;
	mCardX = (width - mCardW) / 2;
	mCardY = (height - mCardH) / 2;
	mRowsY = mCardY + mPad + titleH + gameH;

	mTitle->setPosition(mCardX + mPad, mCardY + mPad);
	mTitle->setSize(mCardW - 2 * mPad, titleH);

	mGame->setPosition(mCardX + mPad, mCardY + mPad + titleH);
	mGame->setSize(mCardW - 2 * mPad, gameH);
	mGame->setVisible(!mGame->getText().empty());

	mHint->setPosition(mCardX + mPad, mCardY + mCardH - mPad - hintH);
	mHint->setSize(mCardW - 2 * mPad, hintH);

	const bool main = mPage == Page::Main;
	mVolumeLabel->setVisible(main && mVolumeAvailable);
	mVolumeValue->setVisible(main && mVolumeAvailable);
	mSaveStatesLabel->setVisible(main && mSaveStatesAvailable);
	mQuit->setVisible(main);
	mResume->setVisible(main);
	mEmptyStates->setVisible(!main && saveItemCount() == 0);
	mPreview->setVisible(false);

	for (auto& row : mSaveRows)
		row->setVisible(false);

	if (main)
	{
		const float rowW = std::min(textW, mCardW - 4 * mPad);
		for (int i = 0; i < mainRowCount(); ++i)
		{
			const float rowY = mRowsY + i * mRowH;
			switch (mainRowAt(i))
			{
			case Row::Volume:
				mVolumeLabel->setPosition(mCardX + mPad * 2, rowY + mRowH * 0.2f);
				mVolumeLabel->setSize(rowW * 0.45f, mRowH * 0.6f);
				mVolumeValue->setPosition(mCardX + mPad * 2 + rowW * 0.5f, rowY + mRowH * 0.2f);
				mVolumeValue->setSize(rowW * 0.5f, mRowH * 0.6f);
				break;
			case Row::SaveStates:
				mSaveStatesLabel->setPosition(mCardX + mPad * 2, rowY + mRowH * 0.2f);
				mSaveStatesLabel->setSize(rowW, mRowH * 0.6f);
				break;
			case Row::Quit:
				mQuit->setPosition(mCardX + mPad * 2, rowY + mRowH * 0.2f);
				mQuit->setSize(rowW, mRowH * 0.6f);
				break;
			case Row::Resume:
				mResume->setPosition(mCardX + mPad * 2, rowY + mRowH * 0.2f);
				mResume->setSize(rowW, mRowH * 0.6f);
				break;
			}
		}
	}
	else
	{
		const int visible = std::min(VisibleSaveRows, saveItemCount());
		for (int i = 0; i < VisibleSaveRows; ++i)
		{
			if (i >= visible)
				break;

			const float rowY = mRowsY + i * mRowH;
			mSaveRows[i]->setPosition(mCardX + mPad * 2, rowY + mRowH * 0.2f);
			mSaveRows[i]->setSize(textW, mRowH * 0.6f);
			mSaveRows[i]->setVisible(true);
		}

		mEmptyStates->setPosition(mCardX + mPad * 2, mRowsY + mRowH * 0.2f);
		mEmptyStates->setSize(textW, mRowH * 0.6f);

		refreshSaveRows();
	}

	if (showPreview)
	{
		mPreviewX = mCardX + mCardW - mPad - previewW;
		mPreviewY = mRowsY;
		mPreviewW = previewW;
		mPreviewH = mRowH * rows - mPad;
		mPreview->setMaxSize(previewW, mPreviewH);
		mPreview->setPosition(mPreviewX, mPreviewY);
	}
	else
	{
		mPreviewX = mPreviewY = mPreviewW = mPreviewH = 0;
		mPreview->setVisible(false);
	}
}

void GuiControlCenter::render(const Transform4x4f& parentTrans)
{
	const Transform4x4f trans = parentTrans * getTransform();
	Renderer::setMatrix(trans);

	Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x000000C4);

	const unsigned int border = (mSelectorColor & 0xFFFFFF00u) | 0x70u;
	Renderer::drawRoundRect(mCardX - 4, mCardY - 4, mCardW + 8, mCardH + 8, 20.0f, 0x00000070);
	Renderer::drawRoundRect(mCardX, mCardY, mCardW, mCardH, 16.0f, border);
	Renderer::drawRoundRect(mCardX + 2, mCardY + 2, mCardW - 4, mCardH - 4, 14.0f, 0x101014F2);

	// separator under the title and above the footer
	const float lineY = mRowsY - mPad * 0.45f;
	Renderer::drawRect(mCardX + mPad, lineY, mCardW - 2 * mPad, 1, 0xFFFFFF20);
	const float footerY = mCardY + mCardH - mPad - mHint->getSize().y() - mPad * 0.35f;
	Renderer::drawRect(mCardX + mPad, footerY, mCardW - 2 * mPad, 1, 0xFFFFFF15);

	if (mPreview->isVisible() && mPreviewW > 0)
	{
		Renderer::drawRoundRect(mPreviewX - 3, mPreviewY - 3, mPreviewW + 6, mPreviewH + 6, 13.0f, 0x00000080);
		Renderer::drawRoundRect(mPreviewX, mPreviewY, mPreviewW, mPreviewH, 10.0f, 0xFFFFFF10);
	}

	float selectedY = -1;
	if (mPage == Page::Main && mainRowCount() > 0)
		selectedY = mRowsY + mMainSelected * mRowH;
	else if (mPage == Page::SaveStates && saveItemCount() > 0)
		selectedY = mRowsY + (mSaveSelected - mSaveOffset) * mRowH;

	if (selectedY >= 0)
	{
		Renderer::drawRoundRect(mCardX + mPad * 0.4f, selectedY + mRowH * 0.08f,
		    mCardW - mPad * 0.8f, mRowH * 0.84f, 10.0f, mSelectorColor);
		Renderer::drawRoundRect(mCardX + mPad * 0.4f, selectedY + mRowH * 0.2f,
		    3.0f, mRowH * 0.6f, 1.5f, mSelectedColor);
	}

	GuiComponent::render(parentTrans);
}

void GuiControlCenter::refresh()
{
	mVolume = std::clamp(mVolume, 0, 100);
	mVolumeValue->setText(std::to_string(mVolume) + "%");

	if (mPage == Page::Main)
	{
		mMainSelected = std::clamp(mMainSelected, 0, mainRowCount() - 1);
		mTitle->setText(_("CONTROL CENTER"));
		mHint->setText(mVolumeAvailable
		        ? _("UP/DOWN NAVIGATE   LEFT/RIGHT VOLUME   A SELECT   B RESUME")
		        : _("UP/DOWN NAVIGATE   A SELECT   B RESUME"));
		mSaveStatesLabel->setText(_("SAVE STATES") + " (" + std::to_string(mSaveStates.size()) + ")");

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
				break;
			case Row::Quit:
				mQuit->setColor(color);
				break;
			case Row::Resume:
				mResume->setColor(color);
				break;
			}
		}

		if (!mArtwork.empty() && Utils::FileSystem::exists(mArtwork))
		{
			if (mPreview->getImagePath() != mArtwork)
				mPreview->setImage(mArtwork);
			mPreview->setVisible(true);
		}
		else
			mPreview->setVisible(false);
	}
	else
	{
		mTitle->setText(_("SAVE STATES"));
		std::string hint = _("UP/DOWN SELECT   A LOAD/CREATE   Y DELETE   B BACK");
		mHint->setText(hint);
		refreshSaveRows();
	}
}

void GuiControlCenter::refreshSaveRows()
{
	if (saveItemCount() == 0)
	{
		mEmptyStates->setVisible(true);
		mPreview->setVisible(false);
		for (auto& row : mSaveRows)
			row->setVisible(false);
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
			continue;
		}

		const int stateIndex = index - (mSaveStatesCreatable ? 1 : 0);
		if (mSaveStatesCreatable && index == 0)
			mSaveRows[i]->setText(_("CREATE NEW STATE"));
		else if (stateIndex >= 0 && stateIndex < static_cast<int>(mSaveStates.size()))
		{
			const ControlCenterSaveState& state = mSaveStates[stateIndex];
			mSaveRows[i]->setText(state.label + "    " + state.date);
		}
		mSaveRows[i]->setColor(index == mSaveSelected ? mSelectedColor : mTextColor);
		mSaveRows[i]->setVisible(true);
	}

	const int selectedState = mSaveSelected - (mSaveStatesCreatable ? 1 : 0);
	if (selectedState >= 0 && selectedState < static_cast<int>(mSaveStates.size()))
	{
		const ControlCenterSaveState& selected = mSaveStates[selectedState];
		if (!selected.thumbnail.empty() && Utils::FileSystem::exists(selected.thumbnail))
		{
			if (mPreview->getImagePath() != selected.thumbnail)
				mPreview->setImage(selected.thumbnail);
			mPreview->setVisible(true);
		}
		else
			mPreview->setVisible(false);
	}
	else if (!mArtwork.empty() && Utils::FileSystem::exists(mArtwork))
	{
		if (mPreview->getImagePath() != mArtwork)
			mPreview->setImage(mArtwork);
		mPreview->setVisible(true);
	}
	else
		mPreview->setVisible(false);
}

bool GuiControlCenter::input(InputConfig* config, Input input)
{
	if (input.value == 0)
		return true;

	if (input.type == TYPE_KEY && input.id == SDLK_ESCAPE)
	{
		if (mPage == Page::SaveStates)
			backToMain();
		else
			close();
		return true;
	}

	if (mPage == Page::SaveStates)
	{
		if (config->isMappedLike("up", input))
			moveSave(-1);
		else if (config->isMappedLike("down", input))
			moveSave(1);
		else if (config->isMappedTo("a", input) || config->isMappedTo("start", input))
			loadSelectedState();
		else if (config->isMappedTo("y", input))
		{
			const int stateIndex = mSaveSelected - (mSaveStatesCreatable ? 1 : 0);
			if (stateIndex >= 0 && stateIndex < static_cast<int>(mSaveStates.size()))
			{
				mWindow->pushGui(new GuiMsgBox(mWindow, _("DELETE THIS SAVE STATE?"), _("YES"), [this, stateIndex]
				    {
						if (mOnDeleteState)
							mOnDeleteState(stateIndex); }, _("NO"), nullptr));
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
	if (mSaveStates.empty())
		return;

	const int count = static_cast<int>(mSaveStates.size());
	mSaveSelected = (mSaveSelected + delta + count) % count;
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
	mPage = Page::SaveStates;
	mSaveSelected = 0;
	mSaveOffset = 0;
	relayout();
	refresh();
}

void GuiControlCenter::backToMain()
{
	mPage = Page::Main;
	relayout();
	refresh();
}

void GuiControlCenter::loadSelectedState()
{
	if (mSaveStatesCreatable && mSaveSelected == 0)
	{
		if (mOnCreateState)
			mOnCreateState();
		close();
		return;
	}

	const int stateIndex = mSaveSelected - (mSaveStatesCreatable ? 1 : 0);
	if (stateIndex < 0 || stateIndex >= static_cast<int>(mSaveStates.size()) || mOnLoadState == nullptr)
		return;

	mOnLoadState(stateIndex);
	close();
}

std::vector<HelpPrompt> GuiControlCenter::getHelpPrompts()
{
	if (mPage == Page::SaveStates)
	{
		std::vector<HelpPrompt> prompts;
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
