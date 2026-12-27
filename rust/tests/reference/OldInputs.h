#pragma once
// The C++ code that es-utils/src/inputs.rs and pad_config.rs replaced: parts of InputConfig.cpp,
// InputManagerConfigLoad.cpp, InputManagerPlayersMapping.cpp, InputManagerEvents.cpp and MultiStateInput.cpp.

#include "utils/StringUtil.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace OldInputs
{
	constexpr int MAX_PLAYERS = 8;
	constexpr int DEADZONE = 23000;

	enum InputType
	{
		TYPE_AXIS,
		TYPE_BUTTON,
		TYPE_HAT,
		TYPE_KEY,
		TYPE_CEC_BUTTON,
		TYPE_COUNT
	};

	struct Input
	{
		InputType type = TYPE_COUNT;
		int id = -1;
		int value = -999;
		bool configured = false;
	};

	inline bool isMappedTo(const Input& comp, const Input& input)
	{
		if (comp.configured && comp.type == input.type && comp.id == input.id)
		{
			if (comp.type == TYPE_HAT)
				return (input.value == 0 || input.value & comp.value);

			if (comp.type == TYPE_AXIS)
				return input.value == 0 || comp.value == input.value;

			return true;
		}

		return false;
	}

	// The inputs in the order of the mapping, and the names that are not known
	inline void loadFromSdlMapping(const std::string& mapping, bool isInverted, std::vector<std::pair<std::string, Input>>& inputs, std::vector<std::string>& unknown)
	{
		const std::map<std::string, std::string> sdlToEsMapping = {
			{ "a", isInverted ? "a" : "b" },
			{ "b", isInverted ? "b" : "a" },
			{ "x", "y" },
			{ "y", "x" },
			{ "back", "select" },
			{ "start", "start" },
			{ "leftshoulder", "pageup" },
			{ "rightshoulder", "pagedown" },
			{ "dpup", "up" },
			{ "dpright", "right" },
			{ "dpdown", "down" },
			{ "dpleft", "left" },
			{ "leftx", "joystick1left" },
			{ "lefty", "joystick1up" },
			{ "rightx", "joystick2left" },
			{ "righty", "joystick2up" },
			{ "lefttrigger", "l2" },
			{ "righttrigger", "r2" },
			{ "leftstick", "l3" },
			{ "rightstick", "r3" }
		};

		auto mapArray = Utils::String::split(mapping, ',', true);
		for (const auto& tt : mapArray)
		{
			size_t pos = tt.find(':');
			if (pos == std::string::npos)
				continue;

			std::string key = tt.substr(0, pos);
			std::string value = tt.substr(pos + 1);

			auto inputName = sdlToEsMapping.find(key);
			if (inputName == sdlToEsMapping.cend())
			{
				static const std::set<std::string> ignoredKeys = {
					"platform", "crc", "hint", "sdk", "guide", "touchpad",
					"paddle1", "paddle2", "paddle3", "paddle4",
					"misc1", "misc2", "misc3", "misc4", "misc5", "misc6"
				};

				if (ignoredKeys.count(key) == 0)
					unknown.push_back(key);

				continue;
			}

			int valueSign = 1;
			int idx = 0;

			switch (value[idx])
			{
			case '-':
				valueSign = -1;
				idx++;
				break;
			case '+':
				idx++;
				break;
			}

			Input input;

			switch (value[idx])
			{
			case 'a':
			{
				input.type = InputType::TYPE_AXIS;
				input.id = Utils::String::toInteger(value.substr(idx + 1));
				input.value = 1 * valueSign;
				input.configured = true;

				// Invert directions for these mappings
				if (inputName->second == "joystick1up" || inputName->second == "joystick1left" || inputName->second == "joystick2up" || inputName->second == "joystick2left")
					input.value *= -1;
			}
			break;
			case 'b':
			{
				input.type = InputType::TYPE_BUTTON;
				input.id = Utils::String::toInteger(value.substr(idx + 1));
				input.value = 1;
				input.configured = true;
			}
			break;
			case 'h':
			{
				auto hatIds = Utils::String::split(value.substr(idx + 1), '.', true);
				if (hatIds.size() > 1)
				{
					input.type = InputType::TYPE_HAT;
					input.id = Utils::String::toInteger(hatIds[0]);
					input.value = Utils::String::toInteger(hatIds[1]);
					input.configured = true;
				}
			}
			break;
			}

			if (input.configured)
				inputs.emplace_back(inputName->second, input);
		}
	}

	// The new direction, or 2
	inline int axis(int value, int initialValue, int& prevValue)
	{
		int normValue = 2;

		// if it switched boundaries
		if ((abs(value - initialValue) > DEADZONE) != (abs(prevValue) > DEADZONE))
		{
			if (abs(value - initialValue) <= DEADZONE)
				normValue = 0;
			else if (value - initialValue > 0)
				normValue = 1;
			else
				normValue = -1;
		}

		prevValue = value - initialValue;
		return normValue;
	}

	struct InputConfig
	{
		std::string path;
		std::string name;
		std::string guid;
		int index;

		std::string getSortDevicePath() const { return path; }
		std::string getDeviceName() const { return name; }
		std::string getDeviceGUIDString() const { return guid; }
		int getDeviceIndex() const { return index; }
	};

	inline std::map<int, InputConfig*> computePlayersConfigs(std::vector<InputConfig*> availableConfigured, const std::array<InputConfig, MAX_PLAYERS>& settings)
	{
		std::sort(availableConfigured.begin(), availableConfigured.end(), [](InputConfig* a, InputConfig* b) -> bool
		    {
			std::string pathA = a->getSortDevicePath();
			std::string pathB = b->getSortDevicePath();

			if (pathA != pathB)
				return pathA < pathB;

			return a->getDeviceIndex() < b->getDeviceIndex(); });

		std::map<int, InputConfig*> playerJoysticks;

		// First loop, search for PATH. Ultra High Priority
		for (int player = 0; player < MAX_PLAYERS; player++)
		{
			std::string playerConfigPath = settings[player].path;
			if (!playerConfigPath.empty())
			{
				for (auto it1 = availableConfigured.begin(); it1 != availableConfigured.end(); ++it1)
				{
					InputConfig* config = *it1;
					if (playerConfigPath == config->getSortDevicePath())
					{
						availableConfigured.erase(it1);
						playerJoysticks[player] = config;
						break;
					}
				}
			}
		}

		// First loop, search for GUID + NAME. High Priority
		for (int player = 0; player < MAX_PLAYERS; player++)
		{
			if (playerJoysticks.find(player) != playerJoysticks.cend())
				continue;

			std::string playerConfigName = settings[player].name;
			std::string playerConfigGuid = settings[player].guid;

			for (auto it1 = availableConfigured.begin(); it1 != availableConfigured.end(); ++it1)
			{
				InputConfig* config = *it1;
				if (playerConfigName == config->getDeviceName() && playerConfigGuid == config->getDeviceGUIDString())
				{
					availableConfigured.erase(it1);
					playerJoysticks[player] = config;
					break;
				}
			}
		}

		// Second loop, search for NAME. Low Priority
		for (int player = 0; player < MAX_PLAYERS; player++)
		{
			if (playerJoysticks.find(player) != playerJoysticks.cend())
				continue;

			std::string playerConfigName = settings[player].name;

			for (auto it1 = availableConfigured.begin(); it1 != availableConfigured.end(); ++it1)
			{
				InputConfig* config = *it1;
				if (playerConfigName == config->getDeviceName())
				{
					availableConfigured.erase(it1);
					playerJoysticks[player] = config;
					break;
				}
			}
		}

		// Last loop, search for free controllers for remaining players.
		for (int player = 0; player < MAX_PLAYERS; player++)
		{
			if (playerJoysticks.find(player) != playerJoysticks.cend())
				continue;

			for (auto it1 = availableConfigured.begin(); it1 != availableConfigured.end(); ++it1)
			{
				playerJoysticks[player] = *it1;
				availableConfigured.erase(it1);
				break;
			}
		}

		// in case of hole (player 1 missing, but player 4 set, fill the holes with last players joysticks)
		for (int player = 0; player < MAX_PLAYERS; player++)
		{
			if (playerJoysticks.find(player) != playerJoysticks.cend())
				continue;

			for (int repplayer = MAX_PLAYERS; repplayer > player; repplayer--)
			{
				if (playerJoysticks[player] == nullptr && playerJoysticks[repplayer] != nullptr)
				{
					playerJoysticks[player] = playerJoysticks[repplayer];
					playerJoysticks[repplayer] = nullptr;
				}
			}
		}

		return playerJoysticks;
	}

	inline std::string inputTypeToString(InputType type)
	{
		switch (type)
		{
		case TYPE_AXIS:
			return "axis";
		case TYPE_BUTTON:
			return "button";
		case TYPE_HAT:
			return "hat";
		case TYPE_KEY:
			return "key";
		case TYPE_CEC_BUTTON:
			return "cec-button";
		default:
			return "error";
		}
	}

	inline InputType stringToInputType(const std::string& type)
	{
		if (type == "axis")
			return TYPE_AXIS;
		if (type == "button")
			return TYPE_BUTTON;
		if (type == "hat")
			return TYPE_HAT;
		if (type == "key")
			return TYPE_KEY;
		if (type == "cec-button")
			return TYPE_CEC_BUTTON;
		return TYPE_COUNT;
	}

	// The inputs that isMappedLike tried after the one of this name
	inline std::pair<std::string, bool> stick(const std::string& name)
	{
		if (name == "left")
			return { "joystick1left", false };
		if (name == "right")
			return { "joystick1left", true };
		if (name == "up")
			return { "joystick1up", false };
		if (name == "down")
			return { "joystick1up", true };
		return { "", false };
	}

	// "isInverted" is !InvertButtons in the builds with INVERTEDINPUTCONFIG
	inline std::string buttonLabel(const std::string& button, bool isInverted)
	{
		if (isInverted)
		{
			if (button == "a")
				return "b";
			else if (button == "b")
				return "a";
		}
		return button;
	}

	inline std::string buttonDisplayName(const std::string& button, bool isInverted)
	{
		if (isInverted)
			return button == "a" ? "SOUTH" : button == "b" ? "EAST"
			                                                : button;
		return button == "a" ? "EAST" : button == "b" ? "SOUTH"
		                                               : button;
	}

	inline std::string buttonImage(const std::string& button, bool isInverted)
	{
		if (isInverted)
		{
			if (button == "a")
				return ":/help/buttons_south.svg";
			if (button == "b")
				return ":/help/buttons_east.svg";
		}
		if (button == "a")
			return ":/help/buttons_east.svg";
		if (button == "b")
			return ":/help/buttons_south.svg";
		if (button == "x")
			return ":/help/buttons_north.svg";
		if (button == "y")
			return ":/help/buttons_west.svg";
		return button;
	}

	class MultiStateInput
	{
	  public:
		bool isShortPressed(bool isMapped, int value)
		{
			if (isMapped)
			{
				bool pressed = (value != 0);

				if (pressed == mIsPressed)
					return false;

				mIsPressed = pressed;
				if (!mIsPressed)
					return true;

				mTimeHoldingButton = 0;
			}
			else
				mIsPressed = false;

			return false;
		}

		bool isLongPressed(int deltaTime)
		{
			if (mIsPressed)
			{
				mTimeHoldingButton += deltaTime;
				if (mTimeHoldingButton >= 500)
				{
					mIsPressed = false;
					return true;
				}
			}

			return false;
		}

	  private:
		int mTimeHoldingButton = 0;
		bool mIsPressed = false;
	};
}   // namespace OldInputs
