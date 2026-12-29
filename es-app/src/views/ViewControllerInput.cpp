#include "views/ViewController.h"

#include "guis/GuiMenu.h"
#include "views/gamelist/DetailedGameListView.h"
#include "views/gamelist/IGameListView.h"
#include "views/gamelist/GridGameListView.h"
#include "views/gamelist/VideoGameListView.h"
#include "views/gamelist/CarouselGameListView.h"
#include "views/SystemView.h"
#include "views/UIModeController.h"
#include "FileFilterIndex.h"
#include "Log.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiDetectDevice.h"
#include "SystemConf.h"
#include "AudioManager.h"
#include "FileSorts.h"
#include "CollectionSystemManager.h"
#include "guis/GuiImageViewer.h"
#include "guis/GuiRommDownload.h"
#include "guis/GuiRommSaves.h"
#include "guis/GuiRommBios.h"
#include "romm/RommBios.h"
#include "romm/RommCatalog.h"
#include "romm/RommSaves.h"
#include "ApiSystem.h"
#include "guis/GuiMsgBox.h"
#include "utils/ThreadPool.h"
#include <SDL3/SDL_timer.h>
#include "TextToSpeech.h"
#include "VolumeControl.h"
#include "guis/GuiNetPlay.h"
#include "Gamelist.h"
#include "resources/ResourceManager.h"

void ViewController::changeVolume(int increment)
{
	int newVal = VolumeControl::getInstance()->getVolume() + increment;
	if (newVal > 100)
		newVal = 100;
	if (newVal < 0)
		newVal = 0;

	VolumeControl::getInstance()->setVolume(newVal);
	SystemConf::getInstance()->set("audio.volume", std::to_string(VolumeControl::getInstance()->getVolume()));
}

bool ViewController::input(InputConfig* config, Input input)
{
	if (mSeen.isLocked)
		return true;

	// If we receive a button pressure for a non configured joystick, suggest the joystick configuration
	if (!config->isConfigured() && input.value != 0 && (config->getDeviceId() == DEVICE_KEYBOARD || input.type == TYPE_BUTTON || input.type == TYPE_HAT))
	{
		mWindow->pushGui(new GuiDetectDevice(mWindow, false, nullptr));
		return true;
	}

	if (config->getDeviceId() == DEVICE_KEYBOARD && input.value && input.id == SDLK_F5)
	{
		mWindow->render();

		FileSorts::reset();
		ResourceManager::getInstance()->unloadAll();
		ResourceManager::getInstance()->reloadAll();

		ViewController::get()->reloadAll(mWindow);
		mWindow->closeSplashScreen();
		return true;
	}

	if (config->getDeviceId() == DEVICE_KEYBOARD && input.value && input.id == SDLK_F3)
	{
		Settings::getInstance()->setBool("TTS", TextToSpeech::getInstance()->toogle());
		Settings::getInstance()->saveFile();
	}

	// open menu
	if (config->isMappedTo("start", input) && input.value != 0)
	{
		// open menu
		mWindow->pushGui(new GuiMenu(mWindow));
		return true;
	}

	// Next song
	if (((mState.viewing != GAME_LIST && config->isMappedTo("l3", input)) || config->isMappedTo("r3", input)) && input.value != 0)
	{
		AudioManager::getInstance()->playRandomMusic(false);
		return true;
	}

	if (Settings::getInstance()->getBool("RightStickVolume"))
	{
		if (config->isMappedTo("joystick2up", input) && input.value != 0)
		{
			changeVolume(5);
			return true;
		}

		if (config->isMappedTo("joystick2up", input, true) && input.value != 0)
		{
			changeVolume(-5);
			return true;
		}
	}

	//	if(UIModeController::getInstance()->listen(config, input))	// check if UI mode has changed due to passphrase completion
	//		return true;

	if (mCurrentView)
		return mCurrentView->input(config, input);

	return false;
}

std::vector<HelpPrompt> ViewController::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	if (!mCurrentView)
		return prompts;

	prompts = mCurrentView->getHelpPrompts();

	if (!UIModeController::getInstance()->isUIModeKid())
		prompts.push_back(HelpPrompt("start", _("MENU"), [&]
		    { mWindow->pushGui(new GuiMenu(mWindow)); }));

	return prompts;
}

HelpStyle ViewController::getHelpStyle()
{
	if (!mCurrentView)
		return GuiComponent::getHelpStyle();

	return mCurrentView->getHelpStyle();
}

bool ViewController::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	bool ret = false;

	Transform4x4f trans = camera() * parentTransform;

	//	Skip ViewController rect

	for (int i = 0; i < (int)getChildCount(); i++)
	{
		auto child = getChild(i);
		if (mCurrentView == nullptr || child != mCurrentView.get())
			ret |= getChild(i)->hitTest(x, y, trans, pResult);
	}

	if (mCurrentView != nullptr)
		mCurrentView->hitTest(x, y, trans, pResult);

	return ret;
}
