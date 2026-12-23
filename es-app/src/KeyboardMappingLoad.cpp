// Reading side of the keyboard mapping files: the JSON file is the native format, and P2K is the
// text format of the arcade profiles. Both keep only the mappings that have a trigger and a target,
// so a truncated or unknown line is ignored instead of breaking the whole profile.
#include "KeyboardMapping.h"

#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonMember.h"
#include "utils/StringUtil.h"

#include <rapidjson/document.h>

#include <set>
#include <string>
#include <vector>

namespace
{
	// A trigger or a target is a text, or a list of them
	std::vector<std::string> texts(const rapidjson::Value& value)
	{
		std::vector<std::string> result;
		if (value.IsString())
			result.push_back(value.GetString());

		for (auto& item : Utils::Json::array(value).GetArray())
			if (item.IsString())
				result.push_back(item.GetString());

		return result;
	}
}   // namespace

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

		for (auto& action : Utils::Json::array(Utils::Json::member(doc, playerID.c_str())).GetArray())
		{
			KeyMapping map;

			if (Utils::Json::member(action, "type").IsString())
				map.type = action["type"].GetString();

			if (Utils::Json::member(action, "mode").IsString())
				map.mode = action["mode"].GetString();

			if (Utils::Json::member(action, "description").IsString())
				map.description = action["description"].GetString();

			for (const std::string& trigger : texts(Utils::Json::member(action, "trigger")))
				if (checkTriggerExists(trigger, map.type))
					map.triggers.insert(trigger);

			for (const std::string& target : texts(Utils::Json::member(action, "target")))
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
