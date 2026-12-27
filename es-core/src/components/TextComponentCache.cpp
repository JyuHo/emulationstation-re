#include "components/TextComponent.h"

#include "es_rust_label.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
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

std::string TextComponent::getShownText() const
{
	return mOptions->isUppercase ? Utils::String::toUpper(mText) : mText;
}

void TextComponent::onTextChanged()
{
	es_label_forget_length(state());
	mTextCache = nullptr;

	if (mAutoCalcExtent.x())
	{
		auto text = getShownText();
		if (getMultiLine() == MultiLineType::SINGLELINE)
		{
			size_t newline = text.find('\n');
			if (newline != std::string::npos)
				text = text.substr(0, newline);   // single line of text - stop at the first newline since it'll mess everything up
		}

		mSize = mFont->sizeText(text, mOptions->lineSpacing, mOptions->letterSpacing);
		mSize[0] += mPadding.x() + mPadding.z();
	}
	else if (mAutoCalcExtent.y())
	{
		if (getMultiLine() == MultiLineType::SINGLELINE)
			mSize[1] = mFont->getHeight() + mPadding.y() + mPadding.w();
		else
			mSize[1] = mFont->sizeWrappedText(getShownText(), getSize().x(), mOptions->lineSpacing, mOptions->letterSpacing).y() + mPadding.y() + mPadding.w();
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

	std::string text = getShownText();

	std::shared_ptr<Font> f = mFont;
	Alignment align = mOptions->horizontal < 0 ? ALIGN_LEFT : (mOptions->horizontal > 0 ? ALIGN_RIGHT : ALIGN_CENTER);

	const int sy = mSize.y() - mPadding.y() - mPadding.w();
	const bool isMultiline = es_text_has_lines(mOptions->lines, getAutoScroll() == AutoScrollType::HORIZONTAL, mSize.y(), sy, mFont->getHeight(mOptions->lineSpacing));
	const unsigned int color = es_color_fade_text(mOptions->color, getOpacity());

	if (!isMultiline)
	{
		Measure measure = { *f, mOptions->lineSpacing, mOptions->letterSpacing };
		std::string line;
		const bool isLong = es_text_one_line(Utils::RustText::view(text), sx, getAutoScroll() == AutoScrollType::NONE, &measure, getWidth, &line, Utils::RustText::append);

		if (isLong && getAutoScroll() == AutoScrollType::HORIZONTAL)
			align = EsLocale::isRTL() ? ALIGN_RIGHT : ALIGN_LEFT;

		mTextCache = std::shared_ptr<TextCache>(f->buildTextCache(line, Vector2f(0, 0), color, sx, align, mOptions->lineSpacing, mOptions->letterSpacing));
	}
	else
		mTextCache = std::shared_ptr<TextCache>(f->buildTextCache(f->wrapText(text, sx, mOptions->letterSpacing), Vector2f(0, 0), color, sx, align, mOptions->lineSpacing, mOptions->letterSpacing));
}
