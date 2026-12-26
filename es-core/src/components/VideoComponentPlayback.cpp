#include "components/VideoComponent.h"

#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "PowerSaver.h"
#include "ThemeData.h"
#include "Window.h"
#include "Paths.h"
#include <SDL3/SDL_timer.h>
#include "LocaleES.h"

unsigned VideoComponent::getStartDelay() const
{
	return PowerSaver::getMode() == PowerSaver::INSTANT ? 0 : mConfig.startDelay;
}

void VideoComponent::handleStartDelay()
{
	if (!es_video_is_due(&mPlayback, SDL_GetTicks()))
		return;

	startVideo();
	es_video_settle(&mPlayback);
}

void VideoComponent::onVideoStarted()
{
	es_video_started(&mPlayback, getStartDelay() != 0);
}

void VideoComponent::handleLooping()
{
}

void VideoComponent::startVideoWithDelay()
{
	const EsVideoStart start = es_video_start(&mPlayback, getStartDelay(), SDL_GetTicks());
	if (start == ES_VIDEO_ALREADY_ASKED)
		return;

	// Set the video that we are going to be playing so we don't attempt to restart it
	mPlayingVideoPath = mVideoPath;

	if (start == ES_VIDEO_NOW)
	{
		startVideo();
		es_video_settle(&mPlayback);
	}
}

void VideoComponent::update(int deltaTime)
{
	manageState();
	es_video_advance(&mPlayback, deltaTime);

	GuiComponent::update(deltaTime);
}

void VideoComponent::manageState()
{
	// We will only show if the component is on display and the screensaver
	// is not active
	const bool isOnScreen = isShowing() && !mScreensaverActive && mVisible;
	const EsVideoView view = {
		.isShown = isOnScreen && mIsTopWindow && mEnabled,
		.isOnlyCovered = isOnScreen,
		.isNew = mVideoPath != mPlayingVideoPath,
	};

	const EsVideoInterruption interruption = es_video_interruption(&mPlayback, &view);
	if (interruption == ES_VIDEO_PAUSE)
		pauseVideo();
	else if (interruption == ES_VIDEO_STOP)
		stopVideo();

	// If we are on display then see if we should start the video
	if (!mPlayback.isPlaying && view.isShown && !mVideoPath.empty())
	{
		if (isPaused())
			resumeVideo();
		else
			startVideoWithDelay();
	}
}
