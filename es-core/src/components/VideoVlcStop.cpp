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

void VideoVlcComponent::stopVideo()
{
	if (!es_vlc_stop_needed(mMediaPlayer != nullptr, mMedia != nullptr, mContext != nullptr))
		return;

	StopWatch stopWatch("[VideoVlcComponent] stopVideo", LogDebug);

	mFilm->playback.isPlaying = false;
	mFilm->playback.isWaiting = false;
	mFilm->playback.isDelayed = false;

	// Release the media player so it stops calling back to us
	if (mMediaPlayer)
	{
		videoVlcReleaseAsync(mContext, mMediaPlayer);
		mMediaPlayer = nullptr;
	}
	else if (mContext)
		delete mContext;

	mContext = nullptr;

	// Release the media
	if (mMedia)
	{
		mIsParsing = false;
		libvlc_media_release(mMedia);
		mMedia = nullptr;

		PowerSaver::resume();
	}

	if (mIsTopWindow)   // Release texture memory -> except if mDisable by topWindow ( ex: menu was poped )
		setTexture(nullptr);

	AudioManager::setVideoPlaying(false);
}
