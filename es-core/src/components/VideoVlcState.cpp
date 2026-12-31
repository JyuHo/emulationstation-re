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

void VideoVlcComponent::update(int deltaTime)
{
	if (es_vlc_update_stops(Settings::getInstance()->getBool("VideoPreviews"), mFilm->playback.isPlaying))
	{
		stopVideo();
		return;
	}

	mElapsed += deltaTime;

	if (mConfig.showSnapshotNoVideo || mConfig.showSnapshotDelay)
		mStaticImage.update(deltaTime);

	if (mIsParsing && mMedia != nullptr)
	{
		const bool parsed = libvlc_media_get_parsed_status(mMedia) != 0;
		if (es_vlc_parse_finished(true, true, parsed))
		{
			mIsParsing = false;
			onMediaParsed();
		}
	}

	// VLC says it from its own thread
	if (es_vlc_should_notify_started(mContext != nullptr && mContext->isShown, mFilm->playback.isPlaying, mFilm->playback.isWaiting))
		onVideoStarted();

	VideoComponent::update(deltaTime);
}

void VideoVlcComponent::onShow()
{
	VideoComponent::onShow();
	mStaticImage.onShow();

	if (es_vlc_on_show_pauses_storyboard(hasStoryBoard("", true), mConfig.startDelay))
		pauseStoryboard();
}
