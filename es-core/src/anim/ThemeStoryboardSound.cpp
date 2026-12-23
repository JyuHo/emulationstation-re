#include "anim/ThemeStoryboardParser.h"

#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

// A <sound> child is a one-shot or repeating animation whose value is the
// resolved sound path. Missing files are ignored, like ThemeData does.
ThemeAnimation* createStoryboardSound(const Utils::Xml::Node& node, const ThemeVariables& variables,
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
