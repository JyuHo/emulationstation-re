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
#include "PowerSaver.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include <ctime>
#include <SDL3/SDL_timer.h>
#include "Paths.h"
#include <thread>
#include "../es-app/src/ApiSystem.h"
#include "utils/StringUtil.h"

// Window-level input dispatch.
//
// Global shortcuts (debug grid, text debug view, screensaver wake) are handled
// before the event is forwarded to the active GUI. The device index is used to
// distinguish the first player from additional controllers.
void Window::input(InputConfig* config, Input input)
{
	if (config == nullptr)
		return;

	if (config->getDeviceIndex() >= 0 && Settings::getInstance()->getBool("FirstJoystickOnly"))
	{
		// Find first player controller info
		auto playerDevices = InputManager::getInstance()->lastKnownPlayersDeviceIndexes();
		auto playerDevice = playerDevices.find(0);
		if (playerDevice != playerDevices.cend())
		{
			if (config->getDeviceIndex() != playerDevice->second.index)
				return;
		}
		else if (config->getDeviceIndex() > 0)   // Not found ? Use SDL device index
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

	if (config->getDeviceId() == DEVICE_KEYBOARD && input.value && input.id == SDLK_G && SDL_GetModState() & SDL_KMOD_LCTRL)   // && Settings::getInstance()->getBool("Debug"))
	{
		// toggle debug grid with Ctrl-G
		Settings::setDebugGrid(!Settings::DebugGrid());
	}
	else if (config->getDeviceId() == DEVICE_KEYBOARD && input.value && input.id == SDLK_T && SDL_GetModState() & SDL_KMOD_LCTRL)   // && Settings::getInstance()->getBool("Debug"))
	{
		// toggle TextComponent debug view with Ctrl-T
		Settings::setDebugText(!Settings::DebugText());
	}
	else if (config->getDeviceId() == DEVICE_KEYBOARD && input.value && input.id == SDLK_I && SDL_GetModState() & SDL_KMOD_LCTRL)   // && Settings::getInstance()->getBool("Debug"))
	{
		// toggle TextComponent debug view with Ctrl-I
		Settings::setDebugImage(!Settings::DebugImage());
	}
	else if (config->getDeviceId() == DEVICE_KEYBOARD && input.value && input.id == SDLK_M && SDL_GetModState() & SDL_KMOD_LCTRL)   // && Settings::getInstance()->getBool("Debug"))
	{
		// toggle TextComponent debug view with Ctrl-I
		Settings::setDebugMouse(!Settings::DebugMouse());
	}
	else
	{
		if (mControllerActivity != nullptr)
			mControllerActivity->input(config, input);

		if (peekGui())
			peekGui()->input(config, input);   // this is where the majority of inputs will be consumed: the GuiComponent Stack
	}
}

// Notification messages
