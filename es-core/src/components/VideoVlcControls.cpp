#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"

#include "AudioManager.h"
#include "ImageIO.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_timer.h>
#include <vlc/libvlc_version.h>
#include <vlc/vlc.h>

#include <cmath>

void VideoVlcComponent::pauseVideo()
{
	if (!mPlayback.isPlaying && !mPlayback.isWaiting && !mPlayback.isDelayed)   // already idle
		return;

	mPlayback.isPlaying = false;
	mPlayback.isWaiting = false;   // cancel pending start
	mPlayback.isDelayed = false;

	if (mMediaPlayer == nullptr || mMedia == nullptr)
		stopVideo();   // release the media
	else
	{
		libvlc_media_player_pause(mMediaPlayer);   // pause playback

		PowerSaver::resume();
		AudioManager::setVideoPlaying(false);
	}
}

void VideoVlcComponent::resumeVideo()
{
	if (mPlayback.isPlaying)   // already running
		return;

	if (mMediaPlayer == nullptr || mMedia == nullptr)
	{
		startVideoWithDelay();   // restart from scratch
		return;
	}

	mPlayback.isPlaying = true;
	libvlc_media_player_play(mMediaPlayer);   // resume playback
	PowerSaver::pause();
	AudioManager::setVideoPlaying(true);
}

bool VideoVlcComponent::isPaused()
{
	return !mPlayback.isPlaying && !mPlayback.isWaiting && !mPlayback.isDelayed && mMedia != nullptr;   // paused state
}

void VideoVlcComponent::setSaturation(float saturation)
{
	mSaturation = saturation;   // shader uniform
}
