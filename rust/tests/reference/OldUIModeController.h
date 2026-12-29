#pragma once
#ifndef ES_TESTS_REFERENCE_OLD_UI_MODE_CONTROLLER_H
#define ES_TESTS_REFERENCE_OLD_UI_MODE_CONTROLLER_H

// What UIModeController did before its logic was written in Rust, with the Settings, InputConfig and
// ViewController it talks to, for the parity test.

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace OldUIModeController
{
	enum InputType
	{
		TYPE_AXIS = 0,
		TYPE_BUTTON = 1,
		TYPE_HAT = 2,
		TYPE_KEY = 3,
		TYPE_CEC_BUTTON = 4,
		TYPE_COUNT = 5
	};

	struct Input
	{
		int device = -1;
		int type = TYPE_COUNT;
		int id = -1;
		int value = 0;
		bool configured = false;
	};

	// Settings, InputConfig and ViewController, as UIModeController uses them.
	struct World
	{
		std::map<std::string, std::string> strings = {
			{ "UIMode", "Full" },
			{ "UIMode_passkey", "uuddlrlrba" }
		};
		std::map<std::string, bool> bools = {
			{ "Debug", false },
			{ "ForceKiosk", false },
			{ "ForceKid", false },
			{ "LoadEmptySystems", false }
		};
		std::string device = "pad";
		std::map<std::string, Input> mappings;
		std::function<void(const std::string&)> listener;

		std::vector<std::string> logs;
		std::vector<std::string> events;
		int saves = 0;
		int reloads = 0;
		int loadEmptyCalls = 0;

		std::string getString(const std::string& name) const
		{
			auto found = strings.find(name);
			return found == strings.end() ? std::string() : found->second;
		}

		bool getBool(const std::string& name) const
		{
			auto found = bools.find(name);
			return found != bools.end() && found->second;
		}

		bool setString(const std::string& name, const std::string& value)
		{
			auto found = strings.find(name);
			if (found == strings.end())
			{
				if (value.empty())
					return false;
				strings[name] = value;
			}
			else
			{
				if (found->second == value)
					return false;
				found->second = value;
			}
			events.push_back("set:" + name + "=" + value);
			if (listener)
				listener(name);
			return true;
		}

		bool setBool(const std::string& name, bool value)
		{
			if (getBool(name) == value)
				return false;
			bools[name] = value;
			events.push_back(std::string("set:") + name + "=" + (value ? "1" : "0"));
			if (listener)
				listener(name);
			return true;
		}

		void mapInput(const std::string& name, Input input)
		{
			mappings[name] = input;
		}

		static bool sameInput(const Input& mapped, const Input& used)
		{
			if (!mapped.configured || mapped.type != used.type || mapped.id != used.id)
				return false;
			if (used.value == 0)
				return true;
			bool direction = true;
			if (mapped.type == TYPE_HAT)
				direction = (used.value & mapped.value) != 0;
			else if (mapped.type == TYPE_AXIS)
				direction = used.value == mapped.value;
			return direction;
		}

		bool isMappedTo(const std::string& name, Input input) const
		{
			auto found = mappings.find(name);
			return found != mappings.end() && sameInput(found->second, input);
		}

		bool isMappedLike(const std::string& name, Input input) const
		{
			return isMappedTo(name, input);
		}

		std::vector<std::string> getMappedTo(Input input) const
		{
			std::vector<std::string> names;
			for (const auto& entry : mappings)
				if (entry.second.device == input.device && sameInput(entry.second, input))
					names.push_back(entry.first);
			return names;
		}

		static std::string hatDirection(int value)
		{
			if (value & 0x01)
				return "up";
			if (value & 0x04)
				return "down";
			if (value & 0x08)
				return "left";
			if (value & 0x02)
				return "right";
			return "neutral?";
		}

		std::string inputString(const Input& input) const
		{
			switch (input.type)
			{
			case TYPE_BUTTON:
				return "Button " + std::to_string(input.id);
			case TYPE_AXIS:
				return "Axis " + std::to_string(input.id) + (input.value > 0 ? "+" : "-");
			case TYPE_HAT:
				return "Hat " + std::to_string(input.id) + " " + hatDirection(input.value);
			case TYPE_KEY:
				return "Key " + std::to_string(input.id);
			case TYPE_CEC_BUTTON:
				return "CEC-Button " + std::to_string(input.id);
			default:
				return "Input to string error";
			}
		}

		void logDebug(const std::string& text)
		{
			logs.push_back(text);
			events.push_back("log:" + text);
		}

		void saveFile()
		{
			++saves;
			events.push_back("save");
		}

		void reloadAndGoToStart()
		{
			++reloads;
			events.push_back("reload");
		}

		bool loadEmptySystems()
		{
			++loadEmptyCalls;
			const bool result = getBool("LoadEmptySystems");
			events.push_back(std::string("loadEmpty:") + (result ? "1" : "0"));
			return result;
		}

		void clearEffects()
		{
			logs.clear();
			events.clear();
			saves = 0;
			reloads = 0;
			loadEmptyCalls = 0;
		}
	};

	class UIModeController
	{
	  public:
		explicit UIModeController(World& world)
		    : mWorld(world), mPassKeyCounter(0), mUIModeChanged(false)
		{
			mPassKeySequence = mWorld.getString("UIMode_passkey");
			mCurrentUIMode = mWorld.getString("UIMode");
			mWorld.listener = [this](const std::string& name)
			{
				onSettingChanged(name);
			};
		}

		void onSettingChanged(const std::string& name)
		{
			if (name == "UIMode")
			{
				mUIModeChanged = true;
				monitorUIMode();
			}
		}

		void monitorUIMode()
		{
			if (!mUIModeChanged)
				return;

			mUIModeChanged = false;
			std::string uimode = mWorld.getString("UIMode");
			if (uimode != mCurrentUIMode)
			{
				mCurrentUIMode = uimode;
				mWorld.reloadAndGoToStart();
			}
		}

		bool listen(Input input)
		{
			if (mWorld.getBool("Debug"))
				logInput(input);

			if ((mWorld.getString("UIMode") == "Full") || !isValidInput(input))
				return false;

			if (!inputIsMatch(input))
				mPassKeyCounter = 0;

			if (mPassKeyCounter == static_cast<int>(mPassKeySequence.length()))
			{
				unlockUIMode();
				return true;
			}
			return false;
		}

		bool loadEmptySystems()
		{
			return isUIModeFull() && mWorld.loadEmptySystems();
		}

		bool isUIModeFull()
		{
			return (mCurrentUIMode == "Full" && !mWorld.getBool("ForceKiosk") && !mWorld.getBool("ForceKid"));
		}

		bool isUIModeKid()
		{
			return (mWorld.getBool("ForceKid") || (mCurrentUIMode == "Kid" && !mWorld.getBool("ForceKiosk")));
		}

		bool isUIModeKiosk()
		{
			return (mWorld.getBool("ForceKiosk") || (mCurrentUIMode == "Kiosk" && !mWorld.getBool("ForceKid")));
		}

		std::string getFormattedPassKeyStr()
		{
			std::string out = "";
			for (auto c : mPassKeySequence)
			{
				out += (out == "") ? "" : ", ";
				switch (c)
				{
				case 'u':
					out += "\xE2\x86\x91";
					break;
				case 'd':
					out += "\xE2\x86\x93";
					break;
				case 'l':
					out += "\xE2\x86\x90";
					break;
				case 'r':
					out += "\xE2\x86\x92";
					break;
				case 'a':
					out += 'A';
					break;
				case 'b':
					out += 'B';
					break;
				case 'x':
					out += 'X';
					break;
				case 'y':
					out += 'Y';
					break;
				}
			}
			return out;
		}

		std::vector<std::string> getUIModes() const
		{
			return mUIModes;
		}

		std::string currentUIMode() const
		{
			return mCurrentUIMode;
		}

		int passKeyCounter() const
		{
			return mPassKeyCounter;
		}

	  private:
		bool inputIsMatch(Input input)
		{
			for (auto valstring : mInputVals)
			{
				if (mWorld.isMappedLike(valstring, input) &&
				    (mPassKeySequence[mPassKeyCounter] == valstring[0]))
				{
					mPassKeyCounter++;
					return true;
				}
			}
			return false;
		}

		bool isValidInput(Input input)
		{
			if ((mWorld.getMappedTo(input).size() == 0) ||
			    (input.type == TYPE_HAT) ||
			    (!input.value))
			{
				return false;
			}
			else
			{
				return true;
			}
		}

		void logInput(Input input)
		{
			std::string mapname = "";
			std::vector<std::string> maps = mWorld.getMappedTo(input);
			for (const auto& mn : maps)
			{
				mapname += mn;
				mapname += ", ";
			}
			const std::string deviceName = mWorld.device;
			const std::string inputString = mWorld.inputString(input);
			const std::string text = "UIModeController::logInput( " + deviceName + " ):" + inputString + ", isMappedTo= " + mapname + ", value=" + std::to_string(input.value);
			mWorld.logDebug(text);
		}

		void unlockUIMode()
		{
			mWorld.logDebug(" UIModeController::listen(): Passkey sequence completed, switching UIMode to full");
			mWorld.setString("UIMode", "Full");
			mWorld.saveFile();
			mPassKeyCounter = 0;
		}

		World& mWorld;
		const std::vector<std::string> mUIModes = { "Full", "Kiosk", "Kid" };
		std::string mPassKeySequence;
		int mPassKeyCounter;
		const std::vector<std::string> mInputVals = { "up", "down", "left", "right", "a", "b", "x", "y" };
		std::string mCurrentUIMode;
		bool mUIModeChanged;
	};
}   // namespace OldUIModeController

#endif   // ES_TESTS_REFERENCE_OLD_UI_MODE_CONTROLLER_H
