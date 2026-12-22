// Keyboard shortcuts that work on every screen, handled before the GUI sees the key
#include "Window.h"

#include "InputConfig.h"
#include "Settings.h"
#include "renderers/Renderer.h"

bool Window::keyboardShortcut(InputConfig* config, Input input)
{
	if (config->getDeviceId() != DEVICE_KEYBOARD)
		return false;

	// Alt+Enter toggles fullscreen: the key never reaches the GUI, where it would be the OK button
	if (input.id == SDLK_RETURN && (SDL_GetModState() & SDL_KMOD_ALT))
	{
		if (input.value)
			Renderer::toggleFullScreen();

		return true;
	}

	if (!input.value)
		return false;

	if (input.id == SDLK_F9)
	{
		Settings::setDrawFramerate(!Settings::DrawFramerate());
		return true;
	}

	if (!(SDL_GetModState() & SDL_KMOD_LCTRL))
		return false;

	// Ctrl+G: debug grid, Ctrl+T: text debug view, Ctrl+I: image debug view, Ctrl+M: mouse debug
	static const struct
	{
		int key;
		bool (*get)();
		bool (*set)(bool);
	} DEBUG_VIEWS[] = {
		{ SDLK_G, Settings::DebugGrid, Settings::setDebugGrid },
		{ SDLK_T, Settings::DebugText, Settings::setDebugText },
		{ SDLK_I, Settings::DebugImage, Settings::setDebugImage },
		{ SDLK_M, Settings::DebugMouse, Settings::setDebugMouse },
	};

	for (auto& view : DEBUG_VIEWS)
	{
		if (input.id == view.key)
		{
			view.set(!view.get());
			return true;
		}
	}

	return false;
}
