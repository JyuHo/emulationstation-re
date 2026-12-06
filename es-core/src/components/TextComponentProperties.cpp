#include "components/TextComponent.h"

#include "utils/StringUtil.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#define AUTO_SCROLL_RESET_DELAY 6000
#define AUTO_SCROLL_DELAY 6000   // ms to wait before we start to scroll
#define AUTO_SCROLL_SPEED 150    // ms between scrolls

ThemeData::ThemeElement::Property TextComponent::getProperty(const std::string name)
{
	Vector2f scale = getParent() ? getParent()->getSize() : Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	if (name == "size" || name == "maxSize" || name == "minSize")
		return mSize / scale;
	else if (name == "color")
		return mColor;
	else if (name == "backgroundColor")
		return mBgColor;
	else if (name == "glowColor")
		return mGlowColor;
	else if (name == "glowSize")
		return mGlowSize;
	else if (name == "glowOffset")
		return mGlowOffset;
	else if (name == "reflexion")
		return mReflection;
	else if (name == "lineSpacing")
		return mLineSpacing;
	else if (name == "text")
		return mText;
	else if (name == "fontPath")
		return mFont ? mFont->getPath() : std::string();
	else if (name == "fontSize")
		return mFont ? mFont->getSize() / ((float)Math::min(Renderer::getScreenHeight(), Renderer::getScreenWidth())) : 0.0f;
	else if (name == "value")
		return mText;
	else if (name == "autoScroll")
	{
		if (getAutoScroll() == AutoScrollType::HORIZONTAL)
			return "horizontal";
		if (getAutoScroll() == AutoScrollType::VERTICAL)
			return "vertical";

		return std::string();
	}
	else if (name == "autoScrollDelay")
		return (unsigned int)mAutoScrollDelay;
	else if (name == "autoScrollSpeed")
		return (unsigned int)mAutoScrollSpeed;
	else if (name == "singleLineScroll")
		return getAutoScroll() == AutoScrollType::HORIZONTAL;
	else if (name == "multiLine")
	{
		if (getMultiLine() == MultiLineType::MULTILINE)
			return "true";
		if (getMultiLine() == MultiLineType::SINGLELINE)
			return "false";

		return std::string();
	}

	return GuiComponent::getProperty(name);
}

void TextComponent::setProperty(const std::string name, const ThemeData::ThemeElement::Property& value)
{
	if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "fontSize")
		setFont("", value.f * (float)Math::min(Renderer::getScreenHeight(), Renderer::getScreenWidth()));
	if (value.type == ThemeData::ThemeElement::Property::PropertyType::String && name == "fontPath")
		setFont(value.s, 0);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::String && name == "multiLine")
	{
		if (value.s == "true")
			setMultiLine(MultiLineType::MULTILINE);
		else if (value.s == "false")
			setMultiLine(MultiLineType::SINGLELINE);
		else
			setMultiLine(MultiLineType::AUTO);
	}
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::String && name == "autoScroll")
	{
		if (value.s == "horizontal")
			setAutoScroll(AutoScrollType::HORIZONTAL);
		else if (value.s == "vertical")
			setAutoScroll(AutoScrollType::VERTICAL);
		else
			setAutoScroll(AutoScrollType::NONE);
	}
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Bool && name == "singleLineScroll")
		setAutoScroll(value.b);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "color")
		setColor(value.i);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "autoScrollDelay")
		mAutoScrollDelay = value.i;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "autoScrollSpeed")
		mAutoScrollSpeed = value.i;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "backgroundColor")
	{
		setBackgroundColor(value.i);
		setRenderBackground(value.i != 0);
	}
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "glowColor")
		setGlowColor(value.i);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "glowSize")
		setGlowSize(value.f);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Pair && name == "glowOffset")
		setGlowOffset(value.v.x(), value.v.y());
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Pair && name == "reflexion")
		mReflection = value.v;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "lineSpacing")
		setLineSpacing(value.f);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::String && name == "text")
		setText(value.s);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::String && name == "value")
		setValue(value.s);
	else
		GuiComponent::setProperty(name, value);
}

void TextComponent::onPaddingChanged()
{
	onTextChanged();
}
