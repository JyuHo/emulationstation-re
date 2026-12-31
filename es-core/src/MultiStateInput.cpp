#include "MultiStateInput.h"
#include "Window.h"
#include "es_rust_core_input.h"
#include "utils/RustText.h"

MultiStateInput::MultiStateInput(const std::string& buttonName)
    : mButtonName(buttonName)
{
}

bool MultiStateInput::isShortPressed(InputConfig* config, Input input)
{
	using Utils::RustText::text;
	using Utils::RustText::view;
	const std::string buttonName = text(es_core_multi_state_button_name(view(mButtonName), view(BUTTON_OK), view(BUTTON_BACK)));

	return es_held_button_input(&mHeld, config->isMappedTo(buttonName, input), input.value != 0);
}

bool MultiStateInput::isLongPressed(int deltaTime)
{
	return es_held_button_wait(&mHeld, deltaTime);
}
