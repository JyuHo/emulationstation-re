#include "components/TextComponent.h"

#include "utils/StringUtil.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#define AUTO_SCROLL_RESET_DELAY 6000
#define AUTO_SCROLL_DELAY 6000   // ms to wait before we start to scroll
#define AUTO_SCROLL_SPEED 150    // ms between scrolls

TextComponent::TextComponent(Window* window)
    : GuiComponent(window),
      mFont(Font::get(FONT_SIZE_MEDIUM)), mBindingDefaults(false), mAutoCalcExtent(true, true), mColor(0x000000FF),
      mBgColor(0), mRenderBackground(false), mUppercase(false), mHorizontalAlignment(ALIGN_LEFT),
      mVerticalAlignment(ALIGN_CENTER), mLineSpacing(1.5f), mLetterSpacing(0.0f), mGlowColor(0), mGlowSize(2), mGlowOffset(Vector2f(0, 0)), mReflection(0.0f, 0.0f), mReflectOnBorders(false),
      mTextLength(-1), mAutoScrollDelay(AUTO_SCROLL_DELAY), mAutoScrollSpeed(AUTO_SCROLL_SPEED), mBonusColor(0), mHasBonusColor(false),
      mAutoScroll(AutoScrollType::NONE), mMultiline(MultiLineType::AUTO)
{
	mMarqueeOffset = 0;
	mMarqueeOffset2 = 0;
	mMarqueeTime = 0;
}

TextComponent::TextComponent(Window* window, const std::string& text, const std::shared_ptr<Font>& font, unsigned int color, Alignment align,
    Vector3f pos, Vector2f size, unsigned int bgcolor)
    : GuiComponent(window),
      mFont(nullptr), mBindingDefaults(false), mAutoCalcExtent(true, true), mColor(0x000000FF),
      mBgColor(0), mRenderBackground(false), mUppercase(false), mHorizontalAlignment(align),
      mVerticalAlignment(ALIGN_CENTER), mLineSpacing(1.5f), mLetterSpacing(0.0f), mGlowColor(0), mGlowSize(2), mGlowOffset(Vector2f(0, 0)), mReflection(0.0f, 0.0f), mReflectOnBorders(false),
      mTextLength(-1), mAutoScrollDelay(AUTO_SCROLL_DELAY), mAutoScrollSpeed(AUTO_SCROLL_SPEED), mBonusColor(0), mHasBonusColor(false),
      mAutoScroll(AutoScrollType::NONE), mMultiline(MultiLineType::AUTO)
{
	setFont(font);
	setColor(color);
	setBackgroundColor(bgcolor);
	setText(text);
	setPosition(pos);
	setSize(size);

	mMarqueeOffset = 0;
	mMarqueeOffset2 = 0;
	mMarqueeTime = 0;
}

void TextComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	mAutoCalcExtent = Vector2i((getSize().x() == 0), (getSize().y() == 0));   // auto size axes
	onTextChanged();                                                          // rebuild the cache
}

void TextComponent::setFont(const std::shared_ptr<Font>& font)
{
	if (mFont == font)   // already set
		return;

	mFont = font;
	onTextChanged();
}

void TextComponent::setFont(const std::string& path, int size)
{
	std::shared_ptr<Font> font;
	int fontSize = size > 0 ? size : (mFont ? mFont->getSize() : FONT_SIZE_MEDIUM);                      // keep size
	std::string fontPath = !path.empty() ? path : (mFont ? mFont->getPath() : Font::getDefaultPath());   // keep path

	font = Font::get(fontSize, fontPath);   // cached font
	if (mFont != font)
	{
		mFont = font;
		onTextChanged();
	}
}

//  Set the color of the font/text
void TextComponent::setColor(unsigned int color)
{
	if (mColor == color)   // unchanged
		return;

	mColor = color;   // text color
	onColorChanged();
}

void TextComponent::setBonusTextColor(unsigned int color)
{
	if (mBonusColor == color)   // unchanged
		return;

	mBonusColor = color;     // extra text color
	mHasBonusColor = true;   // enable bonus color
	onColorChanged();
}

//  Set the color of the background box
void TextComponent::setBackgroundColor(unsigned int color)
{
	mBgColor = color;   // background box
}

void TextComponent::setRenderBackground(bool render)
{
	mRenderBackground = render;   // draw the box
}

//  Scale the opacity
void TextComponent::onOpacityChanged()
{
	onColorChanged();
}

void TextComponent::setText(const std::string& text)
{
	if (mText == text)   // unchanged
		return;

	mText = text;   // new value
	mMarqueeOffset = 0;
	mMarqueeOffset2 = 0;

	if (mAutoScroll != AutoScrollType::NONE && !mText.empty())
		mMarqueeTime = -mAutoScrollDelay + mAutoScrollSpeed;   // restart scroll
	else
		mMarqueeTime = 0;   // static text

	onTextChanged();
}

void TextComponent::setUppercase(bool uppercase)
{
	if (mUppercase == uppercase)
		return;

	mUppercase = uppercase;
	onTextChanged();
}
