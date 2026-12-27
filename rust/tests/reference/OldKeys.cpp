// The C++ code that es-utils/src/keyboard.rs replaced: the names of the keys, the reading of the .p2k files and the
// text of the menus.
#include "reference/OldKeys.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <algorithm>

std::vector<OldKeys::KeyName> OldKeys::keyMap =
{
	{ "KEY_ESC" },
	{ "KEY_1" },
	{ "KEY_2" },
	{ "KEY_3" },
	{ "KEY_4" },
	{ "KEY_5" },
	{ "KEY_6" },
	{ "KEY_7" },
	{ "KEY_8" },
	{ "KEY_9" },
	{ "KEY_0" },
	{ "KEY_MINUS", "s02", "-" },
	{ "KEY_EQUAL", "s03", "=" },
	{ "KEY_BACKSPACE" },
	{ "KEY_TAB" },
	{ "KEY_Q" },
	{ "KEY_W" },
	{ "KEY_E" },
	{ "KEY_R" },
	{ "KEY_T" },
	{ "KEY_Y" },
	{ "KEY_U" },
	{ "KEY_I" },
	{ "KEY_O" },
	{ "KEY_P" },
	{ "KEY_LEFTBRACE", "s04", "[" },
	{ "KEY_RIGHTBRACE", "s05", "]" },
	{ "KEY_ENTER" },
	{ "KEY_LEFTCTRL" },
	{ "KEY_A" },
	{ "KEY_S" },
	{ "KEY_D" },
	{ "KEY_F" },
	{ "KEY_G" },
	{ "KEY_H" },
	{ "KEY_J" },
	{ "KEY_K" },
	{ "KEY_L" },
	{ "KEY_SEMICOLON", "s06", ":" },
	{ "KEY_APOSTROPHE", "s07", "\"" },
	{ "KEY_GRAVE", "s01", "~" },
	{ "KEY_LEFTSHIFT" },
	{ "KEY_BACKSLASH", "s08", "\\" },
	{ "KEY_Z" },
	{ "KEY_X" },
	{ "KEY_C" },
	{ "KEY_V" },
	{ "KEY_B" },
	{ "KEY_N" },
	{ "KEY_M" },
	{ "KEY_COMMA", "s09", "," },
	{ "KEY_DOT", "s10", "." },
	{ "KEY_SLASH", "s11", "/" },
	{ "KEY_RIGHTSHIFT" },
	{ "KEY_KPASTERISK" },
	{ "KEY_LEFTALT" },
	{ "KEY_SPACE" },
	{ "KEY_CAPSLOCK" },
	{ "KEY_F1" },
	{ "KEY_F2" },
	{ "KEY_F3" },
	{ "KEY_F4" },
	{ "KEY_F5" },
	{ "KEY_F6" },
	{ "KEY_F7" },
	{ "KEY_F8" },
	{ "KEY_F9" },
	{ "KEY_F10" },
	{ "KEY_NUMLOCK" },
	{ "KEY_SCROLLLOCK" },
	{ "KEY_KP7" },
	{ "KEY_KP8" },
	{ "KEY_KP9" },
	{ "KEY_KPMINUS" },
	{ "KEY_KP4" },
	{ "KEY_KP5" },
	{ "KEY_KP6" },
	{ "KEY_KPPLUS" },
	{ "KEY_KP1" },
	{ "KEY_KP2" },
	{ "KEY_KP3" },
	{ "KEY_KP0" },
	{ "KEY_KPDOT" },
	{ "KEY_F11" },
	{ "KEY_F12" },
	{ "KEY_KPENTER" },
	{ "KEY_RIGHTCTRL" },
	{ "KEY_KPSLASH" },
	{ "KEY_RIGHTALT" },
	{ "KEY_HOME" },
	{ "KEY_UP" },
	{ "KEY_PAGEUP" },
	{ "KEY_LEFT" },
	{ "KEY_RIGHT" },
	{ "KEY_END" },
	{ "KEY_DOWN" },
	{ "KEY_PAGEDOWN" },
	{ "KEY_INSERT" },
	{ "KEY_DELETE" },
	{ "KEY_PAUSE" },
	{ "KEY_PRINT" },
	{ "KEY_MENU" },

	{ "KEY_LEFTMETA" },
	{ "KEY_RIGHTMETA" },

	{ "BTN_LEFT" },
	{ "BTN_RIGHT" },
	{ "BTN_MIDDLE" },
};




std::vector<OldKeys::KeyName> OldKeys::triggerNames =
{
	{ "up" },
	{ "down" },
	{ "left" },
	{ "right" },
	{ "start" },
	{ "select" },
	{ "a" },
	{ "b" },
	{ "x" },
	{ "y" },
	{ "joystick1up", "j1up" },
	{ "joystick1left", "j1left" },
	{ "joystick2up", "j2up" },
	{ "joystick2left", "j2left" },
	{ "pageup", "l1" },
	{ "pagedown", "r1" },
	{ "l2" },
	{ "r2" },
	{ "l3" },
	{ "r3" },
	{ "hotkey" },	
	{ "joystick1down", "j1down" },
	{ "joystick1right", "j1right" },
	{ "joystick2down", "j2down" },
	{ "joystick2right", "j2right" }
};


std::vector<std::string> targetOrders =
{
	"KEY_LEFTCTRL", "KEY_LEFTMETA", "KEY_LEFTSHIFT", "KEY_LEFTALT",
	"KEY_RIGHTCTRL", "KEY_RIGHTMETA", "KEY_RIGHTSHIFT", "KEY_RIGHTALT", 
};

OldKeys::KeyName::KeyName(const std::string& k, const std::string& p2k, const std::string& p2kAlt)
{
	key = k;
	p2kname = p2k;
	p2knameAlt = p2kAlt;

	if (p2kname.empty())
	{
		if (k.find('_') != std::string::npos)
			p2kname = Utils::String::toLower(key.substr(k.find('_') + 1));
		else
			p2kname = Utils::String::toLower(k);		
	}
}

bool OldKeys::checkTriggerExists(const std::string& target, const std::string& type)
{
	if (type == "mouse")
		return (target == "joystick1" || target == "joystick2");

	for (const auto& map : triggerNames)
		if (map.key == target)
			return true;

	return false;
}

bool OldKeys::checkTargetExists(const std::string& target)
{
	for (const auto& map : keyMap)
		if (map.key == target)
			return true;

	return false;
}

std::string OldKeys::getTriggerFromP2k(const std::string& target)
{
	for (const auto& map : triggerNames)
		if (map.p2kname == target || map.p2knameAlt == target)
			return map.key;

	return "";
}

std::string OldKeys::getTargetFromP2k(const std::string& target)
{
	for (const auto& map : keyMap)
		if (map.p2kname == target || map.p2knameAlt == target)
			return map.key;

	return "";
}

std::string OldKeys::toTargetString(const KeyMappingFile::KeyMapping& mapping)
{
	const auto& targets = mapping.targets;
	const auto& type = mapping.type;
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

KeyMappingFile OldKeys::fromP2k(const std::string& fileName)
{
	KeyMappingFile ret;
	ret.path = fileName;

	auto lines = Utils::String::split(Utils::FileSystem::readAllText(fileName), '\n', true);

	for (int i = 0; i < 4; i++)
	{
		KeyMappingFile::PlayerMapping pm;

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
				KeyMappingFile::KeyMapping map;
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
