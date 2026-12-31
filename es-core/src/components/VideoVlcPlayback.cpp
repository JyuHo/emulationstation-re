#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"

#include "AudioManager.h"
#include "Log.h"
#include "ImageIO.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_timer.h>
#include <vlc/libvlc_version.h>
#include <vlc/vlc.h>

#include <cmath>

void VideoVlcComponent::startVideo()
{
	const uint8_t outcome = es_vlc_start_outcome(mFilm->playback.isPlaying, mVLC != nullptr, Settings::getInstance()->getBool("VideoPreviews"), mVideoPath.empty());
	if (outcome == 0)
		return;
	if (outcome == 1)
	{
		stopVideo();
		return;
	}

	StopWatch stopWatch("[VideoVlcComponent] startVideo", LogDebug);

	const std::string path = Utils::FileSystem::getPreferredPath(mVideoPath);

	if (mVLC == nullptr)
	{
		LOG(LogError) << "VideoVlc: cannot open " << path << ": libVLC is not initialized";
		stopVideo();
		return;
	}

	mMedia = libvlc_media_new_path(mVLC, path.c_str());
	if (!mMedia)
	{
		const char* error = libvlc_errmsg();
		LOG(LogError) << "VideoVlc: cannot open " << path
		              << (error != nullptr ? std::string(": ") + error : std::string());
		stopVideo();
		return;
	}

	if (hasStoryBoard("", true) && mConfig.startDelay > 0)
		startStoryboard();

	setTexture(nullptr);
	mCurrentLoop = 0;
	mIsParsing = false;
	mPlayingVideoPath = mVideoPath;

	PowerSaver::pause();

	// use : vlc -long-help
	// WIN32 ? libvlc_media_add_option(mMedia, ":avcodec-hw=dxva2");
	// RPI/OMX ? libvlc_media_add_option(mMedia, ":codec=mediacodec,iomx,all"); .

	std::string options = SystemConf::getInstance()->get("vlc.options");
	if (!options.empty())
	{
		for (const auto& token : Utils::String::split(options, ' '))
			libvlc_media_add_option(mMedia, token.c_str());
	}

	// If we have a playlist : most videos have a fader, skip it 1 second
	if (es_vlc_start_time(mPlaylist != nullptr, mConfig.startDelay, mConfig.showSnapshotDelay, mConfig.showSnapshotNoVideo))
		libvlc_media_add_option(mMedia, ":start-time=0.7");

#if LIBVLC_VERSION_MAJOR >= 3
	{
		libvlc_media_parse_with_options(mMedia, libvlc_media_parse_local, 0);
		if ((int)libvlc_media_get_parsed_status(mMedia) == 0)
		{
			mIsParsing = true;
			return;
		}
	}
#else
	// It looks like an older version of the library is being used on Windows.
	libvlc_media_parse(mMedia);
#endif

	onMediaParsed();
}
