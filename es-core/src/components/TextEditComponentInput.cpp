#include "components/TextEditComponent.h"

#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "utils/StringUtil.h"
#include "LocaleES.h"
#include "Window.h"

#define CURSOR_REPEAT_START_DELAY 500
#define CURSOR_REPEAT_SPEED 28

void TextEditComponent::textInput(const char* text)
{
	if (mEditing)
	{
		mCursorRepeatDir = 0;
		if (text[0] == '\b')
		{
			if (mCursor > 0)
			{
				size_t newCursor = Utils::String::prevCursor(mText, mCursor);
				mText.erase(mText.begin() + newCursor, mText.begin() + mCursor);
				mCursor = (unsigned int)newCursor;
			}
		}
		else if (mCursor > 2 && Utils::String::isKorean(text) && Utils::String::isKorean(mText.substr(mCursor - 3, 3).c_str()))
		{
			Utils::String::koreanTextInput(text, mText, mCursor);
		}
		else
		{
			mText.insert(mCursor, text);
			size_t newCursor = Utils::String::nextCursor(mText, mCursor);
			mCursor = (unsigned int)newCursor;
		}
	}

	onTextChanged();
	onCursorChanged();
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
	if (mEditing)
		return;

	if (hasAnyKeyPressed())
	{
		// Defer if a key is pressed to avoid repeat behaviour if a TextEditComponent is opened with a keypress
		mDeferTextInputStart = true;
	}
	else
	{
		mDeferTextInputStart = false;
		SDL_StartTextInput(Renderer::getSDLWindow());
	}

	mEditing = true;
	updateHelpPrompts();
}

void TextEditComponent::stopEditing()
{
	if (!mEditing)
		return;

	SDL_StopTextInput(Renderer::getSDLWindow());
	mEditing = false;
	mDeferTextInputStart = false;
	updateHelpPrompts();
}

bool TextEditComponent::input(InputConfig* config, Input input)
{
	bool const cursor_left = (config->getDeviceId() != DEVICE_KEYBOARD && config->isMappedLike("left", input)) ||
	    (config->getDeviceId() == DEVICE_KEYBOARD && input.id == SDLK_LEFT);
	bool const cursor_right = (config->getDeviceId() != DEVICE_KEYBOARD && config->isMappedLike("right", input)) ||
	    (config->getDeviceId() == DEVICE_KEYBOARD && input.id == SDLK_RIGHT);

	if (input.value == 0)
	{
		if (cursor_left || cursor_right)
			mCursorRepeatDir = 0;

		return false;
	}

	bool const cursor_up = (config->getDeviceId() != DEVICE_KEYBOARD && config->isMappedLike("up", input)) ||
	    (config->getDeviceId() == DEVICE_KEYBOARD && input.id == SDLK_UP);
	bool const cursor_down = (config->getDeviceId() != DEVICE_KEYBOARD && config->isMappedLike("down", input)) ||
	    (config->getDeviceId() == DEVICE_KEYBOARD && input.id == SDLK_DOWN);

	if (cursor_up || cursor_down)
	{
		if (mEditing)
			stopEditing();

		return false;
	}

	if ((config->isMappedTo(BUTTON_OK, input) || (config->getDeviceId() == DEVICE_KEYBOARD && input.id == SDLK_RETURN)) && mFocused && !mEditing)
	{
		startEditing();
		return true;
	}

	if (mEditing)
	{
		if (config->getDeviceId() == DEVICE_KEYBOARD && input.id == SDLK_RETURN)
		{
			if (isMultiline())
			{
				textInput("\n");
			}
			else
			{
				stopEditing();
				return false;
			}

			return true;
		}

		if ((config->getDeviceId() == DEVICE_KEYBOARD && input.id == SDLK_ESCAPE))   // || (config->getDeviceId() != DEVICE_KEYBOARD && config->isMappedTo(BUTTON_BACK, input)))
		{
			stopEditing();
			return false;
		}

		if (cursor_left || cursor_right)
		{
			mBlinkTime = 0;
			mCursorRepeatDir = cursor_left ? -1 : 1;
			mCursorRepeatTimer = -(CURSOR_REPEAT_START_DELAY - CURSOR_REPEAT_SPEED);
			moveCursor(mCursorRepeatDir);
			return true;
		}
		else if (config->getDeviceId() == DEVICE_KEYBOARD)
		{
			switch (input.id)
			{
			case SDLK_HOME:
				setCursor(0);
				return true;

			case SDLK_END:
				setCursor(std::string::npos);
				return true;

			case SDLK_DELETE:
				if (mCursor < mText.length())
				{
					// Fake as Backspace one char to the right
					moveCursor(1);
					textInput("\b");
				}
				return true;
			}

			// All input on keyboard
			return true;
		}
	}

	return false;
}
