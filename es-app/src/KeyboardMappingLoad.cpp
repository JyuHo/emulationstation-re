// Reading side of the keyboard mapping files: the JSON file is the native format, and P2K is the
// text format of the arcade profiles. Both keep only the mappings that have a trigger and a target,
// so a truncated or unknown line is ignored instead of breaking the whole profile.
#include "KeyboardMapping.h"

#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <rapidjson/document.h>

#include <set>
#include <string>
#include <vector>

KeyMappingFile KeyMappingFile::load(const std::string& fileName)
{
	KeyMappingFile ret;
	ret.path = fileName;

	if (!Utils::FileSystem::exists(fileName))
		return ret;

	std::string json = Utils::FileSystem::readAllText(fileName);

	rapidjson::Document doc;
	doc.Parse(json.c_str());

	if (doc.HasParseError())
	{
		LOG(LogError) << "KeyMappingFile - Error parsing JSON.";
		return ret;
	}

	for (int i = 0; i < 4; i++)
	{
		std::string playerID;
		playerID = "actions_player" + std::to_string(i + 1);
		PlayerMapping pm;

		if (doc.HasMember(playerID.c_str()) && doc[playerID.c_str()].IsArray())
		{
			for (auto& action : doc[playerID.c_str()].GetArray())
			{
				KeyMapping map;

				if (action.HasMember("type"))
					map.type = action["type"].GetString();

				if (action.HasMember("mode"))
					map.mode = action["mode"].GetString();

				if (action.HasMember("description"))
					map.description = action["description"].GetString();

				if (action.HasMember("trigger"))
				{
					if (action["trigger"].IsArray())
					{
						for (auto& target : action["trigger"].GetArray())
						{
							if (checkTriggerExists(target.GetString(), map.type))
								map.triggers.insert(target.GetString());
						}
					}
					else
					{
						if (checkTriggerExists(action["trigger"].GetString(), map.type))
							map.triggers.insert(action["trigger"].GetString());
					}
				}

				if (action.HasMember("target"))
				{
					if (action["target"].IsArray())
					{
						for (auto& target : action["target"].GetArray())
						{
							if (map.type != "key" || checkTargetExists(target.GetString()))
								map.targets.insert(target.GetString());
						}
					}
					else
					{
						if (map.type != "key" || checkTargetExists(action["target"].GetString()))
							map.targets.insert(action["target"].GetString());
					}
				}

				if ((map.targets.size() > 0 || map.type == "mouse") && map.triggers.size() > 0)
					pm.mappings.push_back(map);
			}

			ret.players.push_back(pm);
		}
		else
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
