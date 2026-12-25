// Keyboard shortcuts that work on every screen, handled before the GUI sees the key
#include "Window.h"

#include "InputConfig.h"
#include "Settings.h"
#include "renderers/Renderer.h"
#include "es_rust_window.h"

bool Window::keyboardShortcut(InputConfig* config, Input input)
{
	if (config->getDeviceId() != DEVICE_KEYBOARD)
		return false;

	// Alt+Enter, F9 and the Ctrl debug views. The other keys go to the GUI
	const SDL_Keymod modifiers = SDL_GetModState();
	switch (es_window_shortcut(input.id, input.value != 0, modifiers & SDL_KMOD_ALT, modifiers & SDL_KMOD_LCTRL))
	{
	case ES_SHORTCUT_NONE:
		return false;
	case ES_SHORTCUT_DONE:
		break;
	case ES_SHORTCUT_FULL_SCREEN:
		Renderer::toggleFullScreen();
		break;
	case ES_SHORTCUT_FRAME_RATE:
		Settings::setDrawFramerate(!Settings::DrawFramerate());
		break;
	case ES_SHORTCUT_GRID:
		Settings::setDebugGrid(!Settings::DebugGrid());
		break;
	case ES_SHORTCUT_TEXT:
		Settings::setDebugText(!Settings::DebugText());
		break;
	case ES_SHORTCUT_IMAGE:
		Settings::setDebugImage(!Settings::DebugImage());
		break;
	case ES_SHORTCUT_MOUSE:
		Settings::setDebugMouse(!Settings::DebugMouse());
		break;
	}

	return true;
}
