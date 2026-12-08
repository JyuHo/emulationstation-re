#include "PadToKey.h"
#include "PadToKeyInternal.h"

#include <algorithm>
#include <utility>

void PadToKey::buildPad(const KeyMappingFile::PlayerMapping& playerMapping, const es::launcher::Controller& controller, Pad& pad)
{
	for (const KeyMappingFile::KeyMapping& map : playerMapping.mappings)
	{
		if (map.type == "mouse")
		{
			// One analog stick moves the mouse cursor; the profile stores "joystick1" or
			// "joystick2" as the trigger.
			for (const std::string& trigger : map.triggers)
			{
				if (trigger != "joystick1" && trigger != "joystick2")
					continue;

				const es::launcher::InputBinding* left = controller.find(trigger + "left");
				const es::launcher::InputBinding* up = controller.find(trigger + "up");
				if (left == nullptr || up == nullptr ||
				    left->type != es::launcher::InputBinding::Type::Axis || up->type != es::launcher::InputBinding::Type::Axis)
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
			continue;   // exec mappings need a different backend

		if (map.mode == "sequence")
			continue;   // waiting for a sequence is not useful for a held chord

		Action action;
		action.mode = map.mode;

		bool valid = true;
		for (const std::string& trigger : map.triggers)
		{
			Binding binding;
			if (!PadToKeyDetail::resolveTrigger(controller, trigger, binding.input) || binding.input.type == es::launcher::InputBinding::Type::Key)
			{
				valid = false;
				break;
			}
			binding.valid = true;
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

		PadToKeyDetail::sortTargets(action.keys);
		pad.actions.push_back(std::move(action));
	}
}
