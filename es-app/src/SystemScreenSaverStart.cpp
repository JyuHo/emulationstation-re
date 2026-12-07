// Start and stop of the screensaver: the behavior setting chooses a video, a slideshow, a plain
// black or dim screen, or the suspend action; stopping restores the audio and tells the scripting
// listeners what the view is showing again.
#include "SystemScreenSaver.h"
#include "SystemScreenSaverInternal.h"

#include "FileData.h"
#include "Log.h"
#include "PowerSaver.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "views/ViewController.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/VideoVlcComponent.h"
#include "math/Vector2i.h"
#include "utils/FileSystemUtil.h"
#include "utils/Randomizer.h"
#include "views/gamelist/IGameListView.h"

#include <algorithm>
#include <string>
#include <unordered_set>
#include <vector>

#include "AudioManager.h"
#include "ApiSystem.h"
#include "Sound.h"
// The behavior setting decides what starts: "random video" or "slideshow" build the matching
// component from a random game (or from the custom folder), "suspend" asks the platform, and any
// other value keeps the plain black or dim screen. The stop that runs first saves the current game
// so that the scripting event knows what was selected, and the audio is released only when the
// screensaver really starts, not when a video swaps to the next one. A behavior that cannot be
// honored (no suspend support, no media found) falls back to the static screen instead of failing.
void SystemScreenSaver::startScreenSaver()
{
	std::string screensaver_behavior = Settings::getInstance()->getString("ScreenSaverBehavior");

	bool loadingNext = mLoadingNext;

	if (mState == STATE_INACTIVE)
		Scripting::fireEvent("screensaver-start", screensaver_behavior);

	stopScreenSaver();

	if (screensaver_behavior == "suspend")
	{
		if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::SUSPEND))
		{
			ApiSystem::getInstance()->suspend();

			mLoadingNext = false;
			mWindow->cancelScreenSaver();
			return;
		}
		else
			screensaver_behavior = "black";
	}

	if (!loadingNext && Settings::getInstance()->getBool("StopMusicOnScreenSaver"))   //(Settings::getInstance()->getBool("VideoAudio") && !Settings::getInstance()->getBool("ScreenSaverVideoMute")))
		AudioManager::getInstance()->deinit();

	if (screensaver_behavior == "random video")
	{
		mVideoChangeTime = Settings::getInstance()->getInt("ScreenSaverSwapVideoTimeout");

		// Configure to fade out the windows, Skip Fading if Instant mode
		mState = PowerSaver::getMode() == PowerSaver::INSTANT
		    ? STATE_SCREENSAVER_ACTIVE
		    : STATE_FADE_OUT_WINDOW;

		if (mState == STATE_FADE_OUT_WINDOW)
		{
			mState = STATE_FADE_IN_VIDEO;
			mOpacity = 1.0f;
		}
		else
			mOpacity = 0.0f;

		std::string path;
		if (Settings::getInstance()->getBool("SlideshowScreenSaverCustomVideoSource"))
		{
			path = pickRandomCustomImage(true);
			// Custom images are not tied to the game list
			mCurrentGame = nullptr;
		}
		else
		{
			// Load a random video
			path = pickRandomGameMedia(true);

			int retry = 10;
			while (retry > 0 && !Utils::FileSystem::exists(path))
			{
				retry--;
				path = pickRandomGameMedia(true);
			}
		}

		if (!path.empty() && Utils::FileSystem::exists(path))
		{
			LOG(LogDebug) << "VideoScreenSaver::startScreenSaver " << path.c_str() << " (remaining: " << countGameListNodes(true) << ")";

			mVideoScreensaver = std::make_shared<VideoScreenSaver>(mWindow, this);
			mVideoScreensaver->setGame(mCurrentGame);
			mVideoScreensaver->setVideo(path);

			if (mCurrentGame)
				Scripting::fireEvent("game-selected", mCurrentGame->getSystem()->getName(), mCurrentGame->getPath(), mCurrentGame->getName());

			PowerSaver::runningScreenSaver(true);
			mTimer = 0;
			return;
		}
	}
	else if (screensaver_behavior == "slideshow")
	{
		mVideoChangeTime = Settings::getInstance()->getInt("ScreenSaverSwapImageTimeout");

		// Configure to fade out the windows, Skip Fading if Instant mode
		mState = PowerSaver::getMode() == PowerSaver::INSTANT
		    ? STATE_SCREENSAVER_ACTIVE
		    : STATE_FADE_OUT_WINDOW;

		if (mState == STATE_FADE_OUT_WINDOW)
		{
			mState = STATE_FADE_IN_VIDEO;
			mOpacity = 1.0f;
		}
		else
			mOpacity = 0.0f;

		// Load a random image
		std::string path;
		if (Settings::getInstance()->getBool("SlideshowScreenSaverCustomImageSource"))
		{
			path = pickRandomCustomImage();
			// Custom images are not tied to the game list
			mCurrentGame = nullptr;
		}
		else
			path = pickRandomGameMedia();

		if (!path.empty() && Utils::FileSystem::exists(path))
		{
			LOG(LogDebug) << "ImageScreenSaver::startScreenSaver " << path.c_str() << " (remaining: " << countGameListNodes(false) << ")";

			mImageScreensaver = std::make_shared<ImageScreenSaver>(mWindow);
			mImageScreensaver->setGame(mCurrentGame);
			mImageScreensaver->setImage(path);

			if (mCurrentGame)
				Scripting::fireEvent("game-selected", mCurrentGame->getSystem()->getName(), mCurrentGame->getPath(), mCurrentGame->getName());

			PowerSaver::runningScreenSaver(true);
			mTimer = 0;
			return;
		}
	}

	// No videos. Just use a standard screensaver
	mState = STATE_SCREENSAVER_ACTIVE;
	mCurrentGame = nullptr;
}

void SystemScreenSaver::stopScreenSaver()
{
	bool isExitingScreenSaver = !mLoadingNext;

	if (mLoadingNext)
		mFadingImageScreensaver = mImageScreensaver;
	else
		mFadingImageScreensaver = nullptr;

	// so that we stop the background audio next time, unless we're restarting the screensaver
	mLoadingNext = false;

	mVideoScreensaver = nullptr;
	mImageScreensaver = nullptr;

	if (isExitingScreenSaver && mState != STATE_INACTIVE)
	{
		Scripting::fireEvent("screensaver-stop");

		// the screensaver fired game-selected for its own games, so tell the listeners what is selected again
		auto state = ViewController::get()->getState();
		if (state.viewing == ViewController::GAME_LIST)
		{
			auto view = ViewController::get()->getGameListView(state.getSystem(), false);
			FileData* cursor = view ? view->getCursor() : nullptr;
			if (cursor != nullptr)
				Scripting::fireEvent("game-selected", cursor->getSourceFileData()->getSystem()->getName(), cursor->getPath(), cursor->getName());
		}
		else if (state.viewing == ViewController::SYSTEM_SELECT)
			Scripting::fireEvent("system-selected", ViewController::get()->getSelectedSystem()->getName());
	}

	// we need this to loop through different videos
	mState = STATE_INACTIVE;
	PowerSaver::runningScreenSaver(false);

	// Exiting screen saver -> Restore sound
	if (isExitingScreenSaver && Settings::getInstance()->getBool("StopMusicOnScreenSaver"))   // isVideoScreenSaver && Settings::getInstance()->getBool("VideoAudio") && !Settings::getInstance()->getBool("ScreenSaverVideoMute"))
	{
		AudioManager::getInstance()->init();

		if (Settings::getInstance()->getBool("audio.bgmusic"))
		{
			if (ViewController::get()->getState().viewing == ViewController::GAME_LIST || ViewController::get()->getState().viewing == ViewController::SYSTEM_SELECT)
				AudioManager::getInstance()->changePlaylist(ViewController::get()->getState().getSystem()->getTheme(), true);
			else
				AudioManager::getInstance()->playRandomMusic();
		}
	}
}
