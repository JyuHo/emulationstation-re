#pragma once

// What GuiDetectDevice did before its logic was written in Rust, for the parity test.

#include "utils/StringUtil.h"

#include <cstdint>
#include <string>

namespace OldDetectDevice
{
	constexpr int HOLD_TIME = 1000;
	constexpr int DEVICE_KEYBOARD = -1;
	constexpr int DEVICE_MOUSE = -3;
	constexpr int TYPE_BUTTON = 1;
	constexpr int TYPE_KEY = 3;
	constexpr int TYPE_CEC_BUTTON = 4;
	constexpr int KEY_ESCAPE = 0x1b;

	struct Input
	{
		int device;
		int type;
		int id;
		int value;
	};

	struct InputResult
	{
		bool handled = true;
		bool canceled = false;
		bool textChanged = false;
	};

	struct Update
	{
		bool holding = false;
		bool earlyDone = false;
		bool startConfig = false;
		unsigned int color = 0;
		uint64_t config = 0;
	};

	struct Dialog
	{
		bool firstRun;
		bool holding = false;
		uint64_t heldConfig = 0;
		int holdTime = 0;
		std::string heldText;

		explicit Dialog(bool firstRun_)
		    : firstRun(firstRun_) {}

		InputResult input(uint64_t config, const std::string& deviceName, Input input, bool isHotkey)
		{
			InputResult result;
			if (input.device == DEVICE_MOUSE)
				return result;

			if ((!firstRun && input.device == DEVICE_KEYBOARD && input.type == TYPE_KEY && input.value && input.id == KEY_ESCAPE) ||
			    (input.device != DEVICE_KEYBOARD && isHotkey))
			{
				result.canceled = true;
				return result;
			}

			if (input.type == TYPE_BUTTON || input.type == TYPE_KEY || input.type == TYPE_CEC_BUTTON)
			{
				if (input.value && !holding)
				{
					holding = true;
					heldConfig = config;
					holdTime = HOLD_TIME;
					heldText = Utils::String::toUpper(deviceName);
					result.textChanged = true;
				}
				else if (!input.value && holding && heldConfig == config)
				{
					holding = false;
					heldConfig = 0;
					heldText.clear();
					result.textChanged = true;
				}
			}
			return result;
		}

		Update update(int delta, bool configExists, int configuredDevices)
		{
			Update result;
			if (!holding)
				return result;

			result.holding = true;
			result.config = heldConfig;
			if (firstRun && configExists && configuredDevices > 0)
			{
				result.earlyDone = true;
				return result;
			}

			holdTime -= delta;
			const float t = static_cast<float>(holdTime) / HOLD_TIME;
			const unsigned int c = static_cast<unsigned char>(t * 255);
			result.color = (c << 24) | (c << 16) | (c << 8) | 0xFF;
			result.startConfig = holdTime <= 0;
			return result;
		}
	};
}   // namespace OldDetectDevice
