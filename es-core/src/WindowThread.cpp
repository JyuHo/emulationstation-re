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

extern std::mutex mNotificationMessagesLock;

void Window::unregisterPostedFunctions(void* data)
{
	if (data == nullptr)
		return;

	for (auto it = mFunctions.cbegin(); it != mFunctions.cend();)
	{
		if ((*it).container == data)
			it = mFunctions.erase(it);
		else
			it++;
	}
}

void Window::postToUiThread(const std::function<void()>& func, void* data)
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	PostedFunction pf;
	pf.func = func;
	pf.container = data;
	mFunctions.push_back(pf);
	if (mSleeping || !PowerSaver::getState())
	{
		mSleeping = false;
		mTimeSinceLastInput = 0;
	}

	// In power saver standby the main loop blocks in SDL_WaitEventTimeout
	// until the screensaver timeout: wake it, or the function waits for input.
	PowerSaver::pushRefreshEvent();
}

void Window::processPostedFunctions()
{
	std::vector<PostedFunction> functions;

	mNotificationMessagesLock.lock();

	functions.reserve(mFunctions.size());
	for (const auto& func : mFunctions)
		functions.push_back(func);

	mFunctions.clear();

	mNotificationMessagesLock.unlock();

	for (const auto& func : functions)
		TRYCATCH("processPostedFunction", func.func())
}
