#pragma once
// The C++ code that es-utils/src/window.rs replaced: parts of WindowInput.cpp, WindowShortcuts.cpp, WindowHelp.cpp,
// WindowUpdate.cpp, HelpComponent.cpp, BatteryIconComponent.cpp and PowerSaver.cpp.

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace OldWindow
{
	inline bool isIgnored(int deviceIndex, const std::map<int, int>& playerDevices)
	{
		if (deviceIndex >= 0)
		{
			auto playerDevice = playerDevices.find(0);
			if (playerDevice != playerDevices.cend())
			{
				if (deviceIndex != playerDevice->second)
					return true;
			}
			else if (deviceIndex > 0)   // Not found ? Use SDL device index
				return true;
		}
		return false;
	}

	// What it did, and whether the key was consumed
	inline std::pair<std::string, bool> keyboardShortcut(int id, int value, bool alt, bool leftControl)
	{
		if (id == SDLK_RETURN && alt)
			return { value ? "full screen" : "", true };

		if (!value)
			return { "", false };

		if (id == SDLK_F9)
			return { "frame rate", true };

		if (!leftControl)
			return { "", false };

		static const struct
		{
			int key;
			const char* name;
		} DEBUG_VIEWS[] = {
			{ SDLK_G, "grid" },
			{ SDLK_T, "text" },
			{ SDLK_I, "image" },
			{ SDLK_M, "mouse" },
		};

		for (auto& view : DEBUG_VIEWS)
			if (id == view.key)
				return { view.name, true };

		return { "", false };
	}

	struct HelpPrompt
	{
		std::string first;
		std::string second;
		size_t place;   // instead of the function of the prompt
	};

	inline std::vector<HelpPrompt> helpPrompts(const std::vector<HelpPrompt>& prompts, const std::string& BUTTON_OK, const std::string& BUTTON_BACK)
	{
		std::vector<HelpPrompt> addPrompts;

		std::map<std::string, bool> inputSeenMap;
		std::map<std::string, int> mappedToSeenMap;
		for (auto it = prompts.cbegin(); it != prompts.cend(); it++)
		{
			// only add it if the same icon hasn't already been added
			if (inputSeenMap.emplace(it->first, true).second)
			{
				// this symbol hasn't been seen yet, what about the action name?
				auto mappedTo = mappedToSeenMap.find(it->second);
				if (mappedTo != mappedToSeenMap.cend())
				{
					// yes, it has!

					// can we combine? (dpad only)
					if ((it->first == "up/down" && addPrompts.at(mappedTo->second).first == "left/right") ||
					    (it->first == "left/right" && addPrompts.at(mappedTo->second).first == "up/down"))
					{
						// yes!
						addPrompts.at(mappedTo->second).first = "up/down/left/right";
						// don't need to add this to addPrompts since we just merged
					}
					else
					{
						// no, we can't combine!
						addPrompts.push_back(*it);
					}
				}
				else
				{
					// no, it hasn't!
					mappedToSeenMap.emplace(it->second, (int)addPrompts.size());
					addPrompts.push_back(*it);
				}
			}
		}

		// sort prompts so it goes [dpad_all] [dpad_u/d] [dpad_l/r] [a/b/x/y/l/r] [start/select]
		std::sort(addPrompts.begin(), addPrompts.end(), [&](const HelpPrompt& a, const HelpPrompt& b) -> bool
		    {
			const char* map[] = {
				"up/down/left/right",
				"up/down",
				"left/right",
				BUTTON_OK.c_str(), "x", "y", "l", "r", BUTTON_BACK.c_str(),
				"start", "select",
				nullptr
			};

			int i = 0;
			int aVal = 0;
			int bVal = 0;
			while (map[i] != nullptr)
			{
				if (a.first == map[i])
					aVal = i;
				if (b.first == map[i])
					bVal = i;
				i++;
			}

			return aVal > bVal; });

		return addPrompts;
	}

	inline std::string iconPath(const std::string& name)
	{
		static const std::map<std::string, std::string> ICON_PATH_MAP {
			{ "up/down", ":/help/dpad_updown.svg" },
			{ "left/right", ":/help/dpad_leftright.svg" },
			{ "up/down/left/right", ":/help/dpad_all.svg" },
			{ "a", ":/help/button_a.svg" },
			{ "b", ":/help/button_b.svg" },
			{ "x", ":/help/button_x.svg" },
			{ "y", ":/help/button_y.svg" },
			{ "l", ":/help/button_l.svg" },
			{ "r", ":/help/button_r.svg" },
			{ "lr", ":/help/button_lr.svg" },
			{ "start", ":/help/button_start.svg" },
			{ "select", ":/help/button_select.svg" },
			{ "F1", ":/help/F1.svg" }
		};
		auto pathLookup = ICON_PATH_MAP.find(name);
		return pathLookup == ICON_PATH_MAP.cend() ? "" : pathLookup->second;
	}

	inline std::string shortText(std::string text)
	{
		auto split = text.find('/');
		if (split != std::string::npos)
			text = text.substr(0, split);

		split = text.find('(');
		if (split != std::string::npos)
			text = text.substr(0, split);
		return text;
	}

	struct Frames
	{
		int mFrameTimeElapsed = 0;
		int mFrameCountElapsed = 0;
		int mAverageDeltaTime = 10;

		// The text to show, when there is a new one
		std::string update(int deltaTime)
		{
			std::stringstream ss;
			mFrameTimeElapsed += deltaTime;
			mFrameCountElapsed++;
			if (mFrameTimeElapsed > 250)
			{
				mAverageDeltaTime = mFrameTimeElapsed / mFrameCountElapsed;

				ss << std::fixed << std::setprecision(1) << (1000.0f * (float)mFrameCountElapsed / (float)mFrameTimeElapsed) << "fps, ";
				ss << std::fixed << std::setprecision(2) << ((float)mFrameTimeElapsed / (float)mFrameCountElapsed) << "ms";

				mFrameTimeElapsed = 0;
				mFrameCountElapsed = 0;
			}
			return ss.str();
		}
	};

	inline bool hidesCursor(int& mLastShowCursor, int deltaTime)
	{
		if (mLastShowCursor >= 0)
		{
			mLastShowCursor += deltaTime;
			if (mLastShowCursor > 5000)
			{
				mLastShowCursor = -1;
				return true;
			}
		}
		return false;
	}

	inline std::string batteryPicture(int level, bool isCharging, const std::string (&pictures)[6])
	{
		const auto& [mIncharge, mFull, mAt75, mAt50, mAt25, mEmpty] = pictures;
		std::string txName = mIncharge;

		if (isCharging && !mIncharge.empty())
			txName = mIncharge;
		else if (level > 75 && !mFull.empty())
			txName = mFull;
		else if (level > 50 && !mAt75.empty())
			txName = mAt75;
		else if (level > 25 && !mAt50.empty())
			txName = mAt50;
		else if (level > 5 && !mAt25.empty())
			txName = mAt25;
		else
			txName = mEmpty;
		return txName;
	}

	inline int powerMode(const std::string& mode)
	{
		if (mode == "disabled")
			return -1;
		else if (mode == "instant")
			return 200;
		else if (mode == "enhanced")
			return 3000;
		else
			return 10000;
	}

	inline std::pair<int, int> timeouts(int mode, const std::string& behaviour, int screenSaverTime, int videoTime, int imageTime)
	{
		int mScreenSaverTimeout = (unsigned int)screenSaverTime;
		int mWakeupTimeout;
		mScreenSaverTimeout = mScreenSaverTimeout > 0 ? mScreenSaverTimeout - mode : -1;
		if (behaviour == "random video")
			mWakeupTimeout = videoTime - mode;
		else if (behaviour == "slideshow")
			mWakeupTimeout = imageTime - mode;
		else   // Dim and Blank
			mWakeupTimeout = -1;
		return { mScreenSaverTimeout, mWakeupTimeout };
	}
}   // namespace OldWindow
