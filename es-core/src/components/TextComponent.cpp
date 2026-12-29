#include "components/TextComponent.h"

#include "es_rust_label.h"

static int8_t sideOf(Alignment align)
{
	return align == ALIGN_LEFT ? -1 : (align == ALIGN_RIGHT ? 1 : 0);
}

TextComponent::TextComponent(Window* window)
    : RustThemeComponent(window),
      mFont(Font::get(FONT_SIZE_MEDIUM)), mBindingDefaults(false), mAutoCalcExtent(true, true),
      mOptions(es_label_init(state())), mBonusColor(0), mHasBonusColor(false)
{
}

TextComponent::TextComponent(Window* window, const std::string& text, const std::shared_ptr<Font>& font, unsigned int color, Alignment align,
    Vector3f pos, Vector2f size, unsigned int bgcolor)
    : RustThemeComponent(window),
      mBindingDefaults(false), mAutoCalcExtent(true, true),
      mOptions(es_label_init(state())), mBonusColor(0), mHasBonusColor(false)
{
	mOptions->horizontal = sideOf(align);
	setFont(font);
	setColor(color);
	setBackgroundColor(bgcolor);
	setText(text);
	setPosition(pos);
	setSize(size);
}

void TextComponent::setHorizontalAlignment(Alignment align)
{
	const int8_t side = sideOf(align);
	if (mOptions->horizontal == side)
		return;

	mOptions->horizontal = side;
	onTextChanged();
}

void TextComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	mAutoCalcExtent = Vector2i((getSize().x() == 0), (getSize().y() == 0));   // auto size axes
	onTextChanged();                                                          // rebuild the cache
}

void TextComponent::onPaddingChanged()
{
	onTextChanged();
}

void TextComponent::setFont(const std::shared_ptr<Font>& font)
{
	if (mFont == font || (mFont != nullptr && font != nullptr && mFont->isSame(*font)))
		return;

	mFont = font;
	onTextChanged();
}

void TextComponent::setFont(const std::string& path, int size)
{
	const int fontSize = size > 0 ? size : (mFont ? mFont->getSize() : FONT_SIZE_MEDIUM);                      // keep size
	const std::string fontPath = !path.empty() ? path : (mFont ? mFont->getPath() : Font::getDefaultPath());   // keep path
	setFont(Font::get(fontSize, fontPath));
}

void TextComponent::setText(const std::string& text)
{
	if (mText == text)
		return;

	mText = text;
	es_label_restart(state(), !mText.empty());
	onTextChanged();
}

void TextComponent::setValue(const std::string& value)
{
	setText(value);
}

std::string TextComponent::getValue() const
{
	return mText;
}
