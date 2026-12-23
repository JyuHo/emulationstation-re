// The code that KeyboardMappingLoad.cpp and KeyboardMappingSave.cpp had before its JSON was read in Rust. Used by the parity tests only.
#include "reference/OldKeyboard.h"

#include <stdexcept>

// An answer that is not as expected could stop the program: here it is counted
#define RAPIDJSON_ASSERT(x) ((x) ? static_cast<void>(0) : throw std::logic_error(#x))

#include "KeyboardMappingInternal.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"

#include <rapidjson/document.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include <algorithm>

KeyMappingFile loadOldKeyboard(const std::string& fileName)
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
		KeyMappingFile::PlayerMapping pm;

		if (doc.HasMember(playerID.c_str()) && doc[playerID.c_str()].IsArray())
		{
			for (auto& action : doc[playerID.c_str()].GetArray())
			{
				KeyMappingFile::KeyMapping map;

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
							if (KeyMappingFile::checkTriggerExists(target.GetString(), map.type))
								map.triggers.insert(target.GetString());
						}
					}
					else
					{
						if (KeyMappingFile::checkTriggerExists(action["trigger"].GetString(), map.type))
							map.triggers.insert(action["trigger"].GetString());
					}
				}

				if (action.HasMember("target"))
				{
					if (action["target"].IsArray())
					{
						for (auto& target : action["target"].GetArray())
						{
							if (map.type != "key" || KeyMappingFile::checkTargetExists(target.GetString()))
								map.targets.insert(target.GetString());
						}
					}
					else
					{
						if (map.type != "key" || KeyMappingFile::checkTargetExists(action["target"].GetString()))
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

std::string oldKeyboardText(const KeyMappingFile& file)
{
	rapidjson::StringBuffer s;
	rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(s);

	writer.StartObject();

	int idx = 1;
	for (auto player : file.players)
	{
		if (player.mappings.size() == 0)
		{
			idx++;
			continue;
		}

		writer.Key(("actions_player" + std::to_string(idx)).c_str());
		writer.StartArray();

		for (int m = 0; m < (int)player.mappings.size(); m++)
		{
			auto mapping = player.mappings[m];

			if (mapping.triggers.size() == 0 || (mapping.targets.size() == 0 && mapping.type != "mouse"))
				continue;

			writer.StartObject();

			writer.Key("trigger");

			if (mapping.triggers.size() == 1)
				writer.String((*mapping.triggers.begin()).c_str());
			else
			{
				writer.StartArray();
				for (const auto& v : mapping.triggers)
					writer.String(v.c_str());

				writer.EndArray();
			}

			if (!mapping.mode.empty())
			{
				writer.Key("mode");
				writer.String(mapping.mode.c_str());
			}

			if (!mapping.type.empty())
			{
				writer.Key("type");
				writer.String(mapping.type.c_str());
			}

			if (mapping.targets.size() > 0)
			{
				writer.Key("target");

				if (mapping.targets.size() == 1)
					writer.String((*mapping.targets.begin()).c_str());
				else
				{
					writer.StartArray();

					for (const auto& modifier : targetOrders)
						if (mapping.targets.find(modifier) != mapping.targets.cend())
							writer.String(modifier.c_str());

					for (const auto& v : mapping.targets)
						if (std::find(targetOrders.cbegin(), targetOrders.cend(), v) == targetOrders.cend())
							writer.String(v.c_str());

					writer.EndArray();
				}
			}

			if (!mapping.description.empty())
			{
				writer.Key("description");
				writer.String(mapping.description.c_str());
			}

			writer.EndObject();
		}

		writer.EndArray();
		idx++;
	}

	writer.EndObject();

	return s.GetString();
}
