#include "components/TextComponent.h"

#include "utils/StringUtil.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#define AUTO_SCROLL_RESET_DELAY 6000
#define AUTO_SCROLL_DELAY 6000   // ms to wait before we start to scroll
#define AUTO_SCROLL_SPEED 150    // ms between scrolls

void TextComponent::onTextChanged()
{
	mTextLength = -1;
	mTextCache = nullptr;

	if (mAutoCalcExtent.x())
	{
		auto text = mUppercase ? Utils::String::toUpper(mText) : mText;
		if (mMultiline == MultiLineType::SINGLELINE)
		{
			size_t newline = text.find('\n');
			if (newline != std::string::npos)
				text = text.substr(0, newline);   // single line of text - stop at the first newline since it'll mess everything up
		}

		mSize = mFont->sizeText(text, mLineSpacing, mLetterSpacing);
		mSize[0] += mPadding.x() + mPadding.z();
	}
	else if (mAutoCalcExtent.y())
	{
		if (mMultiline == MultiLineType::SINGLELINE)
			mSize[1] = mFont->getHeight() + mPadding.y() + mPadding.w();
		else
			mSize[1] = mFont->sizeWrappedText(mUppercase ? Utils::String::toUpper(mText) : mText, getSize().x(), mLineSpacing, mLetterSpacing).y() + mPadding.y() + mPadding.w();
	}
}

void TextComponent::buildTextCache()
{
	if (!mFont || mText.empty())
	{
		mTextCache.reset();
		return;
	}

	int sx = mSize.x() - mPadding.x() - mPadding.z();
	int sy = mSize.y() - mPadding.y() - mPadding.w();

	std::string text = mUppercase ? Utils::String::toUpper(mText) : mText;

	std::shared_ptr<Font> f = mFont;

	bool isMultiline = mMultiline == MultiLineType::MULTILINE;
	if (mMultiline == MultiLineType::AUTO)
		isMultiline = (mAutoScroll != AutoScrollType::HORIZONTAL) && (mSize.y() == 0 || sy > mFont->getHeight(mLineSpacing) * 1.8f);

	bool addAbbrev = false;
	if (!isMultiline)
	{
		size_t newline = text.find('\n');
		if (newline != std::string::npos)
			text = text.substr(0, newline);   // single line of text - stop at the first newline since it'll mess everything up

		addAbbrev = newline != std::string::npos;
	}

	auto color = (mColor & 0xFFFFFF00u) | (unsigned char)((mColor & 0xFFu) * (getOpacity() / 255.0));

	Vector2f size = f->sizeText(text, mLineSpacing, mLetterSpacing);
	if (!isMultiline)
	{
		auto align = mHorizontalAlignment;

		if (sx && text.size() && (size.x() > (sx + 1) || addAbbrev) && (mAutoScroll == AutoScrollType::NONE))
		{
			// abbreviate text
			const std::string abbrev = "...";
			Vector2f abbrevSize = f->sizeText(abbrev, mLineSpacing, mLetterSpacing);

			std::string textCopy = text;

			size_t cursor = 0;
			while (cursor >= 0 && cursor < textCopy.size())
			{
				auto newCursor = Utils::String::nextCursor(textCopy, cursor);
				if (cursor == newCursor)
					continue;

				cursor = newCursor;

				std::string testText = textCopy.substr(0, cursor);
				size = f->sizeText(testText, mLineSpacing, mLetterSpacing);

				if (size.x() + abbrevSize.x() > sx)
					break;

				text = testText;
			}

			text.append(abbrev);
		}
		else if (sx && text.size() && size.x() > (sx + 1) && mAutoScroll == AutoScrollType::HORIZONTAL)
		{
			if (EsLocale::isRTL())
			{
				align = ALIGN_RIGHT;
			}
			else
			{
				align = ALIGN_LEFT;
			}
		}

		mTextCache = std::shared_ptr<TextCache>(f->buildTextCache(text, Vector2f(0, 0), color, sx, align, mLineSpacing, mLetterSpacing));
	}
	else
		mTextCache = std::shared_ptr<TextCache>(f->buildTextCache(f->wrapText(text, sx, mLetterSpacing), Vector2f(0, 0), color, sx, mHorizontalAlignment, mLineSpacing, mLetterSpacing));
}
