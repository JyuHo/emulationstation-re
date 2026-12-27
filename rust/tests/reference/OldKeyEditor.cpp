#include "OldKeyEditor.h"

#include "utils/StringUtil.h"

static bool triggerEquals(const std::set<std::string>& triggers, const std::string& names)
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

static std::string joinStrings(const std::set<std::string>& items)
{
	std::string data;

	for (const auto& line : items)
	{
		if (!data.empty())
			data += ", ";

		data += "\"" + line + "\"";
	}

	return data;
}

// An empty target set removes the mapping; an unchanged target set reports no change, so the
// settings page can skip saving the file.
bool OldKeyEditor::updateMapping(int player, const std::string& trigger, const std::set<std::string>& targets)
{
	if (trigger.empty())
		return false;

	while (player >= (int)players.size())
		players.push_back(KeyMappingFile::PlayerMapping());

	KeyMappingFile::PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
	{
		if (triggerEquals(it->triggers, trigger))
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

	KeyMappingFile::KeyMapping km;
	km.triggers = std::move(triggers);
	km.type = "key";
	km.targets = targets;
	pm.mappings.push_back(km);
	return true;
}

std::string OldKeyEditor::getMouseMapping(int player)
{
	if (player >= (int)players.size())
		return "";

	KeyMappingFile::PlayerMapping& pm = players[player];
	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
		if (it->type == "mouse" && it->triggers.size() > 0)
			return *(it->triggers.begin());

	return "";
}

void OldKeyEditor::clearAnalogJoysticksMappings(int player, const std::string& trigger)
{
	if (player >= (int)players.size())
		return;

	KeyMappingFile::PlayerMapping& pm = players[player];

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

bool OldKeyEditor::setMouseMapping(int player, const std::string& trigger)
{
	while (player >= (int)players.size())
		players.push_back(KeyMappingFile::PlayerMapping());

	KeyMappingFile::PlayerMapping& pm = players[player];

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

	KeyMappingFile::KeyMapping km;
	km.triggers.insert(trigger);
	km.type = "mouse";
	pm.mappings.push_back(km);

	clearAnalogJoysticksMappings(player, trigger);

	return true;
}

bool OldKeyEditor::removeMapping(int player, const std::string& trigger)
{
	if (trigger.empty())
		return false;

	if (player >= (int)players.size())
		return false;

	KeyMappingFile::PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
	{
		if (triggerEquals(it->triggers, trigger))
		{
			pm.mappings.erase(it);
			return true;
		}
	}

	return false;
}

bool OldKeyEditor::updateMappingDescription(int player, const std::string& trigger, const std::string& description)
{
	if (trigger.empty())
		return false;

	if (player >= (int)players.size())
		return false;

	KeyMappingFile::PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
	{
		if (triggerEquals(it->triggers, trigger))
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

struct MappingInfo
{
	std::string name;
	std::string dispName;
	std::string icon;
	std::string combination = {};
};

static const std::vector<MappingInfo>& mappingNames()
{
	static const std::vector<MappingInfo> mMappingNames = {
		{ "up", "D-PAD UP", ":/help/dpad_up.svg" },
		{ "down", "D-PAD DOWN", ":/help/dpad_down.svg" },
		{ "left", "D-PAD LEFT", ":/help/dpad_left.svg" },
		{ "right", "D-PAD RIGHT", ":/help/dpad_right.svg" },
		{ "start", "START", ":/help/button_start.svg" },
		{ "select", "SELECT", ":/help/button_select.svg" },

		{ "a", std::string("?a"), "?a" },
		{ "b", std::string("?b"), "?b" },

		{ "x", "NORTH", ":/help/buttons_north.svg" },
		{ "y", "WEST", ":/help/buttons_west.svg" },

		{ "joystick1up", "LEFT ANALOG UP", ":/help/analog_up.svg" },
		{ "joystick1down", "LEFT ANALOG DOWN", ":/help/analog_down.svg" },
		{ "joystick1left", "LEFT ANALOG LEFT", ":/help/analog_left.svg" },
		{ "joystick1right", "LEFT ANALOG RIGHT", ":/help/analog_right.svg" },

		{ "joystick2up", "RIGHT ANALOG UP", ":/help/analog_up.svg" },
		{ "joystick2down", "RIGHT ANALOG DOWN", ":/help/analog_down.svg" },
		{ "joystick2left", "RIGHT ANALOG LEFT", ":/help/analog_left.svg" },
		{ "joystick2right", "RIGHT ANALOG RIGHT", ":/help/analog_right.svg" },
		{ "pageup", "LEFT SHOULDER", ":/help/button_l.svg" },
		{ "pagedown", "RIGHT SHOULDER", ":/help/button_r.svg" },
		{ "l2", "LEFT TRIGGER", ":/help/button_lt.svg" },
		{ "r2", "RIGHT TRIGGER", ":/help/button_rt.svg" },
		{ "l3", "LEFT STICK PRESS", ":/help/analog_thumb.svg" },
		{ "r3", "RIGHT STICK PRESS", ":/help/analog_thumb.svg" },

		// Hotkey combinations are edited as their own actions; the bare hotkey
		// is not listed because it cannot be mapped on its own.
		{ "hotkey + start", "HOTKEY + START", ":/help/button_hotkey.svg", ":/help/button_start.svg" },

		{ "hotkey + a", "HOTKEY + " + std::string("?a"), ":/help/button_hotkey.svg", "?a" },
		{ "hotkey + b", "HOTKEY + " + std::string("?b"), ":/help/button_hotkey.svg", "?b" },
		{ "hotkey + x", "HOTKEY + NORTH", ":/help/button_hotkey.svg", ":/help/buttons_north.svg" },
		{ "hotkey + y", "HOTKEY + WEST", ":/help/button_hotkey.svg", ":/help/buttons_west.svg" }
	};
	return mMappingNames;
}

static MappingInfo buildMappingInfo(const KeyMappingFile::KeyMapping& mapping)
{
	// Resolve each trigger to its declared action so the row can show the same
	// icons and labels as a regular mapping.
	MappingInfo info;

	for (const auto& trigger : mapping.triggers)
	{
		for (const auto& mappingName : mappingNames())
		{
			if (mappingName.name != trigger)
				continue;

			if (info.icon.empty())
				info.icon = mappingName.icon;
			else
				info.combination = mappingName.icon;

			if (info.dispName.empty())
				info.dispName = mappingName.dispName;
			else
				info.dispName = info.dispName + " + " + mappingName.dispName;

			if (info.name.empty())
				info.name = mappingName.name;
			else
				info.name = info.name + " + " + mappingName.name;

			break;
		}
	}

	return info;
}

static OldKeyEditor::Row rowOf(const MappingInfo& info, int mapping)
{
	OldKeyEditor::Row row{ info.name, info.dispName, { info.icon }, mapping };
	if (!info.combination.empty())
		row.pictures.push_back(info.combination);
	return row;
}

std::vector<OldKeyEditor::Row> OldKeyEditor::rows(bool isEditable)
{
	const std::string mouse = getMouseMapping(0);
	const auto& mappings = players[0].mappings;
	std::vector<Row> rows;
	for (const auto& info : mappingNames())
	{
		if (!mouse.empty() && info.name.starts_with(mouse))
			continue;

		int place = -1;
		for (int i = static_cast<int>(mappings.size()) - 1; i >= 0; i--)
			if (triggerEquals(mappings[i].triggers, info.name))
				place = i;
		if (isEditable || (place >= 0 && !mappings[place].targets.empty()))
			rows.push_back(rowOf(info, place));
	}

	for (int i = 0; i < static_cast<int>(mappings.size()); i++)
	{
		bool known = mappings[i].triggers.size() < 2;
		for (const auto& info : mappingNames())
			known |= triggerEquals(mappings[i].triggers, info.name);

		const MappingInfo info = buildMappingInfo(mappings[i]);
		if (!known && !info.dispName.empty())
			rows.push_back(rowOf(info, i));
	}
	return rows;
}

namespace KeyboardtopadKeys
{
	// A key name may only be assigned once across all devices. Changing the
	// value of an existing key on the target device also needs a page reload,
	// because the previous binding is erased by the new one.
	bool removeFromOtherDevices(std::vector<KeyboardtopadDevice>& devices, KeyboardtopadDevice* target,
	    const std::string& key, const std::string& value, bool& needReload)
	{
		bool removed = false;

		for (KeyboardtopadDevice& device : devices)
		{
			std::vector<int> toErase;
			const bool sameDevice = &device == target;

			for (unsigned int i = 0; i < device.keys.size(); ++i)
			{
				KeyboardtopadKey& deviceKey = device.keys[i];
				if (deviceKey.name != key && !(sameDevice && deviceKey.value == value))
					continue;

				if (sameDevice)
				{
					if (deviceKey.value != value)
						needReload = true;
				}
				else
					toErase.push_back(static_cast<int>(i));
			}

			for (auto it = toErase.rbegin(); it != toErase.rend(); ++it)
			{
				device.keys.erase(device.keys.begin() + *it);
				removed = true;
			}
		}

		return removed;
	}

	void remove(KeyboardtopadDevice* device, const std::string& value)
	{
		for (unsigned int i = 0; i < device->keys.size(); ++i)
		{
			if (device->keys[i].value == value)
			{
				device->keys.erase(device->keys.begin() + i);
				return;
			}
		}
	}

	void assign(KeyboardtopadDevice* device, const std::string& key, const std::string& value)
	{
		for (KeyboardtopadKey& deviceKey : device->keys)
		{
			if (deviceKey.name == key)
			{
				deviceKey.value = value;
				return;
			}
		}

		KeyboardtopadKey created;
		created.name = key;
		created.value = value;
		device->keys.push_back(created);
	}
}   // namespace KeyboardtopadKeys
