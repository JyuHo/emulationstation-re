// Edit of a loaded mapping: a trigger combination is either added, replaced or removed, and the
// mouse mapping of a player is exclusive with the analog joysticks, so setting one clears the
// joystick directions that would fight with it.
#include "KeyboardMapping.h"
#include "KeyboardMappingInternal.h"

#include "utils/StringUtil.h"

#include <set>
#include <string>
#include <vector>

std::string KeyMappingFile::joinStrings(const std::set<std::string>& items)
{
	std::string data;

	for (const auto& line : items)
	{
		if (!data.empty())
			data += ", ";

		data += "\"" + line + "\"";
	}

	return data;
};

// An empty target set removes the mapping; an unchanged target set reports no change, so the
// settings page can skip saving the file.
bool KeyMappingFile::updateMapping(int player, const std::string& trigger, const std::set<std::string>& targets)
{
	if (trigger.empty())
		return false;

	while (player >= (int)players.size())
		players.push_back(PlayerMapping());

	PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
	{
		if (it->triggerEquals(trigger))
		{
			if (targets.empty())
			{
				pm.mappings.erase(it);
				return true;
			}

			if (joinStrings(it->targets) != joinStrings(targets))
			{
				it->targets = targets;
				return true;
			}

			return false;
		}
	}

	if (targets.size() == 0)
		return false;

	std::set<std::string> triggers;

	for (const auto& s : Utils::String::splitAny(trigger, " +"))
		if (!Utils::String::trim(s).empty())
			triggers.insert(Utils::String::trim(s));

	if (triggers.size() == 0)
		return false;

	KeyMapping km;
	km.triggers = std::move(triggers);
	km.type = "key";
	km.targets = targets;
	pm.mappings.push_back(km);
	return true;
}

std::string KeyMappingFile::getMouseMapping(int player)
{
	if (player >= (int)players.size())
		return "";

	PlayerMapping& pm = players[player];
	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
		if (it->type == "mouse" && it->triggers.size() > 0)
			return *(it->triggers.begin());

	return "";
}

void KeyMappingFile::clearAnalogJoysticksMappings(int player, const std::string& trigger)
{
	if (player >= (int)players.size())
		return;

	PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end();)
	{
		if (it->type == "key")
		{
			if (trigger == "joystick2")
			{
				it->triggers.erase("joystick2up");
				it->triggers.erase("joystick2left");
				it->triggers.erase("joystick2down");
				it->triggers.erase("joystick2right");
			}
			else
			{
				it->triggers.erase("joystick1up");
				it->triggers.erase("joystick1left");
				it->triggers.erase("joystick1down");
				it->triggers.erase("joystick1right");
			}

			if (it->triggers.size() == 0)
			{
				it = pm.mappings.erase(it);
				continue;
			}
		}

		it++;
	}
}

bool KeyMappingFile::setMouseMapping(int player, const std::string& trigger)
{
	while (player >= (int)players.size())
		players.push_back(PlayerMapping());

	PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
	{
		if (it->type == "mouse")
		{
			if (trigger.empty())
			{
				pm.mappings.erase(it);
				return true;
			}

			it->triggers.clear();
			it->triggers.insert(trigger);
			it->targets.clear();

			clearAnalogJoysticksMappings(player, trigger);

			return true;
		}
	}

	if (trigger.empty())
		return false;

	KeyMapping km;
	km.triggers.insert(trigger);
	km.type = "mouse";
	pm.mappings.push_back(km);

	clearAnalogJoysticksMappings(player, trigger);

	return true;
}

bool KeyMappingFile::removeMapping(int player, const std::string& trigger)
{
	if (trigger.empty())
		return false;

	if (player >= (int)players.size())
		return false;

	PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
	{
		if (it->triggerEquals(trigger))
		{
			pm.mappings.erase(it);
			return true;
		}
	}

	return false;
}

bool KeyMappingFile::updateMappingDescription(int player, const std::string& trigger, const std::string& description)
{
	if (trigger.empty())
		return false;

	if (player >= (int)players.size())
		return false;

	PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
	{
		if (it->triggerEquals(trigger))
		{
			if (it->description != description)
			{
				it->description = description;
				return true;
			}
		}
	}

	return false;
}