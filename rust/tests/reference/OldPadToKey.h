#pragma once
#ifndef ES_REFERENCE_OLD_PAD_TO_KEY_H
#define ES_REFERENCE_OLD_PAD_TO_KEY_H

// The C++ code of PadToKey, HotkeyExitWatcher and ControlCenter that es-utils/src/pad_to_key.rs, key_codes.rs and
// game_pads.rs replaced. The pads are those of the test: SDL and the virtual devices are replaced by functions.

#include "InputCodes.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace old_pads
{
	enum class Type
	{
		Button,
		Axis,
		Hat,
		Key,
	};

	struct InputBinding
	{
		Type type = Type::Button;
		int id = -1;
		int value = 0;
	};

	struct Controller
	{
		int deviceIndex = -1;
		std::string guid;
		std::string devicePath;
		std::map<std::string, InputBinding, std::less<>> inputs;

		const InputBinding* find(std::string_view input) const
		{
			const auto found = inputs.find(input);
			return found == inputs.cend() ? nullptr : &found->second;
		}
	};

	struct KeyMapping
	{
		std::set<std::string> triggers;
		std::string type;
		std::string mode;
		std::set<std::string> targets;
	};

	struct Joystick
	{
		std::string path;
		std::string guid;
	};

	// The place of the joystick, or -1
	inline int findJoystick(const Controller& pad, const std::vector<Joystick>& ids, bool inAnyPlace)
	{
		const int count = static_cast<int>(ids.size());
		for (int i = 0; i < count; ++i)
			if (!pad.devicePath.empty() && pad.devicePath == ids[i].path)
				return i;

		for (int i = 0; i < count; ++i)
			if (pad.guid == ids[i].guid && (pad.deviceIndex == i || pad.deviceIndex < 0))
				return i;

		// Only PadToKey did this
		if (inAnyPlace)
			for (int i = 0; i < count; ++i)
				if (pad.guid == ids[i].guid)
					return i;

		return -1;
	}

	using State = std::function<int(int kind, int id)>;

	inline bool isPressed(const State& state, const InputBinding& input)
	{
		switch (input.type)
		{
		case Type::Button:
			return input.id >= 0 && state(0, input.id) != 0;
		case Type::Hat:
			return input.id >= 0 && (static_cast<unsigned>(state(2, input.id)) & static_cast<unsigned>(input.value)) != 0;
		case Type::Axis:
		{
			const int value = state(1, input.id);
			return input.value < 0 ? value < -16000 : value > 16000;
		}
		case Type::Key:
			break;
		}
		return false;
	}

#define KEY_MAP(name) { #name, name }
	inline constexpr std::pair<std::string_view, int> keyCodes[] = {
		KEY_MAP(KEY_ESC),
		KEY_MAP(KEY_1),
		KEY_MAP(KEY_2),
		KEY_MAP(KEY_3),
		KEY_MAP(KEY_4),
		KEY_MAP(KEY_5),
		KEY_MAP(KEY_6),
		KEY_MAP(KEY_7),
		KEY_MAP(KEY_8),
		KEY_MAP(KEY_9),
		KEY_MAP(KEY_0),
		KEY_MAP(KEY_MINUS),
		KEY_MAP(KEY_EQUAL),
		KEY_MAP(KEY_BACKSPACE),
		KEY_MAP(KEY_TAB),
		KEY_MAP(KEY_Q),
		KEY_MAP(KEY_W),
		KEY_MAP(KEY_E),
		KEY_MAP(KEY_R),
		KEY_MAP(KEY_T),
		KEY_MAP(KEY_Y),
		KEY_MAP(KEY_U),
		KEY_MAP(KEY_I),
		KEY_MAP(KEY_O),
		KEY_MAP(KEY_P),
		KEY_MAP(KEY_LEFTBRACE),
		KEY_MAP(KEY_RIGHTBRACE),
		KEY_MAP(KEY_ENTER),
		KEY_MAP(KEY_LEFTCTRL),
		KEY_MAP(KEY_A),
		KEY_MAP(KEY_S),
		KEY_MAP(KEY_D),
		KEY_MAP(KEY_F),
		KEY_MAP(KEY_G),
		KEY_MAP(KEY_H),
		KEY_MAP(KEY_J),
		KEY_MAP(KEY_K),
		KEY_MAP(KEY_L),
		KEY_MAP(KEY_SEMICOLON),
		KEY_MAP(KEY_APOSTROPHE),
		KEY_MAP(KEY_GRAVE),
		KEY_MAP(KEY_LEFTSHIFT),
		KEY_MAP(KEY_BACKSLASH),
		KEY_MAP(KEY_Z),
		KEY_MAP(KEY_X),
		KEY_MAP(KEY_C),
		KEY_MAP(KEY_V),
		KEY_MAP(KEY_B),
		KEY_MAP(KEY_N),
		KEY_MAP(KEY_M),
		KEY_MAP(KEY_COMMA),
		KEY_MAP(KEY_DOT),
		KEY_MAP(KEY_SLASH),
		KEY_MAP(KEY_RIGHTSHIFT),
		KEY_MAP(KEY_KPASTERISK),
		KEY_MAP(KEY_LEFTALT),
		KEY_MAP(KEY_SPACE),
		KEY_MAP(KEY_CAPSLOCK),
		KEY_MAP(KEY_F1),
		KEY_MAP(KEY_F2),
		KEY_MAP(KEY_F3),
		KEY_MAP(KEY_F4),
		KEY_MAP(KEY_F5),
		KEY_MAP(KEY_F6),
		KEY_MAP(KEY_F7),
		KEY_MAP(KEY_F8),
		KEY_MAP(KEY_F9),
		KEY_MAP(KEY_F10),
		KEY_MAP(KEY_NUMLOCK),
		KEY_MAP(KEY_SCROLLLOCK),
		KEY_MAP(KEY_KP7),
		KEY_MAP(KEY_KP8),
		KEY_MAP(KEY_KP9),
		KEY_MAP(KEY_KPMINUS),
		KEY_MAP(KEY_KP4),
		KEY_MAP(KEY_KP5),
		KEY_MAP(KEY_KP6),
		KEY_MAP(KEY_KPPLUS),
		KEY_MAP(KEY_KP1),
		KEY_MAP(KEY_KP2),
		KEY_MAP(KEY_KP3),
		KEY_MAP(KEY_KP0),
		KEY_MAP(KEY_KPDOT),
		KEY_MAP(KEY_F11),
		KEY_MAP(KEY_F12),
		KEY_MAP(KEY_KPENTER),
		KEY_MAP(KEY_RIGHTCTRL),
		KEY_MAP(KEY_KPSLASH),
		KEY_MAP(KEY_RIGHTALT),
		KEY_MAP(KEY_HOME),
		KEY_MAP(KEY_UP),
		KEY_MAP(KEY_PAGEUP),
		KEY_MAP(KEY_LEFT),
		KEY_MAP(KEY_RIGHT),
		KEY_MAP(KEY_END),
		KEY_MAP(KEY_DOWN),
		KEY_MAP(KEY_PAGEDOWN),
		KEY_MAP(KEY_INSERT),
		KEY_MAP(KEY_DELETE),
		KEY_MAP(KEY_PAUSE),
		KEY_MAP(KEY_PRINT),
		KEY_MAP(KEY_MENU),
		KEY_MAP(KEY_LEFTMETA),
		KEY_MAP(KEY_RIGHTMETA),
		KEY_MAP(BTN_LEFT),
		KEY_MAP(BTN_RIGHT),
		KEY_MAP(BTN_MIDDLE),
	};
#undef KEY_MAP

	inline int keyCode(const std::string& name)
	{
		for (const auto& [keyName, code] : keyCodes)
			if (keyName == name)
				return code;

		return 0;
	}

	inline bool isModifier(int code)
	{
		switch (code)
		{
		case KEY_LEFTCTRL:
		case KEY_RIGHTCTRL:
		case KEY_LEFTALT:
		case KEY_RIGHTALT:
		case KEY_LEFTSHIFT:
		case KEY_RIGHTSHIFT:
		case KEY_LEFTMETA:
		case KEY_RIGHTMETA:
			return true;
		default:
			return false;
		}
	}

	inline void sortTargets(std::vector<int>& keys)
	{
		std::stable_sort(keys.begin(), keys.end(), [](int a, int b)
		    { return isModifier(a) && !isModifier(b); });
	}

	inline bool resolveTrigger(const Controller& pad, const std::string& name, InputBinding& out)
	{
		if (const InputBinding* direct = pad.find(name))
		{
			out = *direct;
			return true;
		}

		static const std::pair<const char*, const char*> derived[] = {
			{ "joystick1down", "joystick1up" },
			{ "joystick1right", "joystick1left" },
			{ "joystick2down", "joystick2up" },
			{ "joystick2right", "joystick2left" },
		};

		for (const auto& [down, up] : derived)
		{
			if (name != down)
				continue;

			const InputBinding* binding = pad.find(up);
			if (binding == nullptr || binding->type != Type::Axis)
				return false;

			out = *binding;
			out.value = -out.value;
			return true;
		}

		return false;
	}

	class PadToKey
	{
	  public:
		std::vector<std::string> events;

		bool add(const std::vector<KeyMapping>& mappings, const Controller& controller)
		{
			Pad pad;
			buildPad(mappings, controller, pad);
			if (pad.actions.empty() && !pad.mouse.valid)
				return false;

			mPads.push_back(std::move(pad));
			return true;
		}

		std::set<int> keys() const
		{
			std::set<int> keys;
			for (const Pad& pad : mPads)
				for (const Action& action : pad.actions)
					keys.insert(action.keys.begin(), action.keys.end());
			return keys;
		}

		bool needsMouse() const
		{
			bool needed = false;
			for (const Pad& pad : mPads)
			{
				if (pad.mouse.valid)
					needed = true;

				for (const Action& action : pad.actions)
					if (!action.mouseButtons.empty())
						needed = true;
			}
			return needed;
		}

		std::pair<size_t, size_t> counts() const
		{
			size_t actions = 0;
			size_t mice = 0;
			for (const Pad& pad : mPads)
			{
				actions += pad.actions.size();
				if (pad.mouse.valid)
					++mice;
			}
			return { actions, mice };
		}

		void poll(const std::function<int(size_t pad, int kind, int id)>& state)
		{
			for (size_t i = 0; i < mPads.size(); ++i)
			{
				Pad& pad = mPads[i];
				const State ofPad = [&](int kind, int id)
				{ return state(i, kind, id); };
				if (pad.mouse.valid)
					moveMouse(pad, ofPad);

				for (Action& action : pad.actions)
					setAction(action, actionPressed(ofPad, action));
			}
		}

		void stop()
		{
			for (Pad& pad : mPads)
				for (Action& action : pad.actions)
					setAction(action, false);

			for (const auto& [code, ref] : mKeyRefs)
				if (ref > 0)
					emit("key", code, 0);
			for (const auto& [code, ref] : mMouseRefs)
				if (ref > 0)
					emit("button", code, 0);
		}

	  private:
		struct MouseStick
		{
			int axisX = -1;
			int axisY = -1;
			int signX = 1;
			int signY = 1;
			double pendingX = 0.0;
			double pendingY = 0.0;
			bool valid = false;
		};

		struct Action
		{
			std::vector<InputBinding> triggers;
			std::string mode;
			std::vector<int> keys;
			std::vector<int> mouseButtons;
			bool active = false;
		};

		struct Pad
		{
			std::vector<Action> actions;
			MouseStick mouse;
		};

		void buildPad(const std::vector<KeyMapping>& mappings, const Controller& controller, Pad& pad)
		{
			for (const KeyMapping& map : mappings)
			{
				if (map.type == "mouse")
				{
					for (const std::string& trigger : map.triggers)
					{
						if (trigger != "joystick1" && trigger != "joystick2")
							continue;

						const InputBinding* left = controller.find(trigger + "left");
						const InputBinding* up = controller.find(trigger + "up");
						if (left == nullptr || up == nullptr || left->type != Type::Axis || up->type != Type::Axis)
							continue;

						pad.mouse.axisX = left->id;
						pad.mouse.axisY = up->id;
						pad.mouse.signX = left->value < 0 ? 1 : -1;
						pad.mouse.signY = up->value < 0 ? 1 : -1;
						pad.mouse.valid = true;
					}
					continue;
				}

				if (!map.type.empty() && map.type != "key")
					continue;

				if (map.mode == "sequence")
					continue;

				Action action;
				action.mode = map.mode;

				bool valid = true;
				for (const std::string& trigger : map.triggers)
				{
					InputBinding binding;
					if (!resolveTrigger(controller, trigger, binding) || binding.type == Type::Key)
					{
						valid = false;
						break;
					}
					action.triggers.push_back(binding);
				}

				if (!valid || action.triggers.empty())
					continue;

				for (const std::string& target : map.targets)
				{
					int code = keyCode(target);
					if (code == 0)
						continue;

					std::vector<int>& list = target.rfind("BTN_", 0) == 0 ? action.mouseButtons : action.keys;
					if (std::find(list.begin(), list.end(), code) == list.end())
						list.push_back(code);
				}

				if (action.keys.empty() && action.mouseButtons.empty())
					continue;

				sortTargets(action.keys);
				pad.actions.push_back(std::move(action));
			}
		}

		void emit(const char* what, int x, int y)
		{
			events.push_back(std::string(what) + " " + std::to_string(x) + " " + std::to_string(y));
		}

		void press(std::map<int, int>& allRefs, const char* what, int code)
		{
			int& refs = allRefs[code];
			if (refs++ == 0)
				emit(what, code, 1);
		}

		void release(std::map<int, int>& refs, const char* what, int code)
		{
			auto it = refs.find(code);
			if (it == refs.end())
				return;

			if (--it->second <= 0)
			{
				emit(what, code, 0);
				refs.erase(it);
			}
		}

		static bool actionPressed(const State& state, const Action& action)
		{
			if (action.triggers.empty())
				return false;

			if (action.mode == "any")
			{
				for (const InputBinding& trigger : action.triggers)
					if (isPressed(state, trigger))
						return true;
				return false;
			}

			for (const InputBinding& trigger : action.triggers)
				if (!isPressed(state, trigger))
					return false;

			return true;
		}

		void setAction(Action& action, bool active)
		{
			if (action.active == active)
				return;

			if (active)
			{
				for (int code : action.keys)
					press(mKeyRefs, "key", code);

				for (int code : action.mouseButtons)
					press(mMouseRefs, "button", code);
			}
			else
			{
				for (auto it = action.mouseButtons.rbegin(); it != action.mouseButtons.rend(); ++it)
					release(mMouseRefs, "button", *it);

				for (auto it = action.keys.rbegin(); it != action.keys.rend(); ++it)
					release(mKeyRefs, "key", *it);
			}

			action.active = active;
		}

		void moveMouse(Pad& pad, const State& state)
		{
			constexpr int deadzone = 6000;
			constexpr double maxSpeed = 48.0;

			auto speed = [](int raw) -> double
			{
				const int magnitude = std::abs(raw);
				if (magnitude <= deadzone)
					return 0.0;

				const double normalized = std::min(double(magnitude - deadzone) / double(32767 - deadzone), 1.0);
				return normalized * normalized * maxSpeed;
			};

			const int rawX = state(1, pad.mouse.axisX);
			const int rawY = state(1, pad.mouse.axisY);

			pad.mouse.pendingX += std::copysign(speed(rawX), double(rawX) * pad.mouse.signX);
			pad.mouse.pendingY += std::copysign(speed(rawY), double(rawY) * pad.mouse.signY);

			const int moveX = static_cast<int>(pad.mouse.pendingX);
			const int moveY = static_cast<int>(pad.mouse.pendingY);
			pad.mouse.pendingX -= moveX;
			pad.mouse.pendingY -= moveY;

			if (moveX != 0 || moveY != 0)
				emit("move", moveX, moveY);
		}

		std::vector<Pad> mPads;
		std::map<int, int> mKeyRefs;
		std::map<int, int> mMouseRefs;
	};
}   // namespace old_pads

#endif   // ES_REFERENCE_OLD_PAD_TO_KEY_H
