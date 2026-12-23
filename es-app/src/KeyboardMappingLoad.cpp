// Reading side of the keyboard mapping files: the JSON file is the native format, and P2K is the
// text format of the arcade profiles. Both keep only the mappings that have a trigger and a target,
// so a truncated or unknown line is ignored instead of breaking the whole profile.
#include "KeyboardMapping.h"

#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
#include "utils/StringUtil.h"

#include <set>
#include <string>
#include <vector>

// A trigger or a target is one text, or an array of them
static std::vector<std::string> texts(const Utils::Json::Value& value)
{
	std::vector<std::string> result;
	for (const Utils::Json::Value& item : value.isArray() ? value.children() : std::vector<Utils::Json::Value>{ value })
		if (item.isText())
			result.push_back(item.text());

	return result;
}

KeyMappingFile KeyMappingFile::load(const std::string& fileName)
{
	KeyMappingFile ret;
	ret.path = fileName;

	if (!Utils::FileSystem::exists(fileName))
		return ret;

	std::string json = Utils::FileSystem::readAllText(fileName);

	Utils::Json::Document doc;
	if (!doc.parse(json))
	{
		LOG(LogError) << "KeyMappingFile - Error parsing JSON.";
		return ret;
	}

	for (int i = 0; i < 4; i++)
	{
		PlayerMapping pm;

		const Utils::Json::Value actions = doc.root()["actions_player" + std::to_string(i + 1)];
		for (const Utils::Json::Value& action : actions.isArray() ? actions.children() : std::vector<Utils::Json::Value>())
		{
			KeyMapping map;
			map.type = action["type"].text();
			map.mode = action["mode"].text();
			map.description = action["description"].text();

			for (const std::string& trigger : texts(action["trigger"]))
				if (checkTriggerExists(trigger, map.type))
					map.triggers.insert(trigger);

			for (const std::string& target : texts(action["target"]))
				if (map.type != "key" || checkTargetExists(target))
					map.targets.insert(target);

			if ((map.targets.size() > 0 || map.type == "mouse") && map.triggers.size() > 0)
				pm.mappings.push_back(map);
		}

		ret.players.push_back(pm);
	}

	return ret;
}

bool KeyMappingFile::isValid()
{
	if (players.size() == 0)
		return false;

	for (const auto& p : players)
		for (const auto& m : p.mappings)
			if (m.targets.size() > 0 && m.triggers.size() > 0)
				return true;

	return false;
}

KeyMappingFile KeyMappingFile::fromP2k(const std::string& fileName)
{
	KeyMappingFile ret;
	ret.path = fileName;

	auto lines = Utils::String::split(Utils::FileSystem::readAllText(fileName), '\n', true);

	for (int i = 0; i < 4; i++)
	{
		PlayerMapping pm;

		auto pidx = std::to_string(i) + ":";

		for (const auto& ll : lines)
		{
			auto line = Utils::String::trim(ll);
			if (!Utils::String::startsWith(line, pidx))
				continue;

			std::string description;

			line = line.substr(2);
			auto comment = line.find(';');
			if (comment != std::string::npos)
			{
				description = line.substr(comment + 1);
				if (Utils::String::startsWith(description, ";"))   // Descriptions need two ;;
					description = Utils::String::trim(description.substr(1));
				else
					description = description = "";

				line = Utils::String::trim(line.substr(0, comment));
			}

			auto values = Utils::String::split(line, '=', true);
			if (values.size() == 2)
			{
				KeyMapping map;
				map.type = "key";
				map.description = description;

				std::string p2k = getTargetFromP2k(Utils::String::trim(Utils::String::toLower(values[1])));
				if (p2k.empty())
					continue;

				map.targets.insert(p2k);

				std::string trigger = getTriggerFromP2k(Utils::String::trim(Utils::String::toLower(values[0])));
				if (trigger.empty())
					continue;

				map.triggers.insert(trigger);

				if (map.targets.size() > 0 && map.triggers.size() > 0)
					pm.mappings.push_back(map);
			}
		}

		if (pm.mappings.size() > 0)
			ret.players.push_back(pm);
	}

	return ret;
}
