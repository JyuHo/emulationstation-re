#include "components/TextComponent.h"

#include "es_rust_label.h"
#include "Log.h"
#include "ThemeData.h"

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

		setRenderBackground(false);
		setGlowColor(0);
		mOptions->reflection[0] = mOptions->reflection[1] = 0.0f;
		mOptions->reflectsOnFrame = false;
		setFromTheme(*elem, { "backgroundColor", "glowColor", "glowSize", "glowOffset", "reflexion", "reflexionOnFrame" });

		if (elem->has("extraTextColor"))
			setBonusTextColor(elem->get<unsigned int>("extraTextColor"));

		if (elem->has("multiLine"))
			setTextProperty("multiLine", elem->get<std::string>("multiLine"));

		setFromTheme(*elem, { "autoScrollDelay", "autoScrollSpeed" });

		if (elem->has("singleLineScroll"))
			setAutoScroll(elem->get<bool>("singleLineScroll"));
		else
			setTextProperty("autoScroll", elem->has("autoScroll") ? elem->get<std::string>("autoScroll") : "");
	}

	setFont(Font::getFromTheme(elem, properties, mFont));
}
