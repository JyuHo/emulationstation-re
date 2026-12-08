#include "components/VideoComponent.h"

#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "PowerSaver.h"
#include "ThemeData.h"
#include "Window.h"
#include "Paths.h"
#include <SDL3/SDL_timer.h>
#include "LocaleES.h"

#define FADE_TIME_MS 400

void VideoComponent::handleStartDelay()
{
	// Only play if any delay has timed out
	if (!mStartDelayed || mIsWaitingForVideoToStart)
		return;

	// Timeout not yet completed
	if (mStartTime > SDL_GetTicks())
		return;

	// Completed
	mStartDelayed = false;
	// Clear the playing flag so startVideo works
	mIsPlaying = false;

	mIsWaitingForVideoToStart = true;

	startVideo();

	if (mIsPlaying)
		mIsWaitingForVideoToStart = false;
}

void VideoComponent::onVideoStarted()
{
	mIsWaitingForVideoToStart = false;

	if (mConfig.startDelay == 0 || PowerSaver::getMode() == PowerSaver::INSTANT)
	{
		mFadeIn = 1.0f;
		mIsPlaying = true;
	}
	else
	{
		mFadeIn = 0.0f;
		mIsPlaying = true;
	}
}

void VideoComponent::handleLooping()
{
}

void VideoComponent::startVideoWithDelay()
{
	// If not playing then either start the video or initiate the delay
	if (mIsPlaying || mStartDelayed || mIsWaitingForVideoToStart)
		return;

	// Set the video that we are going to be playing so we don't attempt to restart it
	mPlayingVideoPath = mVideoPath;

	if (mConfig.startDelay == 0 || PowerSaver::getMode() == PowerSaver::INSTANT)
	{
		// No delay. Just start the video
		mStartDelayed = false;
		mIsPlaying = false;

		mIsWaitingForVideoToStart = true;

		startVideo();

		if (mIsPlaying)
			mIsWaitingForVideoToStart = false;
	}
	else
	{
		// Configure the start delay
		mStartDelayed = true;
		mFadeIn = 0.0f;
		mStartTime = SDL_GetTicks() + mConfig.startDelay;
	}
}

void VideoComponent::update(int deltaTime)
{
	manageState();

	if (mIsPlaying)
	{
		// If the video start is delayed and there is less than the fade time then set the image fade
		// accordingly

		if (mStartDelayed)
		{
			Uint32 ticks = SDL_GetTicks();
			if (mStartTime > ticks)
			{
				Uint32 diff = mStartTime - ticks;
				if (diff < FADE_TIME_MS)
				{
					mFadeIn = (float)diff / (float)FADE_TIME_MS;
					return;
				}
			}
		}

		// If the fade in is less than 1 then increment it
		if (mFadeIn < 1.0f)
		{
			mFadeIn += deltaTime / (float)FADE_TIME_MS;
			if (mFadeIn > 1.0f)
				mFadeIn = 1.0f;
		}
	}

	GuiComponent::update(deltaTime);
}

void VideoComponent::manageState()
{
	if (mIsWaitingForVideoToStart && mIsPlaying)
		mIsWaitingForVideoToStart = false;

	// We will only show if the component is on display and the screensaver
	// is not active
	bool show = isShowing() && !mScreensaverActive && mIsTopWindow && mVisible && mEnabled;
	if (!show)
		mStartDelayed = false;

	// See if we're already playing
	if (mIsPlaying || mIsWaitingForVideoToStart)
	{
		// If we are not on display then stop the video from playing
		if (!show)
		{
			mIsWaitingForVideoToStart = false;
			mStartDelayed = false;

			if ((!mIsTopWindow || !mEnabled) && isShowing() && !mScreensaverActive && mIsPlaying && mVisible)
				pauseVideo();
			else
				stopVideo();
		}
		else
		{
			if (mVideoPath != mPlayingVideoPath)
			{
				// Path changed. Stop the video. We will start it again below because
				// mIsPlaying will be modified by stopVideo to be false
				mStartDelayed = false;
				mIsWaitingForVideoToStart = false;
				stopVideo();
			}
		}
	}
	// Need to recheck variable rather than 'else' because it may be modified above
	if (!mIsPlaying)
	{
		// If we are on display then see if we should start the video
		if (show && !mVideoPath.empty())
		{
			if (isPaused())
				resumeVideo();
			else
				startVideoWithDelay();
		}
	}
}
