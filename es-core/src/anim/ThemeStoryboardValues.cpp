#include "anim/ThemeStoryboardParser.h"

#include "utils/HtmlColor.h"
#include "utils/StringUtil.h"

namespace
{
	std::string value(const Utils::Xml::Node& node, const char* name, const ThemeVariables& variables)
	{
		return variables.resolvePlaceholders(node.attribute(name));
	}
}   // namespace

ThemeAnimation* createSimpleStoryboardAnimation(ThemeData::ElementPropertyType type, const Utils::Xml::Node& node,
    const ThemeVariables& variables)
{
	switch (type)
	{
	case ThemeData::ElementPropertyType::NORMALIZED_RECT:
	{
		auto* animation = new ThemeVector4Animation();
		if (node.hasAttribute("from"))
			animation->from = Vector4f::parseString(value(node, "from", variables));
		if (node.hasAttribute("to"))
			animation->to = Vector4f::parseString(value(node, "to", variables));
		return animation;
	}

	case ThemeData::ElementPropertyType::NORMALIZED_PAIR:
	{
		auto* animation = new ThemeVector2Animation();
		if (node.hasAttribute("from"))
			animation->from = Vector2f::parseString(value(node, "from", variables));
		if (node.hasAttribute("to"))
			animation->to = Vector2f::parseString(value(node, "to", variables));
		return animation;
	}

	case ThemeData::ElementPropertyType::COLOR:
	{
		auto* animation = new ThemeColorAnimation();
		if (node.hasAttribute("from"))
			animation->from = Utils::HtmlColor::parse(value(node, "from", variables));
		if (node.hasAttribute("to"))
			animation->to = Utils::HtmlColor::parse(value(node, "to", variables));
		return animation;
	}

	case ThemeData::ElementPropertyType::FLOAT:
	{
		auto* animation = new ThemeFloatAnimation();
		if (node.hasAttribute("from"))
			animation->from = Utils::String::toFloat(value(node, "from", variables));
		if (node.hasAttribute("to"))
			animation->to = Utils::String::toFloat(value(node, "to", variables));
		return animation;
	}

	case ThemeData::ElementPropertyType::BOOLEAN:
	{
		auto* animation = new ThemeBoolAnimation();
		if (node.hasAttribute("from"))
			animation->from = Utils::String::toBoolean(value(node, "from", variables));
		if (node.hasAttribute("to"))
			animation->to = Utils::String::toBoolean(value(node, "to", variables));
		return animation;
	}

	default:
		return nullptr;
	}
}
