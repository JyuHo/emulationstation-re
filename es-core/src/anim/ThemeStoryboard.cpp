#include "ThemeStoryboard.h"

#include "anim/ThemeStoryboardParser.h"
#include "Log.h"
#include "utils/StringUtil.h"

#include <cstring>

ThemeStoryboard::ThemeStoryboard(const ThemeStoryboard& src)
{
	eventName = src.eventName;
	repeat = src.repeat;
	repeatAt = src.repeatAt;

	for (const ThemeAnimation* animation : src.animations)
		if (ThemeAnimation* copy = cloneStoryboardAnimation(animation))
			animations.push_back(copy);
}

ThemeStoryboard::~ThemeStoryboard()
{
	for (ThemeAnimation* animation : animations)
		delete animation;

	animations.clear();
}

// A storyboard is an event-triggered sequence of property animations and
// sounds. Variables are resolved at parse time; the parsed animations are
// owned here and cloned by StoryboardAnimator for each component instance.
bool ThemeStoryboard::fromXmlNode(const pugi::xml_node& root, const std::map<std::string, ThemeData::ElementPropertyType>& typeMap, const std::string& relativePath, const ThemeVariables& variables)
{
	if (std::strcmp(root.name(), "storyboard") != 0)
		return false;

	repeat = 1;
	eventName = variables.resolvePlaceholders(root.attribute("event").as_string());
	parseStoryboardRepeat(root, variables, repeat, repeatAt);

	for (pugi::xml_node node = root.child("animation"); node; node = node.next_sibling("animation"))
	{
		const std::string property = node.attribute("property").as_string();
		if (property.empty())
			continue;

		ThemeData::ElementPropertyType type = static_cast<ThemeData::ElementPropertyType>(-1);
		auto typeIt = typeMap.find(property);
		if (typeIt != typeMap.cend())
			type = typeIt->second;
		else if (Utils::String::startsWith(property, "shader."))
			type = ThemeData::ElementPropertyType::FLOAT;
		else
		{
			LOG(LogWarning) << "Unknown storyboard property type \"" << property << "\"";
			continue;
		}

		ThemeAnimation* animation = createStoryboardAnimation(type, node, relativePath, variables);
		if (animation == nullptr)
		{
			LOG(LogWarning) << "Unsupported animation property type \"" << property << "\"";
			continue;
		}

		animation->propertyName = property;
		applyStoryboardAttributes(animation, node);
		animations.push_back(animation);
	}

	for (pugi::xml_node node = root.child("sound"); node; node = node.next_sibling("sound"))
		if (ThemeAnimation* sound = createStoryboardSound(node, variables, relativePath))
			animations.push_back(sound);

	return !animations.empty();
}
