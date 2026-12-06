#include "components/TextComponent.h"

#include "utils/StringUtil.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#define AUTO_SCROLL_RESET_DELAY 6000
#define AUTO_SCROLL_DELAY 6000   // ms to wait before we start to scroll
#define AUTO_SCROLL_SPEED 150    // ms between scrolls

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

	bool isMultiline = mMultiline == MultiLineType::MULTILINE;
	if (mMultiline == MultiLineType::AUTO)
		isMultiline = (mAutoScroll != AutoScrollType::HORIZONTAL) && (mSize.y() == 0 || sy > mFont->getHeight(mLineSpacing) * 1.8f);   // 1.95f

	if (mAutoScroll == AutoScrollType::HORIZONTAL && !isMultiline && mSize.x() > 0)
	{
		// always reset the marquee offsets
		mMarqueeOffset = 0;
		mMarqueeOffset2 = 0;

		// if we're not scrolling and this object's text goes outside our size, marquee it!
		std::string text = mUppercase ? Utils::String::toUpper(mText) : mText;

		if (mTextLength < 0)
			mTextLength = mFont->sizeText(text).x();

		const float textLength = mTextLength;
		const float limit = mSize.x() - mPadding.x() - mPadding.z();

		if (textLength > limit)
		{
			// loop
			// pixels per second ( based on nes-mini font at 1920x1080 to produce a speed of 200 )
			const float speed = mFont->sizeText("ABCDEFGHIJKLMNOPQRSTUVWXYZ").x() * 0.247f;
			const float delay = 1000;
			const float scrollLength = textLength;
			const float returnLength = speed * 1.5f;
			const float scrollTime = (scrollLength * 1000) / speed;
			const float returnTime = (returnLength * 1000) / speed;
			const int maxTime = (int)(delay + scrollTime + returnTime);

			mMarqueeTime += deltaTime;
			while (mMarqueeTime > maxTime)
				mMarqueeTime -= maxTime;

			mMarqueeOffset = (int)(Math::Scroll::loop(delay, scrollTime + returnTime, (float)mMarqueeTime, scrollLength + returnLength));

			if (mMarqueeOffset > (scrollLength - (limit - returnLength)))
			{
				mMarqueeOffset2 = (int)(mMarqueeOffset - (scrollLength + returnLength));
				if (mMarqueeOffset2 == 0)
					mMarqueeOffset = 0;
			}
		}
	}
	else if (mAutoScroll == AutoScrollType::VERTICAL && mSize.y() > 0)
	{
		// if we're not scrolling and this object's text goes outside our size, marquee it!

		if (mTextLength < 0)
			mTextLength = mFont->sizeWrappedText(mUppercase ? Utils::String::toUpper(mText) : mText, getSize().x(), mLineSpacing, mLetterSpacing).y();

		int textLength = mTextLength;
		int limit = mSize.y() - mPadding.y() - mPadding.y();

		if (textLength > limit)
		{
			mMarqueeTime += deltaTime;

			while (mMarqueeTime >= mAutoScrollSpeed)
			{
				mMarqueeOffset += 1;
				mMarqueeTime -= mAutoScrollSpeed;
			}

			if (textLength < limit)
				mMarqueeOffset = 0;
			else if (mMarqueeOffset + limit >= textLength)
			{
				mMarqueeOffset = textLength - limit;
				mMarqueeOffset2 += deltaTime;
				if (mMarqueeOffset2 >= AUTO_SCROLL_RESET_DELAY)
				{
					mMarqueeOffset = 0;
					mMarqueeOffset2 = 0;
					mMarqueeTime = -mAutoScrollDelay + mAutoScrollSpeed;
				}
			}
		}
	}
	else
	{
		mMarqueeTime = 0;
		mMarqueeOffset = 0;
		mMarqueeOffset2 = 0;
	}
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
		mTextCache->setColors((mColor & 0xFFFFFF00u) | (unsigned char)((mColor & 0xFFu) * (getOpacity() / 255.0)), mBonusColor);
	else
		mTextCache->setColor((mColor & 0xFFFFFF00u) | (unsigned char)((mColor & 0xFFu) * (getOpacity() / 255.0)));
}
