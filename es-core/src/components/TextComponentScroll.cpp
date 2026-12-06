#include "components/TextComponent.h"

#include "utils/StringUtil.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#define AUTO_SCROLL_RESET_DELAY 6000
#define AUTO_SCROLL_DELAY 6000   // ms to wait before we start to scroll
#define AUTO_SCROLL_SPEED 150    // ms between scrolls

void TextComponent::setAutoScroll(bool scroll)
{
	setAutoScroll(scroll ? AutoScrollType::HORIZONTAL : AutoScrollType::NONE);
}

void TextComponent::setAutoScroll(AutoScrollType value)
{
	if (mAutoScroll == value)
		return;

	mAutoScroll = value;

	if (mAutoScroll != AutoScrollType::NONE && !mText.empty())
		mMarqueeTime = -mAutoScrollDelay + mAutoScrollSpeed;
	else
		mMarqueeTime = 0;

	onSizeChanged();
}

void TextComponent::setMultiLine(MultiLineType value)
{
	if (mMultiline == value)
		return;

	mMultiline = value;
	onTextChanged();
}
