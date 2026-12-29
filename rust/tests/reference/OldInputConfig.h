#pragma once

// What GuiInputConfig did before its rules were written in Rust, for the parity test.

#include "utils/StringUtil.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace OldInputConfig
{
	constexpr int HOLD_TO_SKIP_MS = 1000;
	constexpr int DEVICE_KEYBOARD = -1;
	constexpr int DEVICE_CEC = -2;
	constexpr int TYPE_AXIS = 0;
	constexpr int TYPE_BUTTON = 1;
	constexpr int TYPE_HAT = 2;
	constexpr int TYPE_KEY = 3;
	constexpr int TYPE_CEC_BUTTON = 4;
	constexpr int TYPE_COUNT = 5;

	struct Input
	{
		int device = DEVICE_KEYBOARD;
		int type = TYPE_COUNT;
		int id = -1;
		int value = -999;
		bool configured = false;

		Input() = default;
		Input(int device_, int type_, int id_, int value_, bool configured_)
		    : device(device_), type(type_), id(id_), value(value_), configured(configured_)
		{
		}

		bool operator==(const Input&) const = default;

		std::string getHatDir(int val) const
		{
			if (val & 0x01)
				return "up";
			if (val & 0x04)
				return "down";
			if (val & 0x08)
				return "left";
			if (val & 0x02)
				return "right";
			return "neutral?";
		}

		// The SDL and CEC names stay in C++; the logic only needs the same text on both sides.
		std::string string() const
		{
			switch (type)
			{
			case TYPE_BUTTON:
				return "Button " + std::to_string(id);
			case TYPE_AXIS:
				return "Axis " + std::to_string(id) + (value > 0 ? "+" : "-");
			case TYPE_HAT:
				return "Hat " + std::to_string(id) + " " + getHatDir(value);
			case TYPE_KEY:
				return "Key " + std::to_string(id);
			case TYPE_CEC_BUTTON:
				return "CEC-Button " + std::to_string(id);
			default:
				return "Input to string error";
			}
		}
	};

	inline std::string toLower(std::string text)
	{
		for (char& letter : text)
			letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
		return text;
	}

	inline bool isSameInput(const Input& mapped, const Input& used)
	{
		if (!mapped.configured || mapped.type != used.type || mapped.id != used.id)
			return false;
		if (mapped.type == TYPE_HAT)
			return used.value == 0 || (used.value & mapped.value) != 0;
		if (mapped.type == TYPE_AXIS)
			return used.value == 0 || mapped.value == used.value;
		return true;
	}

	struct Config
	{
		std::map<std::string, Input> names;

		void clear()
		{
			names.clear();
		}

		void mapInput(const std::string& name, Input input)
		{
			names[toLower(name)] = input;
		}

		void unmapInput(const std::string& name)
		{
			names.erase(toLower(name));
		}

		bool getInputByName(const std::string& name, Input* result) const
		{
			auto found = names.find(toLower(name));
			if (found == names.end())
				return false;
			*result = found->second;
			return true;
		}

		bool isMappedTo(const std::string& name, Input input) const
		{
			Input mapped;
			if (!getInputByName(name, &mapped))
				return false;
			return isSameInput(mapped, input);
		}

		std::vector<std::string> getMappedTo(Input input) const
		{
			std::vector<std::string> found;
			for (const auto& [name, mapped] : names)
				if (mapped.device == input.device && isSameInput(mapped, input))
					found.push_back(name);
			return found;
		}
	};

	struct Device
	{
		int id = 0;
		int buttons = 0;
		int axes = 0;
		int hats = 0;
	};

	struct Row
	{
		std::string name;
		bool skippable = false;
		std::string display;
		std::string icon;
		bool operator==(const Row&) const = default;
	};

	inline std::vector<Row> makeRows(Device device, bool inverted)
	{
		std::vector<Row> list = {
			{ "b", false, "SOUTH", ":/help/buttons_south.svg" },
			{ "a", false, "EAST", ":/help/buttons_east.svg" },
			{ "x", true, "NORTH", ":/help/buttons_north.svg" },
			{ "y", true, "WEST", ":/help/buttons_west.svg" },
			{ "start", true, "START", ":/help/button_start.svg" },
			{ "select", true, "SELECT", ":/help/button_select.svg" },
			{ "up", false, "D-PAD UP", ":/help/dpad_up.svg" },
			{ "down", false, "D-PAD DOWN", ":/help/dpad_down.svg" },
			{ "left", false, "D-PAD LEFT", ":/help/dpad_left.svg" },
			{ "right", false, "D-PAD RIGHT", ":/help/dpad_right.svg" },
			{ "pageup", true, "LEFT SHOULDER", ":/help/button_l.svg" },
			{ "pagedown", true, "RIGHT SHOULDER", ":/help/button_r.svg" },
			{ "joystick1up", true, "LEFT ANALOG UP", ":/help/analog_up.svg" },
			{ "joystick1left", true, "LEFT ANALOG LEFT", ":/help/analog_left.svg" },
			{ "joystick2up", true, "RIGHT ANALOG UP", ":/help/analog_up.svg" },
			{ "joystick2left", true, "RIGHT ANALOG LEFT", ":/help/analog_left.svg" },
			{ "l2", true, "LEFT TRIGGER", ":/help/button_lt.svg" },
			{ "r2", true, "RIGHT TRIGGER", ":/help/button_rt.svg" },
			{ "l3", true, "LEFT STICK PRESS", ":/help/analog_thumb.svg" },
			{ "r3", true, "RIGHT STICK PRESS", ":/help/analog_thumb.svg" },
			{ "hotkey", false, "HOTKEY", ":/help/button_hotkey.svg" },
		};

		if (inverted)
		{
			list[0].name = "a";
			list[1].name = "b";
		}

		if (device.id >= 0)
		{
			list[1].skippable = (device.buttons <= 1) || (device.buttons == 5 && device.axes == 0 && device.hats == 0);
			list[6].skippable = list[7].skippable = list[8].skippable = list[9].skippable = device.hats == 0;
		}
		return list;
	}

	struct DeviceTitle
	{
		int kind = 0;   // 0 keyboard, 1 CEC, 2 gamepad
		int number = 0;
		bool operator==(const DeviceTitle&) const = default;
	};

	inline DeviceTitle deviceTitle(int deviceId)
	{
		if (deviceId == DEVICE_KEYBOARD)
			return { 0, 0 };
		if (deviceId == DEVICE_CEC)
			return { 1, 0 };
		return { 2, deviceId + 1 };
	}

	struct Outcome
	{
		bool handled = false;
		bool stopScrolling = false;
		bool moveGridCursor = false;
		bool hasAssigned = false;
		int assignedRow = 0;
		Input assignedInput;
	};

	struct Status
	{
		bool configuringRow = false;
		bool configuringAll = false;
		bool holdingInput = false;
		Input heldInput;
		int heldTime = 0;
		int heldInputId = 0;
		int allInputsCount = 0;
	};

	struct Dialog
	{
		Config* config;
		std::vector<Row> rows;
		std::string okButton;
		bool configuringRow = false;
		bool configuringAll = false;
		bool holdingInput = false;
		Input heldInput;
		std::vector<Input> allInputs;
		int heldTime = 0;
		int heldInputId = 0;
		int cursor = 0;
		std::vector<std::string> texts;
		std::vector<unsigned int> colors;

		Dialog(Device device, bool inverted, const std::string& okButton_, bool reconfigureAll, Config* config_)
		    : config(config_), rows(makeRows(device, inverted)), okButton(okButton_), configuringRow(reconfigureAll), configuringAll(reconfigureAll)
		{
			if (reconfigureAll)
				config->clear();
			texts.assign(rows.size(), "-NOT DEFINED-");
			colors.assign(rows.size(), 0x999999FF);
			if (reconfigureAll)
				setPress(0);
		}

		void setPress(int row)
		{
			texts[row] = "PRESS ANYTHING";
			colors[row] = 0x656565FF;
		}

		void setNotDefined(int row)
		{
			texts[row] = "-NOT DEFINED-";
			colors[row] = 0x999999FF;
		}

		void setAssigned(int row, Input input)
		{
			texts[row] = Utils::String::toUpper(input.string());
			colors[row] = 0x777777FF;
		}

		void error(int row)
		{
			texts[row] = "ALREADY TAKEN";
			colors[row] = 0x656565FF;
		}

		bool assign(Input input, int inputId)
		{
			if (!config->getMappedTo(input).empty() && !config->isMappedTo(rows[inputId].name, input) && rows[inputId].name != "hotkey")
			{
				error(inputId);
				return false;
			}
			setAssigned(inputId, input);
			input.configured = true;
			config->mapInput(rows[inputId].name, input);
			return true;
		}

		void clearAssignment(int inputId)
		{
			config->unmapInput(rows[inputId].name);
		}

		void rowDone(Outcome& result)
		{
			if (configuringAll)
			{
				if (cursor + 1 >= static_cast<int>(rows.size()))
				{
					configuringAll = false;
					configuringRow = false;
					result.moveGridCursor = true;
				}
				else
				{
					cursor++;
					setPress(cursor);
				}
			}
			else
			{
				configuringRow = false;
			}
		}

		Outcome input(int row, bool fromTarget, Input input)
		{
			Outcome result;
			if (!fromTarget)
				return result;

			if (!configuringRow)
			{
				if (config->isMappedTo(okButton, input) && input.value)
				{
					stopScroll();
					configuringRow = true;
					setPress(row);
					result.stopScrolling = true;
					result.handled = true;
				}
				return result;
			}

			if (holdingInput)
				allInputs.push_back(input);

			if (input.value != 0)
			{
				if (holdingInput)
				{
					result.handled = true;
					return result;
				}
				holdingInput = true;
				heldInput = input;
				heldTime = 0;
				heldInputId = row;
				allInputs.clear();
				allInputs.push_back(input);
				result.handled = true;
				return result;
			}

			if (!holdingInput || heldInput.device != input.device || heldInput.id != input.id || heldInput.type != input.type)
			{
				result.handled = true;
				return result;
			}

			holdingInput = false;
			if (heldInput.type == TYPE_BUTTON)
			{
				std::vector<Input> altAxis;
				for (const auto& candidate : allInputs)
					if (candidate.device == heldInput.device && candidate.type == TYPE_AXIS)
						altAxis.push_back(candidate);
				if (altAxis.size() >= 2)
				{
					int first = altAxis[0].id;
					bool same = std::all_of(altAxis.begin(), altAxis.end(), [first](const Input& axis)
					    { return axis.id == first; });
					if (same)
						heldInput = altAxis[0];
				}
			}

			if (assign(heldInput, row))
			{
				rowDone(result);
				result.hasAssigned = true;
				result.assignedRow = row;
				result.assignedInput = heldInput;
				result.assignedInput.configured = true;
			}
			allInputs.clear();
			result.handled = true;
			return result;
		}

		// Kept separate so the row of the input is not confused with the row of the result.
		void stopScroll() {}

		bool update(int delta, unsigned int themeColor)
		{
			if (!(configuringRow && holdingInput && rows[heldInputId].skippable))
				return false;
			const int prevSec = heldTime / 1000;
			heldTime += delta;
			const int curSec = heldTime / 1000;
			bool moveGrid = false;
			if (heldTime >= HOLD_TO_SKIP_MS)
			{
				setNotDefined(heldInputId);
				clearAssignment(heldInputId);
				holdingInput = false;
				Outcome result;
				rowDone(result);
				moveGrid = result.moveGridCursor;
			}
			else if (prevSec != curSec)
			{
				const int seconds = HOLD_TO_SKIP_MS / 1000 - curSec;
				texts[heldInputId] = "HOLD FOR " + std::to_string(seconds) + "S TO SKIP";
				colors[heldInputId] = themeColor;
			}
			return moveGrid;
		}

		Status status() const
		{
			return { configuringRow, configuringAll, holdingInput, heldInput, heldTime, heldInputId, static_cast<int>(allInputs.size()) };
		}

		bool ok() const
		{
			Input input;
			return config->getInputByName("hotkey", &input);
		}

		void useSelectAsHotkey()
		{
			Input input;
			config->getInputByName("Select", &input);
			config->mapInput("hotkey", input);
		}

		void disableHotkey()
		{
			config->mapInput("hotkey", Input(DEVICE_KEYBOARD, TYPE_KEY, 0, 1, true));
		}
	};
}   // namespace OldInputConfig
