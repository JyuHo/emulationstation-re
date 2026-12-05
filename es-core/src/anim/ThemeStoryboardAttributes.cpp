#include "anim/ThemeStoryboardParser.h"

#include "utils/StringUtil.h"

#include <cstring>

namespace
{
	int parseRepeat(const std::string& text, int fallback)
	{
		if (text == "forever" || text == "infinite")
			return 0;
		if (!text.empty() && text != "none")
			return Utils::String::toInteger(text);
		return fallback;
	}

	ThemeAnimation::EasingMode parseEasing(const std::string& mode)
	{
		if (mode == "easein")
			return ThemeAnimation::EasingMode::EaseIn;
		if (mode == "easeincubic")
			return ThemeAnimation::EasingMode::EaseInCubic;
		if (mode == "easeinquint")
			return ThemeAnimation::EasingMode::EaseInQuint;
		if (mode == "easeout")
			return ThemeAnimation::EasingMode::EaseOut;
		if (mode == "easeoutcubic")
			return ThemeAnimation::EasingMode::EaseOutCubic;
		if (mode == "easeoutquint")
			return ThemeAnimation::EasingMode::EaseOutQuint;
		if (mode == "easeinout")
			return ThemeAnimation::EasingMode::EaseInOut;
		if (mode == "bump")
			return ThemeAnimation::EasingMode::Bump;
		return ThemeAnimation::EasingMode::Linear;
	}
}   // namespace

void applyStoryboardAttributes(ThemeAnimation* animation, const pugi::xml_node& node)
{
	std::string mode = "linear";

	for (pugi::xml_attribute attribute : node.attributes())
	{
		if (std::strcmp(attribute.name(), "enabled") == 0)
		{
			const std::string enabled = attribute.as_string();
			animation->enabled = enabled == "true" || enabled == "1";

			if (enabled.find('{') != std::string::npos && enabled.find(':') != std::string::npos &&
			    enabled.find('}') != std::string::npos)
				animation->enabledExpression = enabled;
		}
		else if (std::strcmp(attribute.name(), "begin") == 0)
			animation->begin = Utils::String::toInteger(attribute.as_string());
		else if (std::strcmp(attribute.name(), "duration") == 0)
			animation->duration = Utils::String::toInteger(attribute.as_string());
		else if (std::strcmp(attribute.name(), "repeat") == 0)
			animation->repeat = parseRepeat(attribute.as_string(), animation->repeat);
		else if (std::strcmp(attribute.name(), "autoreverse") == 0 || std::strcmp(attribute.name(), "autoReverse") == 0)
		{
			const std::string reverse = attribute.as_string();
			animation->autoReverse = reverse == "true" || reverse == "1";
		}
		else if (std::strcmp(attribute.name(), "mode") == 0 || std::strcmp(attribute.name(), "easingMode") == 0)
			mode = Utils::String::toLower(attribute.as_string());
	}

	animation->easingMode = parseEasing(mode);
}
