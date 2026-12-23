// Writing side of the keyboard mapping files: one array per player, a single string when a mapping
// has one trigger or target and an array otherwise, and the modifiers written before the key.
#include "KeyboardMapping.h"
#include "KeyboardMappingInternal.h"

#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

void KeyMappingFile::deleteFile()
{
	if (!path.empty() && Utils::FileSystem::exists(path))
		Utils::FileSystem::removeFile(path);
}

// One text, or an array when there are several of them. Nothing when there is none.
static void writeTexts(const Utils::Json::Value& action, const char* name, const std::vector<std::string>& texts)
{
	if (texts.size() == 1)
		action.getOrAdd(name).setText(texts.front());
	else
		for (const auto& text : texts)
			action.getOrAdd(name).append().setText(text);
}

static std::vector<std::string> orderedTargets(const std::set<std::string>& targets)
{
	std::vector<std::string> result;
	for (const auto& modifier : targetOrders)
		if (targets.find(modifier) != targets.cend())
			result.push_back(modifier);

	for (const auto& target : targets)
		if (std::find(targetOrders.cbegin(), targetOrders.cend(), target) == targetOrders.cend())
			result.push_back(target);

	return result;
}

void KeyMappingFile::save(const std::string& fileName)
{
	Utils::Json::Document doc;

	int idx = 0;
	for (const auto& player : players)
	{
		idx++;
		if (player.mappings.size() == 0)
			continue;

		const Utils::Json::Value actions = doc.root().getOrAdd("actions_player" + std::to_string(idx));
		actions.setArray();

		for (const auto& mapping : player.mappings)
		{
			if (mapping.triggers.size() == 0 || (mapping.targets.size() == 0 && mapping.type != "mouse"))
				continue;

			const Utils::Json::Value action = actions.append();
			writeTexts(action, "trigger", { mapping.triggers.cbegin(), mapping.triggers.cend() });

			if (!mapping.mode.empty())
				action.getOrAdd("mode").setText(mapping.mode);

			if (!mapping.type.empty())
				action.getOrAdd("type").setText(mapping.type);

			writeTexts(action, "target", orderedTargets(mapping.targets));

			if (!mapping.description.empty())
				action.getOrAdd("description").setText(mapping.description);
		}
	}

	std::string data = doc.toString(4);

	if (!Utils::FileSystem::isDirectory(Utils::FileSystem::getParent(path)))
		Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(path));

	if (fileName.empty())
	{
		if (!path.empty())
			Utils::FileSystem::writeAllText(path, data);
	}
	else
		Utils::FileSystem::writeAllText(fileName, data);
}
