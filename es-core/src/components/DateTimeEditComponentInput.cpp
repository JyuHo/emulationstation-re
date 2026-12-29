#include "components/DateTimeEditComponent.h"

#include "es_rust_date_time.h"
#include "resources/Font.h"

EsDateTimeOps dateTimeOperations(Font* font);

// Keyboard/gamepad editing for the date field. The keys are turned into the
// actions the Rust state knows; it changes the selected field, moves it between
// the date components, toggles editing, restores the value from before the edit
// and clamps the date. Relative mode is read-only.
bool DateTimeEditComponent::input(InputConfig* config, Input input)
{
	if (input.value == 0)
		return false;

	EsDateTimeAction action = ES_DATE_TIME_ACTION_NONE;
	if (config->isMappedTo(BUTTON_OK, input))
		action = ES_DATE_TIME_ACTION_OK;
	else if (config->isMappedTo(BUTTON_BACK, input))
		action = ES_DATE_TIME_ACTION_BACK;
	else if (config->isMappedLike("up", input) || config->isMappedTo("pageup", input))
		action = ES_DATE_TIME_ACTION_UP;
	else if (config->isMappedLike("down", input) || config->isMappedTo("pagedown", input))
		action = ES_DATE_TIME_ACTION_DOWN;
	else if (config->isMappedLike("right", input))
		action = ES_DATE_TIME_ACTION_RIGHT;
	else if (config->isMappedLike("left", input))
		action = ES_DATE_TIME_ACTION_LEFT;

	if (action != ES_DATE_TIME_ACTION_NONE)
	{
		EsDateTimeOps ops = dateTimeOperations(nullptr);
		EsDateTimeEditInput result = {};
		es_date_time_edit_input(mState, action, &ops, &result);
		if (result.handled)
		{
			if (result.updateText)
				updateTextCache();
			return true;
		}
	}

	return GuiComponent::input(config, input);
}
