#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"
#include "Log.h"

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

void VideoVlcComponent::handleLooping()
{
	if (es_vlc_loop_allowed(mFilm->playback.isPlaying, mMediaPlayer != nullptr, mMedia != nullptr, mIsParsing))
	{
		libvlc_state_t state = libvlc_media_player_get_state(mMediaPlayer);
		if (state == libvlc_Ended)
		{
			const EsVlcLoopStep loop = es_vlc_loop_step(mLoops, mCurrentLoop);
			mCurrentLoop = loop.currentLoop;
			if (loop.stop)
			{
				stopVideo();

				mFilm->playback.fade = 0.0;
				mPlayingVideoPath = "";
				mVideoPath = "";
				return;
			}

			if (mPlaylist != nullptr)
			{
				auto nextVideo = mPlaylist->getNextItem();
				if (!nextVideo.empty())
				{
					stopVideo();
					setVideo(nextVideo);
					return;
				}
				else
					mPlaylist = nullptr;
			}

			if (mVideoEnded != nullptr)
			{
				bool cont = mVideoEnded();
				if (!cont)
				{
					stopVideo();
					return;
				}
			}

			if (es_vlc_audio_muted(getPlayAudio(), mScreensaverMode, Settings::getInstance()->getBool("VideoAudio"), Settings::getInstance()->getBool("ScreenSaverVideoMute")))
				libvlc_audio_set_mute(mMediaPlayer, 1);

			// libvlc_media_player_set_position(mMediaPlayer, 0.0f);
			if (mMedia)
				libvlc_media_player_set_media(mMediaPlayer, mMedia);

			libvlc_media_player_play(mMediaPlayer);
		}
	}
}

// Builds the media player once VLC has parsed the media. A failure here is
// logged with the video path and the libVLC error, which is the quickest way
// to identify a missing plugin or codec on SteamOS.
void VideoVlcComponent::onMediaParsed()
{
	StopWatch stopWatch("[VideoVlcComponent] onMediaParsed", LogDebug);

	mVideoWidth = 0;
	mVideoHeight = 0;

	bool hasAudioTrack = false;
	unsigned track_count;

	libvlc_media_track_t** tracks;
	track_count = libvlc_media_tracks_get(mMedia, &tracks);
	for (unsigned track = 0; track < track_count; ++track)
	{
		if (tracks[track]->i_type == libvlc_track_audio)
			hasAudioTrack = true;
		else if (tracks[track]->i_type == libvlc_track_video)
		{
			mVideoWidth = tracks[track]->video->i_width;
			mVideoHeight = tracks[track]->video->i_height;

			if (hasAudioTrack)
				break;
		}
	}
	libvlc_media_tracks_release(tracks, track_count);

	if (mVideoWidth == 0 && mVideoHeight == 0 && Utils::FileSystem::isAudio(mPlayingVideoPath))
	{
		if (es_vlc_audio_fallback(mVideoWidth, mVideoHeight, true, getPlayAudio(), mScreensaverMode, Settings::getInstance()->getBool("VideoAudio")))
		{
			// Make fake dimension to play audio files
			mVideoWidth = 1;
			mVideoHeight = 1;
		}
	}

	// Make sure we found a valid video track
	if (mVideoWidth <= 0 || mVideoHeight <= 0)
		return;

	if (mVideoWidth > 1 && Settings::getInstance()->getBool("OptimizeVideo"))
	{
		// Avoid videos bigger than resolution
		const float screen[2] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
		const Vector2f target = getTargetSize();
		const float targetSize[2] = { target.x(), target.y() };
		float best[2];
		es_vlc_optimize_bounds(screen, targetSize, best);
		const Vector2f maxSize(best[0], best[1]);

		// If video is bigger than videoVlcDisplay, ask VLC for a smaller image
		auto sz = ImageIO::adjustPictureSize(Vector2i(mVideoWidth, mVideoHeight), Vector2i(maxSize.x(), maxSize.y()), mFilm->isMin);
		if (sz.x() < (int)mVideoWidth || sz.y() < (int)mVideoHeight)
		{
			mVideoWidth = sz.x();
			mVideoHeight = sz.y();
		}
	}

	mMediaPlayer = libvlc_media_player_new_from_media(mMedia);
	if (!mMediaPlayer)
	{
		const char* error = libvlc_errmsg();
		LOG(LogError) << "VideoVlc: cannot create a media player for " << mPlayingVideoPath
		              << (error != nullptr ? std::string(": ") + error : std::string());
		return;
	}

	mContext = createContext();

	if (hasAudioTrack)
	{
		if (es_vlc_audio_muted(getPlayAudio(), mScreensaverMode, Settings::getInstance()->getBool("VideoAudio"), Settings::getInstance()->getBool("ScreenSaverVideoMute")))
			libvlc_audio_set_mute(mMediaPlayer, 1);
		else
			AudioManager::setVideoPlaying(true);
	}

	if (mVideoWidth > 1)
	{
		libvlc_video_set_callbacks(mMediaPlayer, videoVlcLock, videoVlcUnlock, videoVlcDisplay, (void*)mContext);
		libvlc_video_set_format(mMediaPlayer, "RGBA", (int)mVideoWidth, (int)mVideoHeight, (int)mVideoWidth * 4);
	}

	libvlc_media_player_play(mMediaPlayer);
}
