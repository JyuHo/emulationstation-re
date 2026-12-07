// Read side of a loaded mapping: a combination compares by its set of triggers, and a target is
// printed as the key name the UI shows, with the mouse buttons prefixed by "MOUSE".
#include "KeyboardMapping.h"
#include "KeyboardMappingInternal.h"

#include "utils/StringUtil.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

bool KeyMappingFile::KeyMapping::triggerEquals(const std::string& names)
{
	std::set<std::string> test;

	for (const auto& s : Utils::String::splitAny(names, " +"))
		if (!Utils::String::trim(s).empty())
			test.insert(Utils::String::trim(s));

	if (test.size() == 0)
		return false;

	if (test.size() != triggers.size())
		return false;

	for (const auto& t : test)
	{
		if (triggers.find(t) == triggers.cend())
			return false;
	}

	return true;
}

std::string KeyMappingFile::KeyMapping::toTargetString()
{
	std::string data;

	for (const auto& modifier : targetOrders)
	{
		if (targets.find(modifier) == targets.cend())
			continue;

		if (!data.empty())
			data += '+';

		auto pos = modifier.find("KEY_LEFT");
		if (pos != std::string::npos)
		{
			data += modifier.substr(pos + 8);
			continue;
		}

		pos = modifier.find("KEY_");
		if (pos != std::string::npos)
			data += modifier.substr(pos + 4);
	}

	for (const auto& target : targets)
	{
		if (std::find(targetOrders.cbegin(), targetOrders.cend(), target) != targetOrders.cend())
			continue;

		if (!data.empty())
			data += '+';

		auto pos = target.find("KEY_");
		if (pos != std::string::npos)
			data += target.substr(pos + 4);
		else
		{
			pos = target.find("BTN_");
			if (pos != std::string::npos)
				data += "MOUSE " + target.substr(pos + 4);
			else
				data += target;
		}
	}

	if (type != "key" && !type.empty())
		data = "(" + type + ") " + data;

	return data;
}

KeyMappingFile::KeyMapping KeyMappingFile::getKeyMapping(int player, const std::string& trigger)
{
	KeyMappingFile::KeyMapping empty;
	if (trigger.empty())
		return empty;

	if (player >= (int)players.size())
		return empty;

	PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
		if (it->triggerEquals(trigger))
			return (*it);

	return empty;
}

std::vector<KeyMappingFile::KeyMapping> KeyMappingFile::getPlayerMappings(int player)
{
	if (player >= (int)players.size())
		return std::vector<KeyMappingFile::KeyMapping>();

	PlayerMapping& pm = players[player];
	return pm.mappings;
}

std::string KeyMappingFile::getMappingDescription(int player, const std::string& trigger)
{
	if (trigger.empty())
		return "";

	if (player >= (int)players.size())
		return "";

	PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
		if (it->triggerEquals(trigger))
			return it->description;

	return "";
}
