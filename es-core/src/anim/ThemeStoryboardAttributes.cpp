#include "anim/ThemeStoryboardParser.h"

#include "utils/StringUtil.h"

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

void applyStoryboardAttributes(ThemeAnimation* animation, const Utils::Xml::Node& node)
{
	std::string mode = "linear";

	for (const auto& [name, value] : node.attributes())
	{
		if (name == "enabled")
		{
			const std::string& enabled = value;
			animation->enabled = enabled == "true" || enabled == "1";

			if (enabled.find('{') != std::string::npos && enabled.find(':') != std::string::npos &&
			    enabled.find('}') != std::string::npos)
				animation->enabledExpression = enabled;
		}
		else if (name == "begin")
			animation->begin = Utils::String::toInteger(value);
		else if (name == "duration")
			animation->duration = Utils::String::toInteger(value);
		else if (name == "repeat")
			animation->repeat = parseRepeat(value, animation->repeat);
		else if (name == "autoreverse" || name == "autoReverse")
		{
			const std::string& reverse = value;
			animation->autoReverse = reverse == "true" || reverse == "1";
		}
		else if (name == "mode" || name == "easingMode")
			mode = Utils::String::toLower(value);
	}

	animation->easingMode = parseEasing(mode);
}
