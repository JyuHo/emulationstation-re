#include "anim/ThemeStoryboardParser.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

ThemeAnimation* createTextStoryboardAnimation(ThemeData::ElementPropertyType type, const pugi::xml_node& node,
    const std::string& relativePath, const ThemeVariables& variables)
{
	switch (type)
	{
	case ThemeData::ElementPropertyType::PATH:
	{
		auto* animation = new ThemePathAnimation();
		if (node.attribute("from"))
			animation->from = Utils::FileSystem::resolveRelativePath(
			    variables.resolvePlaceholders(node.attribute("from").as_string()), relativePath, true);
		if (node.attribute("to"))
			animation->to = Utils::FileSystem::resolveRelativePath(
			    variables.resolvePlaceholders(node.attribute("to").as_string()), relativePath, true);
		return animation;
	}

	case ThemeData::ElementPropertyType::STRING:
	{
		auto* animation = new ThemeStringAnimation();
		if (node.attribute("from"))
			animation->from = variables.resolvePlaceholders(node.attribute("from").as_string());
		if (node.attribute("to"))
			animation->to = variables.resolvePlaceholders(node.attribute("to").as_string());
		return animation;
	}

	default:
		return nullptr;
	}
}
