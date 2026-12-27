// Compares the page that gives keys to the buttons of a pad, and the one of a keyboard seen as pads, with the C++ code
// they replaced (reference/OldKeyEditor.cpp). Built with -DES_TESTS=ON, run with ctest.

#include "KeyboardMappingViews.h"
#include "es_rust_keyboard_pads.h"
#include "reference/OldKeyEditor.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <random>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261227);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(bool same, const char* what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what);
	}

	const char* pick(const std::vector<const char*>& names)
	{
		return names[below(names.size())];
	}

	// A combination with the hotkey is one of the page: the others were shown without it
	std::set<std::string> randomButtons()
	{
		if (below(3) == 0)
			return { "hotkey", pick({ "start", "a", "b", "x", "y" }) };
		std::set<std::string> buttons;
		for (size_t count = 1 + below(2); count > 0; --count)
			buttons.insert(pick({ "up", "a", "b", "select", "start", "joystick1up", "joystick1left", "joystick2down", "l2", "r3" }));
		return buttons;
	}

	KeyMappingFile::PlayerMapping randomPlayer()
	{
		KeyMappingFile::PlayerMapping player;
		for (size_t count = below(8); count > 0; --count)
			player.mappings.push_back({ randomButtons(), below(5) == 0 ? "exec" : "key", below(4) == 0 ? "any" : "", { pick({ "KEY_A", "KEY_B" }), pick({ "KEY_A", "KEY_C" }) }, pick({ "", "Jump" }) });
		if (below(3) == 0)
			player.mappings.push_back({ { pick({ "joystick1", "joystick2" }) }, "mouse", "", {}, "" });
		return player;
	}

	std::vector<std::string> textsOf(const KeyMappingFile::PlayerMapping& player)
	{
		std::vector<std::string> lines;
		for (const auto& mapping : player.mappings)
		{
			std::string line = mapping.type + "|" + mapping.mode + "|" + mapping.description;
			for (const auto& name : mapping.triggers)
				line += "|" + name;
			for (const auto& name : mapping.targets)
				line += "|=" + name;
			lines.push_back(line);
		}
		std::sort(lines.begin(), lines.end());   // the mouse may be at another place
		return lines;
	}

	std::vector<OldKeyEditor::Row> newRows(const KeyMappingFile::PlayerMapping& player, bool isEditable)
	{
		KeyMappingViews mappings;
		mappings.add(0, player);
		std::vector<OldKeyEditor::Row> rows;
		es_key_rows(mappings.get(), isEditable, &rows, [](void* out, const EsKeyRow* row)
		    {
			OldKeyEditor::Row found{ text(row->name), "", {}, static_cast<int>(row->mapping) };
			for (size_t i = 0; i < row->count; i++)
			{
				const EsKeyButton& button = row->buttons[i];
				const bool isMoving = button.label.length == 0;
				found.label += (i == 0 ? "" : " + ") + (isMoving ? "?" + text(button.name) : text(button.label));
				found.pictures.push_back(isMoving ? "?" + text(button.name) : text(button.picture));
			}
			static_cast<std::vector<OldKeyEditor::Row>*>(out)->push_back(found); });
		return rows;
	}

	// The old code left a combination without its stick, or another key at the same place
	bool hasStickInCombination(const KeyMappingFile::PlayerMapping& player)
	{
		return std::any_of(player.mappings.cbegin(), player.mappings.cend(), [](const auto& mapping)
		    { return mapping.triggers.size() > 1 && std::any_of(mapping.triggers.cbegin(), mapping.triggers.cend(), [](const std::string& name)
			  { return name.starts_with("joystick"); }); });
	}

	void compareEditor()
	{
		KeyMappingFile file;
		file.players.push_back(randomPlayer());
		OldKeyEditor old{ file.players };
		check(newRows(file.players[0], true) == old.rows(true), "rows to change");
		check(newRows(file.players[0], false) == old.rows(false), "rows to see");
		check(file.getMouseMapping(0) == old.getMouseMapping(0), "mouse");

		for (int i = 0; i < 6; i++)
		{
			const size_t player = below(3);
			const auto rows = old.players.empty() ? std::vector<OldKeyEditor::Row>() : old.rows(true);
			const std::string name = rows[below(rows.size())].name;
			const std::string stick = pick({ "", "joystick1", "joystick2" });
			switch (below(4))
			{
				case 0:
				{
					const std::set<std::string> keys = { pick({ "KEY_A", "KEY_B" }), pick({ "KEY_A", "KEY_D" }) };
					check(file.setKeys(player, name, keys) == old.updateMapping(player, name, keys), "keys");
					break;
				}
				case 1:
					check(file.setKeys(player, name, {}) == old.removeMapping(player, name), "no key");
					break;
				case 2:
				{
					const std::string description = pick({ "", "Jump", "Run" });
					// The old code went on with the next one that has the same buttons
					if (file.setDescription(player, name, description))
						check(old.updateMappingDescription(player, name, description), "description");
					break;
				}
				default:
					if (file.getMouseMapping(player) != stick && !hasStickInCombination(file.getPlayer(player)))
						check(file.setMouseMapping(player, stick) == old.setMouseMapping(player, stick), "stick");
			}
			file.players.resize(3);
			old.players.resize(3);
			for (size_t at = 0; at < 3; at++)
				check(textsOf(file.players[at]) == textsOf(old.players[at]), "after a change");
		}
	}

	const std::vector<const char*> VALUES = { "btn:south", "btn:east", "btn:start", "abs:hat0y:-1", "btn:odd" };

	void comparePads()
	{
		std::vector<KeyboardtopadDevice> devices(5);
		std::string xml = "<keyboardtopad>";
		for (size_t i = 0; i < 5; i++)
		{
			devices[i] = { "Pad " + std::to_string(i), i == 4 ? "hotkeys" : "joystick", {} };
			xml += "<device name=\"" + devices[i].name + "\" type=\"" + devices[i].type + "\">";
			if (below(2) == 0)
			{
				devices[i].keys.push_back({ "KEY_" + std::to_string(i), VALUES[below(5)] });
				xml += "<key name=\"" + devices[i].keys[0].name + "\" value=\"" + devices[i].keys[0].value + "\"/>";
			}
			xml += "</device>";
		}
		const std::unique_ptr<EsPads, void (*)(EsPads*)> pads(es_pads_new(view(xml + "</keyboardtopad>")), es_pads_close);

		for (int i = 0; i < 12; i++)
		{
			const size_t tab = below(5);
			const std::string value = VALUES[below(5)];
			const std::string key = below(5) == 0 ? "" : "KEY_" + std::to_string(below(8));
			KeyboardtopadDevice* device = &devices[tab];

			const auto before = std::find_if(device->keys.cbegin(), device->keys.cend(), [&value](const KeyboardtopadKey& one)
			    { return one.value == value; });
			const bool isSame = before != device->keys.cend() && before->name == key;
			if (!isSame)
				KeyboardtopadKeys::remove(device, value);   // it stayed with the new one

			bool isMoved = false;
			const bool isTaken = !key.empty() && KeyboardtopadKeys::removeFromOtherDevices(devices, device, key, value, isMoved);
			if (!key.empty())
				KeyboardtopadKeys::assign(device, key, value);

			const EsPadsAssigned assigned = es_pads_assign(pads.get(), tab, view(value), view(key));
			check(assigned.isTaken == isTaken && assigned.isMoved == isMoved, "assigned");
			for (size_t at = 0; at < 5; at++)
				for (const char* one : VALUES)
				{
					std::string expected;
					for (const auto& found : devices[at].keys)
						if (found.value == one)
							expected = found.name;
					check(text(es_pads_key(pads.get(), at, view(std::string(one)))) == expected, "key");
				}
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 20000; i++)
	{
		compareEditor();
		comparePads();
	}
	printf(failures == 0 ? "OK\n" : "%d FAILURES\n", failures);
	return failures == 0 ? 0 : 1;
}
