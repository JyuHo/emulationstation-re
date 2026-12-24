// The C++ code that es-utils/src/theme.rs replaced.
#include "OldThemeData.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "anim/ThemeStoryboard.h"
#include "renderers/Renderer.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/HtmlColor.h"
#include "utils/Platform.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"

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

static void applyStoryboardAttributes(ThemeAnimation* animation, const Utils::Xml::Node& node)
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

static void parseStoryboardRepeat(const Utils::Xml::Node& root, const OldThemeVariables& variables, int& repeat, int& repeatAt)
{
	auto resolve = [&variables](const std::string& value)
	{
		return variables.resolvePlaceholders(value);
	};

	std::string value = resolve(root.attribute("repeat"));
	if (value == "forever" || value == "infinite")
		repeat = 0;
	else if (!value.empty() && value != "none")
		repeat = Utils::String::toInteger(value);

	value = resolve(root.attribute("repeatAt"));
	if (value.empty())
		value = resolve(root.attribute("repeatat"));

	if (!value.empty())
	{
		repeat = 0;
		repeatAt = Utils::String::toInteger(value);
	}
}

// A <sound> child is a one-shot or repeating animation whose value is the
// resolved sound path. Missing files are ignored, like ThemeData does.
static ThemeAnimation* createStoryboardSound(const Utils::Xml::Node& node, const OldThemeVariables& variables,
    const std::string& relativePath)
{
	std::string path = variables.resolvePlaceholders(node.attribute("path"));
	if (path.empty())
		return nullptr;

	path = Utils::FileSystem::resolveRelativePath(path, relativePath, true);
	if (!ResourceManager::getInstance()->fileExists(path))
		return nullptr;

	auto* sound = new ThemeSoundAnimation();
	sound->propertyName = "sound";
	sound->to = path;

	for (const auto& [name, value] : node.attributes())
	{
		if (name == "begin" || name == "at")
			sound->begin = Utils::String::toInteger(value);
		else if (name == "duration")
			sound->duration = Utils::String::toInteger(value);
		else if (name == "repeat")
		{
			const std::string& repeat = value;
			if (repeat == "forever")
				sound->repeat = 0;
			else if (!repeat.empty() && repeat != "none")
				sound->repeat = Utils::String::toInteger(repeat);
		}
		else if (name == "autoreverse" || name == "autoReverse")
		{
			const std::string& reverse = value;
			sound->autoReverse = reverse == "true" || reverse == "1";
		}
	}

	return sound;
}

static ThemeAnimation* createTextStoryboardAnimation(OldThemeData::ElementPropertyType type, const Utils::Xml::Node& node,
    const std::string& relativePath, const OldThemeVariables& variables)
{
	switch (type)
	{
	case OldThemeData::ElementPropertyType::PATH:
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

	case OldThemeData::ElementPropertyType::STRING:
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

namespace
{
	std::string value(const Utils::Xml::Node& node, const char* name, const OldThemeVariables& variables)
	{
		return variables.resolvePlaceholders(node.attribute(name));
	}
}   // namespace

static ThemeAnimation* createSimpleStoryboardAnimation(OldThemeData::ElementPropertyType type, const Utils::Xml::Node& node,
    const OldThemeVariables& variables)
{
	switch (type)
	{
	case OldThemeData::ElementPropertyType::NORMALIZED_RECT:
	{
		auto* animation = new ThemeVector4Animation();
		if (node.hasAttribute("from"))
			animation->from = Vector4f::parseString(value(node, "from", variables));
		if (node.hasAttribute("to"))
			animation->to = Vector4f::parseString(value(node, "to", variables));
		return animation;
	}

	case OldThemeData::ElementPropertyType::NORMALIZED_PAIR:
	{
		auto* animation = new ThemeVector2Animation();
		if (node.hasAttribute("from"))
			animation->from = Vector2f::parseString(value(node, "from", variables));
		if (node.hasAttribute("to"))
			animation->to = Vector2f::parseString(value(node, "to", variables));
		return animation;
	}

	case OldThemeData::ElementPropertyType::COLOR:
	{
		auto* animation = new ThemeColorAnimation();
		if (node.hasAttribute("from"))
			animation->from = Utils::HtmlColor::parse(value(node, "from", variables));
		if (node.hasAttribute("to"))
			animation->to = Utils::HtmlColor::parse(value(node, "to", variables));
		return animation;
	}

	case OldThemeData::ElementPropertyType::FLOAT:
	{
		auto* animation = new ThemeFloatAnimation();
		if (node.hasAttribute("from"))
			animation->from = Utils::String::toFloat(value(node, "from", variables));
		if (node.hasAttribute("to"))
			animation->to = Utils::String::toFloat(value(node, "to", variables));
		return animation;
	}

	case OldThemeData::ElementPropertyType::BOOLEAN:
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

static ThemeAnimation* createStoryboardAnimation(OldThemeData::ElementPropertyType type, const Utils::Xml::Node& node,
    const std::string& relativePath, const OldThemeVariables& variables)
{
	if (type == OldThemeData::ElementPropertyType::PATH || type == OldThemeData::ElementPropertyType::STRING)
		return createTextStoryboardAnimation(type, node, relativePath, variables);

	return createSimpleStoryboardAnimation(type, node, variables);
}

bool readOldStoryboard(ThemeStoryboard& storyboard, const Utils::Xml::Node& root, const std::map<std::string, OldThemeData::ElementPropertyType>& typeMap, const std::string& relativePath, const OldThemeVariables& variables)
{
	if (root.name() != "storyboard")
		return false;

	storyboard.repeat = 1;
	storyboard.eventName = variables.resolvePlaceholders(root.attribute("event"));
	parseStoryboardRepeat(root, variables, storyboard.repeat, storyboard.repeatAt);

	for (const auto& node : root.children("animation"))
	{
		const std::string property = node.attribute("property");
		if (property.empty())
			continue;

		OldThemeData::ElementPropertyType type = static_cast<OldThemeData::ElementPropertyType>(-1);
		auto typeIt = typeMap.find(property);
		if (typeIt != typeMap.cend())
			type = typeIt->second;
		else if (Utils::String::startsWith(property, "shader."))
			type = OldThemeData::ElementPropertyType::FLOAT;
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
		storyboard.animations.push_back(animation);
	}

	for (const auto& node : root.children("sound"))
		if (ThemeAnimation* sound = createStoryboardSound(node, variables, relativePath))
			storyboard.animations.push_back(sound);

	return !storyboard.animations.empty();
}
