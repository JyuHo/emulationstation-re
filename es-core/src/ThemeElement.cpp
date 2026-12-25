#include "ThemeElement.h"

#include "anim/ThemeStoryboard.h"
#include "es_rust_theme.h"
#include "utils/RustText.h"

ThemeElement::ThemeElement(const ThemeElement& src)
{
	extra = src.extra;
	type = src.type;
	properties = src.properties;
	children = src.children;

	for (const auto& sb : src.mStoryBoards)
		mStoryBoards[sb.first] = new ThemeStoryboard(*sb.second);
}

ThemeElement::~ThemeElement()
{
	for (const auto& sb : mStoryBoards)
		delete sb.second;

	mStoryBoards.clear();
}

ThemeElement::Property::Property(const EsThemeValue& value)
{
	type = PropertyType::Unknown;

	switch (value.kind)
	{
	case ES_THEME_NONE:
		break;
	case ES_THEME_TEXT:
		*this = Utils::RustText::text(value.text);
		break;
	case ES_THEME_COLOR:
		*this = static_cast<unsigned int>(value.color);
		break;
	case ES_THEME_FLOAT:
		*this = value.numbers[0];
		break;
	case ES_THEME_BOOL:
		*this = value.isTrue;
		break;
	case ES_THEME_PAIR:
		*this = Vector2f(value.numbers[0], value.numbers[1]);
		break;
	case ES_THEME_RECT:
		*this = Vector4f(value.numbers[0], value.numbers[1], value.numbers[2], value.numbers[3]);
		break;
	}
}
