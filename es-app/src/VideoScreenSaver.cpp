// Video screensaver: one video played over the black background, with the game labels fading in at
// the start and out before the video ends, and the next video requested when it ends.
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

#include "renderers/Renderer.h"

#define SUBTITLE_DURATION 4000
#define SUBTITLE_FADE 150
VideoScreenSaver::VideoScreenSaver(Window* window, SystemScreenSaver* systemScreenSaver)
    : GameScreenSaverBase(window)
{
	mSystemScreenSaver = systemScreenSaver;
	mVideo = nullptr;
	mTime = 0;
	mFade = 1.0;
}

VideoScreenSaver::~VideoScreenSaver()
{
	if (mVideo != nullptr)
		delete mVideo;
}

void VideoScreenSaver::setVideo(const std::string path)   // NOLINT(performance-unnecessary-value-param)
{
	if (mVideo == nullptr)
	{
		mVideo = new VideoVlcComponent(mWindow);

		mVideo->setRoundCorners(0);
		mVideo->topWindow(true);
		mVideo->setOrigin(0.5f, 0.5f);

		mVideo->setPosition(mViewport.x + mViewport.w / 2.0f, mViewport.y + mViewport.h / 2.0f);

		if (Settings::getInstance()->getBool("StretchVideoOnScreenSaver"))
			mVideo->setMinSize((float)mViewport.w, (float)mViewport.h);
		else
			mVideo->setMaxSize((float)mViewport.w, (float)mViewport.h);

		mVideo->setVideo(path);
		mVideo->setScreensaverMode(true);
		mVideo->onShow();

		if (mSystemScreenSaver != nullptr)
		{
			mVideo->setOnVideoEnded([&]()
			    { 				
				auto ss = mSystemScreenSaver;
				mWindow->postToUiThread([ss]() { ss->nextVideo(); });
				return false; });
		}
	}

	mFade = 1.0;
	mTime = 0;
	mVideo->setVideo(path);
}

#define SUBTITLE_DURATION 4000
#define SUBTITLE_FADE 150

// The video is drawn inside the viewport; the game labels only appear for the "start & end" game
// info setting, where mFade rises at the start and falls before the video ends. The decoration,
// date and time stay visible for the whole video.
void VideoScreenSaver::render(const Transform4x4f& transform)
{
	if (mVideo)
	{
		mVideo->setOpacity(mOpacity);

		Renderer::pushClipRect(Vector2i(mViewport.x, mViewport.y), Vector2i(mViewport.w, mViewport.h));
		mVideo->render(transform);
		Renderer::popClipRect();
	}

	if (Settings::getInstance()->getString("ScreenSaverGameInfo") != "never")
	{
		if (mMarquee && mFade != 0)
		{
			mMarquee->setOpacity(mOpacity * mFade);
			mMarquee->render(transform);
		}
		else if (mLabelGame && mFade != 0)
		{
			mLabelGame->setOpacity(mOpacity * mFade);
			mLabelGame->render(transform);
		}

		if (mDecoration == nullptr || Settings::getInstance()->getString("ScreenSaverDecorations") != "systems")
			if (mLabelSystem && mFade != 0)
			{
				mLabelSystem->setOpacity(mOpacity * mFade);
				mLabelSystem->render(transform);
			}
	}

	if (mDecoration)
	{
		mDecoration->setOpacity(mOpacity);
		mDecoration->render(transform);
	}

	if (mLabelDate)
	{
		mLabelDate->setOpacity(255);
		mLabelDate->render(transform);
	}

	if (mLabelTime)
	{
		mLabelTime->setOpacity(255);
		mLabelTime->render(transform);
	}

	if (Settings::DebugImage())
		Renderer::drawRect(mViewport.x, mViewport.y, mViewport.w, mViewport.h, 0xFFFF0090, 0xFFFF0090);
}

void VideoScreenSaver::update(int deltaTime)
{
	GameScreenSaverBase::update(deltaTime);

	if (mVideo)
	{
		if (Settings::getInstance()->getString("ScreenSaverGameInfo") == "start & end")
		{
			int duration = SUBTITLE_DURATION;
			int end = Settings::getInstance()->getInt("ScreenSaverSwapVideoTimeout") - duration;

			if (mTime >= duration - SUBTITLE_FADE && mTime < duration)
			{
				mFade -= (float)deltaTime / SUBTITLE_FADE;
				if (mFade < 0)
					mFade = 0;
			}
			else if (mTime >= end - SUBTITLE_FADE && mTime < end)
			{
				mFade += (float)deltaTime / SUBTITLE_FADE;
				if (mFade > 1)
					mFade = 1;
			}
			else if (mTime > duration && mTime < end - SUBTITLE_FADE)
				mFade = 0;
		}

		mTime += deltaTime;
		mVideo->update(deltaTime);
	}
}
