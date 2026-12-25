#include "components/TextComponent.h"
#include "es_rust.h"

#include "utils/StringUtil.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

void TextComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if (!mShowing)
	{
		mMarqueeTime = 0;
		mMarqueeOffset = 0;
		mMarqueeOffset2 = 0;
		return;
	}

	int sy = mSize.y() - mPadding.y() - mPadding.w();

	const bool isMultiline = es_text_has_lines(mMultiline, mAutoScroll == AutoScrollType::HORIZONTAL, mSize.y(), sy, mFont->getHeight(mLineSpacing));
	EsMoving moving = { mMarqueeOffset, mMarqueeOffset2, mMarqueeTime };

	if (mAutoScroll == AutoScrollType::HORIZONTAL && !isMultiline && mSize.x() > 0)
	{
		if (mTextLength < 0)
			mTextLength = mFont->sizeText(mUppercase ? Utils::String::toUpper(mText) : mText).x();

		const EsMovingLine line = { static_cast<float>(mTextLength), mSize.x() - mPadding.x() - mPadding.z(), mFont->getAlphabetWidth(), 1000.0f };
		es_moving_go_around(&moving, deltaTime, &line);
	}
	else if (mAutoScroll == AutoScrollType::VERTICAL && mSize.y() > 0)
	{
		if (mTextLength < 0)
			mTextLength = mFont->sizeWrappedText(mUppercase ? Utils::String::toUpper(mText) : mText, getSize().x(), mLineSpacing, mLetterSpacing).y();

		const int room = mSize.y() - mPadding.y() - mPadding.y();
		es_moving_go_down(&moving, deltaTime, mTextLength, room, mAutoScrollDelay, mAutoScrollSpeed);
	}
	else
		moving = {};

	mMarqueeOffset = moving.offset;
	mMarqueeOffset2 = moving.second;
	mMarqueeTime = moving.time;
}

void TextComponent::onShow()
{
	GuiComponent::onShow();

	mMarqueeOffset = 0;
	mMarqueeOffset2 = 0;

	if (mAutoScroll != AutoScrollType::NONE && !mText.empty())
		mMarqueeTime = -mAutoScrollDelay + mAutoScrollSpeed;
	else
		mMarqueeTime = 0;
}

void TextComponent::onColorChanged()
{
	if (!mTextCache)
		return;

	if (mHasBonusColor)
		mTextCache->setColors(es_color_fade_text(mColor, getOpacity()), mBonusColor);
	else
		mTextCache->setColor(es_color_fade_text(mColor, getOpacity()));
}
