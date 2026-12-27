#include "views/ViewController.h"

#include "animations/Animation.h"
#include "animations/LambdaAnimation.h"
#include "animations/LaunchAnimation.h"
#include "animations/MoveCameraAnimation.h"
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
	if (mLockInput)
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

void ViewController::update(int deltaTime)
{
	mSize = Vector2f(Renderer::getScreenWidth(), Renderer::getScreenHeight());

	if (mCurrentView)
		mCurrentView->update(deltaTime);

	updateSelf(deltaTime);

	if (mDeferPlayViewTransitionTo != nullptr)
	{
		if (mCurrentView)
			mCurrentView->onHide();

		mCurrentView = mDeferPlayViewTransitionTo;
		mDeferPlayViewTransitionTo = nullptr;

		playViewTransition(false);
	}
}

void ViewController::render(const Transform4x4f& parentTrans)
{
	Transform4x4f trans = mCamera * parentTrans;
	Transform4x4f transInverse;
	transInverse.invert(trans);

	// camera position, position + size
	Vector3f viewStart = transInverse.translation();
	Vector3f viewEnd = transInverse * Vector3f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight(), 0);

	if (!isAnimationPlaying(0) && mCurrentView != nullptr)
	{
		mCurrentView->render(trans);
	}
	else
	{
		// draw systemview
		getSystemListView()->render(trans);

		// draw gamelists
		for (auto it = mGameListViews.cbegin(); it != mGameListViews.cend(); it++)
		{
			// clipping
			Vector3f guiStart = it->second->getPosition();
			Vector3f guiEnd = it->second->getPosition() + Vector3f(it->second->getSize().x(), it->second->getSize().y(), 0);

			//	if (guiEnd.x() >= viewStart.x() && guiEnd.y() >= viewStart.y() && guiStart.x() <= viewEnd.x() && guiStart.y() <= viewEnd.y())
			if (guiEnd.x() > viewStart.x() && guiEnd.y() > viewStart.y() && guiStart.x() < viewEnd.x() && guiStart.y() < viewEnd.y())
				it->second->render(trans);
		}
	}

	// the help bar is outside the camera, so it fades out instead of zooming with the view at launch
	if (mWindow->peekGui() == this)
		mWindow->renderHelpPromptsEarly(parentTrans, mLockInput ? (unsigned char)((1.0f - sqrtf(mFadeOpacity)) * 255) : 255);

	// fade out
	if (mFadeOpacity)
	{
		if (!Settings::getInstance()->getBool("HideWindow") && mLockInput)   // We're launching a game
			mWindow->renderSplashScreen(mFadeOpacity, false);
		else
		{
			unsigned int fadeColor = 0x00000000u | (unsigned char)(mFadeOpacity * 255);
			Renderer::setMatrix(parentTrans);
			Renderer::drawRect(0.0f, 0.0f, Renderer::getScreenWidth(), Renderer::getScreenHeight(), fadeColor, fadeColor);
		}
	}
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

	Transform4x4f trans = mCamera * parentTransform;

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
