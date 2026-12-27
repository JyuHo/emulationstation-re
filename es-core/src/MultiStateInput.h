#pragma once

#include "GuiComponent.h"
#include "es_rust_inputs.h"

class Window;

// A button that does one thing when it is pressed, and another one when it is held (pad_config.rs)
class MultiStateInput
{
public:
	MultiStateInput(const std::string& buttonName);

	bool isShortPressed(InputConfig* config, Input input);
	bool isLongPressed(int deltaTime);

private:
	std::string mButtonName;
	EsHeldButton mHeld = { 0, false };
};
