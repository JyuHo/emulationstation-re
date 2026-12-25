#include "components/TextComponent.h"
#include "es_rust.h"

#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

namespace
{
	struct Measure
	{
		Font& font;
		float lineSpacing;
		float letterSpacing;
	};

	float getWidth(void* measure, EsText text)
	{
		const auto* with = static_cast<const Measure*>(measure);
		return with->font.sizeText(Utils::RustText::text(text), with->lineSpacing, with->letterSpacing).x();
	}
}   // namespace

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

	const bool isMultiline = es_text_has_lines(mMultiline, mAutoScroll == AutoScrollType::HORIZONTAL, mSize.y(), sy, mFont->getHeight(mLineSpacing));
	const unsigned int color = es_color_fade_text(mColor, getOpacity());

	if (!isMultiline)
	{
		Measure measure = { *f, mLineSpacing, mLetterSpacing };
		std::string line;
		const bool isLong = es_text_one_line(Utils::RustText::view(text), sx, mAutoScroll == AutoScrollType::NONE, &measure, getWidth, &line, Utils::RustText::append);

		auto align = mHorizontalAlignment;
		if (isLong && mAutoScroll == AutoScrollType::HORIZONTAL)
			align = EsLocale::isRTL() ? ALIGN_RIGHT : ALIGN_LEFT;

		mTextCache = std::shared_ptr<TextCache>(f->buildTextCache(line, Vector2f(0, 0), color, sx, align, mLineSpacing, mLetterSpacing));
	}
	else
		mTextCache = std::shared_ptr<TextCache>(f->buildTextCache(f->wrapText(text, sx, mLetterSpacing), Vector2f(0, 0), color, sx, mHorizontalAlignment, mLineSpacing, mLetterSpacing));
}
