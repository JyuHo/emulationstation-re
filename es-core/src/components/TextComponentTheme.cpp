#include "components/TextComponent.h"

#include "utils/StringUtil.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#define AUTO_SCROLL_RESET_DELAY 6000
#define AUTO_SCROLL_DELAY 6000   // ms to wait before we start to scroll
#define AUTO_SCROLL_SPEED 150    // ms between scrolls

void TextComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	GuiComponent::applyTheme(theme, view, element, properties);

	using namespace ThemeFlags;

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, getThemeTypeName());
	if (!elem)
		return;

	if (properties & ALIGNMENT)
	{
		if (elem->has("alignment"))
		{
			std::string str = elem->get<std::string>("alignment");
			if (str == "left")
				setHorizontalAlignment(ALIGN_LEFT);
			else if (str == "center")
				setHorizontalAlignment(ALIGN_CENTER);
			else if (str == "right")
				setHorizontalAlignment(ALIGN_RIGHT);
			else
				LOG(LogError) << "Unknown text alignment string: " << str;
		}

		if (elem->has("verticalAlignment"))
		{
			std::string str = elem->get<std::string>("verticalAlignment");
			if (str == "top")
				setVerticalAlignment(ALIGN_TOP);
			else if (str == "center")
				setVerticalAlignment(ALIGN_CENTER);
			else if (str == "bottom")
				setVerticalAlignment(ALIGN_BOTTOM);
			else
				LOG(LogError) << "Unknown text alignment string: " << str;
		}
	}

	if (properties & TEXT)
	{
		if (elem->has("text"))
		{
			mSourceText = elem->get<std::string>("text");
			setText(mSourceText);
		}
		else
			mSourceText = "";

		if (elem->has("emptyTextDefaults"))
			mBindingDefaults = elem->get<bool>("emptyTextDefaults");
		else
			mBindingDefaults = mExtraType != ExtraType::EXTRACHILDREN;
	}

	if (properties & FORCE_UPPERCASE && elem->has("forceUppercase"))
		setUppercase(elem->get<bool>("forceUppercase"));

	if (properties & LINE_SPACING && elem->has("lineSpacing"))
		setLineSpacing(elem->get<float>("lineSpacing"));

	if (properties & LINE_SPACING && elem->has("letterSpacing"))
		setLetterSpacing(elem->get<float>("letterSpacing"));

	if (properties & COLOR)
	{
		if (elem->has("color"))
			setColor(elem->get<unsigned int>("color"));

		if (elem->has("backgroundColor"))
		{
			setBackgroundColor(elem->get<unsigned int>("backgroundColor"));
			setRenderBackground(true);
		}
		else
			setRenderBackground(false);

		if (elem->has("extraTextColor"))
			setBonusTextColor(elem->get<unsigned int>("extraTextColor"));

		if (elem->has("glowColor"))
			mGlowColor = elem->get<unsigned int>("glowColor");
		else
			mGlowColor = 0;

		if (elem->has("glowSize"))
			mGlowSize = (int)elem->get<float>("glowSize");

		if (elem->has("glowOffset"))
			mGlowOffset = elem->get<Vector2f>("glowOffset");

		if (elem->has("reflexion"))
			mReflection = elem->get<Vector2f>("reflexion");
		else
			mReflection = Vector2f::Zero();

		if (elem->has("reflexionOnFrame"))
			mReflectOnBorders = elem->get<bool>("reflexionOnFrame");
		else
			mReflectOnBorders = false;

		if (elem->has("multiLine"))
		{
			auto multiLine = elem->get<std::string>("multiLine");
			if (multiLine == "true")
				setMultiLine(MultiLineType::MULTILINE);
			else if (multiLine == "false")
				setMultiLine(MultiLineType::SINGLELINE);
			else
				setMultiLine(MultiLineType::AUTO);
		}

		if (elem->has("autoScrollDelay"))
			mAutoScrollDelay = (int)Math::clamp(elem->get<float>("autoScrollDelay"), 0, 1000000);

		if (elem->has("autoScrollSpeed"))
			mAutoScrollSpeed = (int)Math::clamp(elem->get<float>("autoScrollSpeed"), 10, 1000000);

		if (elem->has("singleLineScroll"))
			setAutoScroll(elem->get<bool>("singleLineScroll"));
		else if (elem->has("autoScroll"))
		{
			auto autoScroll = elem->get<std::string>("autoScroll");
			if (autoScroll == "horizontal")
				setAutoScroll(AutoScrollType::HORIZONTAL);
			else if (autoScroll == "vertical")
				setAutoScroll(AutoScrollType::VERTICAL);
			else
				setAutoScroll(AutoScrollType::NONE);
		}
		else
			setAutoScroll(AutoScrollType::NONE);
	}

	setFont(Font::getFromTheme(elem, properties, mFont));
}
