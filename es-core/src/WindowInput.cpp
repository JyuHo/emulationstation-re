#include "Window.h"

#include "InputManager.h"
#include "components/ControllerActivityComponent.h"
#include "es_rust_window_dispatch.h"
#include "utils/RustText.h"

// Window-level input dispatch.
//
// An event goes through three stages before the active GUI sees it:
// - with FirstJoystickOnly, a controller other than the first player's is ignored
//   (the device index tells the first player from additional controllers);
// - an active screensaver consumes it: it wakes up, or with ScreenSaverControls the
//   slideshow and random video modes move on or launch the game shown;
// - the keyboard shortcuts that work on every screen (WindowShortcuts.cpp: Alt+Enter
//   fullscreen, F9 framerate, Ctrl debug views) consume their keys.
// Whatever is left goes to the controller activity indicator and the top GUI.
void Window::input(InputConfig* config, Input input)
{
	if (config == nullptr)
		return;

	// Find first player controller info
	if (es_window_input_filtered(config->getDeviceIndex(), Settings::getInstance()->getBool("FirstJoystickOnly"), nullptr, [](void*) noexcept
	        {
		const auto& playerDevices = InputManager::getInstance()->lastKnownPlayersDeviceIndexes();
		const auto playerDevice = playerDevices.find(0);
		return playerDevice == playerDevices.cend() ? -1 : playerDevice->second.index; }))
		return;

	if (mScreenSaver)
	{
		const EsScreenSaverInput action = es_window_screen_saver_input(&mRest, true, mScreenSaver->isScreenSaverActive(),
		    Settings::getInstance()->getBool("ScreenSaverControls"), Utils::RustText::view(Settings::getInstance()->getString("ScreenSaverBehavior")),
		    config->isMappedLike("right", input), config->isMappedTo("select", input), config->isMappedTo("start", input), input.value != 0, mScreenSaver,
		    [](void* context) noexcept
		    { return static_cast<Window::ScreenSaver*>(context)->getCurrentGame() != nullptr; });
		if (action == ES_SAVER_INPUT_NEXT_VIDEO)
		{
			mScreenSaver->nextVideo();   // handle screensaver control
			return;
		}
		if (action == ES_SAVER_INPUT_CONSUMED)
			return;
		if (action == ES_SAVER_INPUT_LAUNCH)
		{
			// launch game!
			cancelScreenSaver();
			mScreenSaver->launchGame();
			// to force handling the wake up process
			es_window_input_force_sleep(&mRest);
		}
	}

	if (cancelScreenSaver())
		return;

	const EsInputRoute route = es_window_input_route(keyboardShortcut(config, input), mControllerActivity != nullptr, peekGui() != nullptr);
	if (route.controllerActivity && mControllerActivity != nullptr)
		mControllerActivity->input(config, input);

	if (route.gui && peekGui())
		peekGui()->input(config, input);   // this is where the majority of inputs will be consumed: the GuiComponent Stack
}

// Notification messages
