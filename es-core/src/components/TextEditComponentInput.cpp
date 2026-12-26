#include "components/TextEditComponent.h"

#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "utils/RustText.h"
#include "Window.h"

namespace
{
	EsFieldKey keyOf(int id)
	{
		switch (id)
		{
		case SDLK_RETURN:
			return EsFieldKey::Return;
		case SDLK_ESCAPE:
			return EsFieldKey::Escape;
		case SDLK_HOME:
			return EsFieldKey::Home;
		case SDLK_END:
			return EsFieldKey::End;
		case SDLK_DELETE:
			return EsFieldKey::Delete;
		default:
			return EsFieldKey::Other;
		}
	}

	// The arrows of a keyboard, whatever they are mapped to: its letters are typed
	EsFieldPress pressOf(InputConfig* config, Input input)
	{
		const bool isKeyboard = config->getDeviceId() == DEVICE_KEYBOARD;
		const auto isArrow = [&](const char* name, SDL_Keycode key)
		{ return isKeyboard ? input.id == (int)key : config->isMappedLike(name, input); };

		EsFieldPress press = {};
		press.isKeyboard = isKeyboard;
		press.isDown = input.value != 0;
		press.isOk = config->isMappedTo(BUTTON_OK, input);
		press.isVertical = isArrow("up", SDLK_UP) || isArrow("down", SDLK_DOWN);
		press.side = isArrow("left", SDLK_LEFT) ? -1 : (isArrow("right", SDLK_RIGHT) ? 1 : 0);
		press.key = isKeyboard ? keyOf(input.id) : EsFieldKey::Other;
		return press;
	}
}   // namespace

void TextEditComponent::textInput(const char* text)
{
	es_field_type(state(), Utils::RustText::view(text));
	onTextChanged();
	placeCursor(true);
}

bool TextEditComponent::hasAnyKeyPressed()
{
	bool anyKeyPressed = false;

	int numKeys;
	const bool* keys = SDL_GetKeyboardState(&numKeys);
	for (int i = 0; i < numKeys && !anyKeyPressed; i++)
		anyKeyPressed |= keys[i];

	return anyKeyPressed;
}

void TextEditComponent::startEditing()
{
	if (isEditing())
		return;

	// Defer if a key is pressed to avoid repeat behaviour if a TextEditComponent is opened with a keypress
	const bool isWaiting = hasAnyKeyPressed();
	if (!isWaiting)
		SDL_StartTextInput(Renderer::getSDLWindow());

	es_field_edit(state(), true, isWaiting);
	updateHelpPrompts();
}

void TextEditComponent::stopEditing()
{
	if (!isEditing())
		return;

	SDL_StopTextInput(Renderer::getSDLWindow());
	es_field_edit(state(), false, false);
	updateHelpPrompts();
}

bool TextEditComponent::input(InputConfig* config, Input input)
{
	const EsFieldReply reply = es_field_press(state(), pressOf(config, input));

	if (reply.change == EsFieldChange::Text)
		onTextChanged();
	if (reply.change != EsFieldChange::Nothing)
		placeCursor(true);
	if (reply.change == EsFieldChange::Erase)
		textInput("\b");

	if (reply.editing == EsFieldEditing::Start)
		startEditing();
	else if (reply.editing == EsFieldEditing::Stop)
		stopEditing();

	return reply.isUsed;
}
