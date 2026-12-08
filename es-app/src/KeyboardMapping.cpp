// Key names of the keyboard mapping files: the Linux evdev key codes of a target, the trigger names
// of an action, and their translations to and from the P2K names of the arcade profiles. The tables
// are also what the mapping editor offers, so their order is the order of the menus.
#include "KeyboardMapping.h"
#include "KeyboardMappingInternal.h"

#include "utils/StringUtil.h"

#include <string>
#include <vector>

std::vector<KeyMappingFile::KeyName> KeyMappingFile::keyMap =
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




std::vector<KeyMappingFile::KeyName> KeyMappingFile::triggerNames =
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

KeyMappingFile::KeyName::KeyName(const std::string& k, const std::string& p2k, const std::string& p2kAlt)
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

bool KeyMappingFile::checkTriggerExists(const std::string& target, const std::string& type)
{
	if (type == "mouse")
		return (target == "joystick1" || target == "joystick2");

	for (const auto& map : triggerNames)
		if (map.key == target)
			return true;

	return false;
}

bool KeyMappingFile::checkTargetExists(const std::string& target)
{
	for (const auto& map : keyMap)
		if (map.key == target)
			return true;

	return false;
}

std::string KeyMappingFile::getTriggerFromP2k(const std::string& target)
{
	for (const auto& map : triggerNames)
		if (map.p2kname == target || map.p2knameAlt == target)
			return map.key;

	return "";
}

std::string KeyMappingFile::getTargetFromP2k(const std::string& target)
{
	for (const auto& map : keyMap)
		if (map.p2kname == target || map.p2knameAlt == target)
			return map.key;

	return "";
}
