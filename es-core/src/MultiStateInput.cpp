#include "MultiStateInput.h"
#include "Window.h"

MultiStateInput::MultiStateInput(const std::string& buttonName)
    : mButtonName(buttonName)
{
}

bool MultiStateInput::isShortPressed(InputConfig* config, Input input)
{
	auto buttonName = mButtonName;
	if (buttonName == "OK")
		buttonName = BUTTON_OK;
	else if (buttonName == "BACK")
		buttonName = BUTTON_BACK;

	return es_held_button_input(&mHeld, config->isMappedTo(buttonName, input), input.value != 0);
}

bool MultiStateInput::isLongPressed(int deltaTime)
{
	return es_held_button_wait(&mHeld, deltaTime);
}
