#include "anim/ThemeStoryboardParser.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

ThemeAnimation* createTextStoryboardAnimation(ThemeData::ElementPropertyType type, const Utils::Xml::Node& node,
    const std::string& relativePath, const ThemeVariables& variables)
{
	switch (type)
	{
	case ThemeData::ElementPropertyType::PATH:
	{
		auto* animation = new ThemePathAnimation();
		if (node.hasAttribute("from"))
			animation->from = Utils::FileSystem::resolveRelativePath(
			    variables.resolvePlaceholders(node.attribute("from")), relativePath, true);
		if (node.hasAttribute("to"))
			animation->to = Utils::FileSystem::resolveRelativePath(
			    variables.resolvePlaceholders(node.attribute("to")), relativePath, true);
		return animation;
	}

	case ThemeData::ElementPropertyType::STRING:
	{
		auto* animation = new ThemeStringAnimation();
		if (node.hasAttribute("from"))
			animation->from = variables.resolvePlaceholders(node.attribute("from"));
		if (node.hasAttribute("to"))
			animation->to = variables.resolvePlaceholders(node.attribute("to"));
		return animation;
	}

	default:
		return nullptr;
	}
}
