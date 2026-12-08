#include "anim/ThemeStoryboardParser.h"

#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <cstring>

// A <sound> child is a one-shot or repeating animation whose value is the
// resolved sound path. Missing files are ignored, like ThemeData does.
ThemeAnimation* createStoryboardSound(const pugi::xml_node& node, const ThemeVariables& variables,
    const std::string& relativePath)
{
	std::string path = variables.resolvePlaceholders(node.attribute("path").as_string());
	if (path.empty())
		return nullptr;

	path = Utils::FileSystem::resolveRelativePath(path, relativePath, true);
	if (!ResourceManager::getInstance()->fileExists(path))
		return nullptr;

	auto* sound = new ThemeSoundAnimation();
	sound->propertyName = "sound";
	sound->to = path;

	for (pugi::xml_attribute attribute : node.attributes())
	{
		if (std::strcmp(attribute.name(), "begin") == 0 || std::strcmp(attribute.name(), "at") == 0)
			sound->begin = Utils::String::toInteger(attribute.as_string());
		else if (std::strcmp(attribute.name(), "duration") == 0)
			sound->duration = Utils::String::toInteger(attribute.as_string());
		else if (std::strcmp(attribute.name(), "repeat") == 0)
		{
			const std::string repeat = attribute.as_string();
			if (repeat == "forever")
				sound->repeat = 0;
			else if (!repeat.empty() && repeat != "none")
				sound->repeat = Utils::String::toInteger(repeat);
		}
		else if (std::strcmp(attribute.name(), "autoreverse") == 0 || std::strcmp(attribute.name(), "autoReverse") == 0)
		{
			const std::string reverse = attribute.as_string();
			sound->autoReverse = reverse == "true" || reverse == "1";
		}
	}

	return sound;
}
