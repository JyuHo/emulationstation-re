#include "guis/GuiControlCenter.h"

#include "InputConfig.h"
#include "LocaleES.h"
#include "ThemeData.h"
#include "components/TextComponent.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <cmath>

GuiControlCenter::GuiControlCenter(Window* window, const std::string& game, int volume, bool volumeAvailable,
    const std::function<void(int)>& onVolume, const std::function<void()>& onQuit)
    : GuiComponent(window), mOnVolume(onVolume), mOnQuit(onQuit),
      mVolume(std::clamp(volume, 0, 100)), mVolumeAvailable(volumeAvailable)
{
	if (mVolume > 0)
		mRestoreVolume = mVolume;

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
	mQuit = std::make_shared<TextComponent>(mWindow, _("QUIT GAME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mResume = std::make_shared<TextComponent>(mWindow, _("RESUME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mHint = std::make_shared<TextComponent>(mWindow,
	    _("UP/DOWN NAVIGATE   LEFT/RIGHT VOLUME   A SELECT   B RESUME"),
	    theme->TextSmall.font, mDimColor, ALIGN_CENTER);
	mHint->setUppercase(true);

	addChild(mTitle.get());
	addChild(mGame.get());
	addChild(mVolumeLabel.get());
	addChild(mVolumeValue.get());
	addChild(mQuit.get());
	addChild(mResume.get());
	addChild(mHint.get());

	setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	refresh();
}

GuiControlCenter::Row GuiControlCenter::rowAt(int index) const
{
	if (mVolumeAvailable)
		return index == 0 ? Row::Volume : index == 1 ? Row::Quit
		                                             : Row::Resume;

	return index == 0 ? Row::Quit : Row::Resume;
}

void GuiControlCenter::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	const float width = Renderer::getScreenWidth();
	const float height = Renderer::getScreenHeight();

	mPad = std::max(14.0f, height * 0.025f);
	const float titleH = mTitle->getFont()->getHeight() * 1.7f;
	const float gameH = mGame->getFont()->getHeight() * 1.5f;
	mRowH = mQuit->getFont()->getHeight() * 2.4f;
	const float hintH = mHint->getFont()->getHeight() * 2.0f;

	mCardW = std::min(width * 0.78f, 960.0f);
	mCardH = mPad * 2 + titleH + gameH + mRowH * rowCount() + hintH;
	mCardX = (width - mCardW) / 2;
	mCardY = (height - mCardH) / 2;
	mRowsY = mCardY + mPad + titleH + gameH;

	mTitle->setPosition(mCardX + mPad, mCardY + mPad);
	mTitle->setSize(mCardW - 2 * mPad, titleH);

	mGame->setPosition(mCardX + mPad, mCardY + mPad + titleH);
	mGame->setSize(mCardW - 2 * mPad, gameH);
	mGame->setVisible(!mGame->getText().empty());

	for (int i = 0; i < rowCount(); ++i)
	{
		const float rowY = mRowsY + i * mRowH;
		switch (rowAt(i))
		{
		case Row::Volume:
			mVolumeLabel->setPosition(mCardX + mPad * 2, rowY + mRowH * 0.2f);
			mVolumeLabel->setSize(mCardW * 0.45f, mRowH * 0.6f);
			mVolumeValue->setPosition(mCardX + mCardW * 0.5f, rowY + mRowH * 0.2f);
			mVolumeValue->setSize(mCardW * 0.5f - mPad * 2, mRowH * 0.6f);
			break;
		case Row::Quit:
			mQuit->setPosition(mCardX + mPad * 2, rowY + mRowH * 0.2f);
			mQuit->setSize(mCardW - 4 * mPad, mRowH * 0.6f);
			break;
		case Row::Resume:
			mResume->setPosition(mCardX + mPad * 2, rowY + mRowH * 0.2f);
			mResume->setSize(mCardW - 4 * mPad, mRowH * 0.6f);
			break;
		}
	}

	mVolumeLabel->setVisible(mVolumeAvailable);
	mVolumeValue->setVisible(mVolumeAvailable);

	mHint->setPosition(mCardX + mPad, mCardY + mCardH - mPad - hintH);
	mHint->setSize(mCardW - 2 * mPad, hintH);
}

void GuiControlCenter::render(const Transform4x4f& parentTrans)
{
	const Transform4x4f trans = parentTrans * getTransform();
	Renderer::setMatrix(trans);

	Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x000000C4);
	Renderer::drawRoundRect(mCardX, mCardY, mCardW, mCardH, 16.0f, 0x101014F2);

	const float rowY = mRowsY + mSelected * mRowH;
	Renderer::drawRoundRect(mCardX + mPad * 0.4f, rowY + mRowH * 0.08f,
	    mCardW - mPad * 0.8f, mRowH * 0.84f, 10.0f, mSelectorColor);

	GuiComponent::render(parentTrans);
}

void GuiControlCenter::refresh()
{
	mSelected = std::clamp(mSelected, 0, rowCount() - 1);
	mVolume = std::clamp(mVolume, 0, 100);
	mVolumeValue->setText(std::to_string(mVolume) + "%");

	for (int i = 0; i < rowCount(); ++i)
	{
		const unsigned int color = i == mSelected ? mSelectedColor : mTextColor;
		switch (rowAt(i))
		{
		case Row::Volume:
			mVolumeLabel->setColor(color);
			mVolumeValue->setColor(color);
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

bool GuiControlCenter::input(InputConfig* config, Input input)
{
	if (input.value == 0)
		return true;

	if (input.type == TYPE_KEY && input.id == SDLK_ESCAPE)
	{
		close();
		return true;
	}

	if (config->isMappedLike("up", input))
		move(-1);
	else if (config->isMappedLike("down", input))
		move(1);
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

void GuiControlCenter::move(int delta)
{
	mSelected = (mSelected + delta + rowCount()) % rowCount();
	refresh();
}

void GuiControlCenter::adjust(int delta)
{
	if (!mVolumeAvailable || rowAt(mSelected) != Row::Volume)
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
	switch (rowAt(mSelected))
	{
	case Row::Volume:
		if (!mVolumeAvailable)
			return;

		mVolume = mVolume > 0 ? 0 : mRestoreVolume;
		if (mOnVolume)
			mOnVolume(mVolume);
		refresh();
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

std::vector<HelpPrompt> GuiControlCenter::getHelpPrompts()
{
	return {
		HelpPrompt("up/down", _("NAVIGATE")),
		HelpPrompt("left/right", _("VOLUME")),
		HelpPrompt("a", _("SELECT")),
		HelpPrompt("b", _("RESUME"))
	};
}
