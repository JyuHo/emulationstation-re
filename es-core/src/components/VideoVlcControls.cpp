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
	const uint8_t plan = es_vlc_pause_plan(mFilm->playback.isPlaying, mFilm->playback.isWaiting, mFilm->playback.isDelayed, mMediaPlayer != nullptr, mMedia != nullptr);
	if (plan == 0)   // already idle
		return;

	mFilm->playback.isPlaying = false;
	mFilm->playback.isWaiting = false;   // cancel pending start
	mFilm->playback.isDelayed = false;

	if (plan == 1)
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
	const uint8_t plan = es_vlc_resume_plan(mFilm->playback.isPlaying, mMediaPlayer != nullptr, mMedia != nullptr);
	if (plan == 0)   // already running
		return;

	if (plan == 1)
	{
		startVideoWithDelay();   // restart from scratch
		return;
	}

	mFilm->playback.isPlaying = true;
	libvlc_media_player_play(mMediaPlayer);   // resume playback
	PowerSaver::pause();
	AudioManager::setVideoPlaying(true);
}

bool VideoVlcComponent::isPaused()
{
	return es_vlc_is_paused(mFilm->playback.isPlaying, mFilm->playback.isWaiting, mFilm->playback.isDelayed, mMedia != nullptr);
}
