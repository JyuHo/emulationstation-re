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
	if (!Settings::getInstance()->getBool("VideoPreviews") && mIsPlaying)
	{
		stopVideo();
		return;
	}

	mElapsed += deltaTime;

	if (mConfig.showSnapshotNoVideo || mConfig.showSnapshotDelay)
		mStaticImage.update(deltaTime);

	if (mIsParsing && mMedia != nullptr && libvlc_media_get_parsed_status(mMedia) != 0)
	{
		mIsParsing = false;
		onMediaParsed();
	}

	VideoComponent::update(deltaTime);
}

void VideoVlcComponent::onShow()
{
	VideoComponent::onShow();
	mStaticImage.onShow();

	if (hasStoryBoard("", true) && mConfig.startDelay > 0)
		pauseStoryboard();
}
