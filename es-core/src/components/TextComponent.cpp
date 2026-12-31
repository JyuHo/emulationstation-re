#include "components/TextComponent.h"

#include "es_rust_label.h"
#include "utils/RustText.h"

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
	mOptions->horizontal = es_text_horizontal_side(static_cast<uint8_t>(align));
	setFont(font);
	setColor(color);
	setBackgroundColor(bgcolor);
	setText(text);
	setPosition(pos);
	setSize(size);
}

void TextComponent::setHorizontalAlignment(Alignment align)
{
	const int8_t side = es_text_horizontal_side(static_cast<uint8_t>(align));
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
	int32_t fontSize = 0;
	std::string fontPath;
	const int32_t currentSize = mFont ? mFont->getSize() : 0;
	const std::string currentPath = mFont ? mFont->getPath() : std::string();
	es_text_font_choice(Utils::RustText::view(path), size, mFont != nullptr, currentSize, Utils::RustText::view(currentPath),
	    Utils::RustText::view(Font::getDefaultPath()), FONT_SIZE_MEDIUM, &fontSize, &fontPath, Utils::RustText::append);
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
