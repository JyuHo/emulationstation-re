// Turns a direction of the tilt navigation into the input that the pad has mapped for it.
#include "ControllerMotionPrivate.h"

#include "InputConfig.h"
#include "Window.h"
#include "es_rust_inputs.h"
#include "utils/RustText.h"

#include <string>

namespace
{
	const char* directionName(int direction)
	{
		switch (direction)
		{
		case 1:
			return "up";
		case 2:
			return "down";
		case 3:
			return "left";
		case 4:
			return "right";
		default:
			return nullptr;
		}
	}

	bool directionInput(InputConfig* config, int direction, bool pressed, Input& out)
	{
		const char* name = directionName(direction);
		if (config == nullptr || name == nullptr)
			return false;

		Input mapped;
		if (!config->getInputByName(name, &mapped))
		{
			bool reversed = false;
			const EsText stick = es_input_stick(Utils::RustText::view(name), &reversed);
			const std::string stickName = Utils::RustText::text(stick);
			if (stickName.empty() || !config->getInputByName(stickName, &mapped))
				return false;
			if (reversed)
				mapped.value = -mapped.value;
		}
		if (!mapped.configured)
			return false;

		out = mapped;
		out.device = config->getDeviceId();
		if (!pressed)
			out.value = 0;
		return true;
	}
}   // namespace

bool sendTiltDirection(Window* window, InputConfig* config, int direction, bool pressed)
{
	Input input;
	if (!directionInput(config, direction, pressed, input))
		return false;

	window->input(config, input);
	return true;
}
