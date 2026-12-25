#include "Window.h"

#include "components/HelpComponent.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "InputManager.h"
#include "Log.h"
#include "Scripting.h"
#include <algorithm>
#include <iomanip>
#include "guis/GuiInfoPopup.h"
#include "SystemConf.h"
#include "LocaleES.h"
#include "AudioManager.h"
#include <SDL3/SDL_events.h>
#include "ThemeData.h"
#include <mutex>
#include "components/AsyncNotificationComponent.h"
#include "components/ControllerActivityComponent.h"
#include "components/BatteryIndicatorComponent.h"
#include "guis/GuiMsgBox.h"
#include "components/VolumeInfoComponent.h"
#include "Splash.h"
#include "es_rust_window.h"
#include "PowerSaver.h"
#include "utils/FileSystemUtil.h"
#include <ctime>
#include <SDL3/SDL_timer.h>
#include "Paths.h"
#include <thread>
#include "../es-app/src/ApiSystem.h"
#include "utils/StringUtil.h"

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

	if (config->getDeviceIndex() >= 0 && Settings::getInstance()->getBool("FirstJoystickOnly"))
	{
		// Find first player controller info
		const auto& playerDevices = InputManager::getInstance()->lastKnownPlayersDeviceIndexes();
		const auto playerDevice = playerDevices.find(0);
		if (es_is_other_player(config->getDeviceIndex(), playerDevice == playerDevices.cend() ? -1 : playerDevice->second.index))
			return;
	}

	if (mScreenSaver)
	{
		if (mScreenSaver->isScreenSaverActive() && Settings::getInstance()->getBool("ScreenSaverControls") &&
		    ((Settings::getInstance()->getString("ScreenSaverBehavior") == "slideshow") ||
		        (Settings::getInstance()->getString("ScreenSaverBehavior") == "random video")))
		{
			if (config->isMappedLike("right", input) || config->isMappedTo("select", input))
			{
				if (input.value != 0)   // handle screensaver control
					mScreenSaver->nextVideo();

				mTimeSinceLastInput = 0;
				return;
			}
			else if (config->isMappedTo("start", input) && input.value != 0 && mScreenSaver->getCurrentGame() != nullptr)
			{
				// launch game!
				cancelScreenSaver();
				mScreenSaver->launchGame();
				// to force handling the wake up process
				mSleeping = true;
			}
		}
	}

	if (cancelScreenSaver())
		return;

	if (!keyboardShortcut(config, input))
	{
		if (mControllerActivity != nullptr)
			mControllerActivity->input(config, input);

		if (peekGui())
			peekGui()->input(config, input);   // this is where the majority of inputs will be consumed: the GuiComponent Stack
	}
}

// Notification messages
