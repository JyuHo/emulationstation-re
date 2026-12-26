#include "components/TextComponent.h"

#include "es_rust_label.h"
#include "math/Misc.h"
#include "ThemeData.h"

using Property = ThemeData::ThemeElement::Property;
using PropertyType = Property::PropertyType;

// The themes write the size of a font as a part of the screen
static float getFontScale()
{
	return (float)Math::min(Renderer::getScreenHeight(), Renderer::getScreenWidth());
}

Property TextComponent::getProperty(const std::string name)   // NOLINT(performance-unnecessary-value-param)
{
	if (name == "size" || name == "maxSize" || name == "minSize")
		return mSize / (getParent() ? getParent()->getSize() : Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight()));
	if (name == "text" || name == "value")
		return mText;
	if (name == "fontPath")
		return mFont ? mFont->getPath() : std::string();
	if (name == "fontSize")
		return mFont ? mFont->getSize() / getFontScale() : 0.0f;

	return RustThemeComponent::getProperty(name);
}

bool TextComponent::setTextProperty(const std::string& name, const std::string& value)
{
	if (name == "fontPath")
		setFont(value, 0);
	else if (name == "multiLine")
		setMultiLine(value == "true" ? MultiLineType::MULTILINE : (value == "false" ? MultiLineType::SINGLELINE : MultiLineType::AUTO));
	else if (name == "autoScroll")
		setAutoScroll(value == "horizontal" ? AutoScrollType::HORIZONTAL : (value == "vertical" ? AutoScrollType::VERTICAL : AutoScrollType::NONE));
	else if (name == "text")
		setText(value);
	else if (name == "value")
		setValue(value);
	else
		return false;

	return true;
}

void TextComponent::setProperty(const std::string name, const Property& value)   // NOLINT(performance-unnecessary-value-param)
{
	if (value.type == PropertyType::String && setTextProperty(name, value.s))
		return;

	if (value.type == PropertyType::Float && name == "fontSize")
		setFont("", value.f * getFontScale());
	else if (value.type == PropertyType::Float && name == "lineSpacing")
		setLineSpacing(value.f);
	else if (value.type == PropertyType::Bool && name == "singleLineScroll")
		setAutoScroll(value.b);
	else if (value.type == PropertyType::Int && name == "color")
		setColor(value.i);
	else
		RustThemeComponent::setProperty(name, value);
}

TextComponent::AutoScrollType TextComponent::getAutoScroll()
{
	return static_cast<AutoScrollType>(mOptions->scroll);
}

TextComponent::MultiLineType TextComponent::getMultiLine()
{
	return static_cast<MultiLineType>(mOptions->lines);
}
