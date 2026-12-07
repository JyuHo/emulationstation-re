// Writing side of the keyboard mapping files: one array per player, a single string when a mapping
// has one trigger or target and an array otherwise, and the modifiers written before the key.
#include "KeyboardMapping.h"
#include "KeyboardMappingInternal.h"

#include "utils/FileSystemUtil.h"

#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

void KeyMappingFile::deleteFile()
{
	if (!path.empty() && Utils::FileSystem::exists(path))
		Utils::FileSystem::removeFile(path);
}

void KeyMappingFile::save(const std::string& fileName)
{
	rapidjson::StringBuffer s;
	rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(s);

	writer.StartObject();

	int idx = 1;
	for (auto player : players)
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

	std::string data = s.GetString();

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
