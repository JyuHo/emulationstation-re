#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"

#include "renderers/Renderer.h"
#include "resources/TextureResource.h"
#include "utils/StringUtil.h"
#include "PowerSaver.h"
#include "Settings.h"
#include <vlc/vlc.h>
#include <vlc/libvlc_version.h>
#include <SDL3/SDL_mutex.h>
#include <cmath>
#include "SystemConf.h"
#include "ThemeData.h"
#include <SDL3/SDL_timer.h>
#include "AudioManager.h"

#include "ImageIO.h"

#define MATHPI 3.141592653589793238462643383279502884L

libvlc_instance_t* VideoVlcComponent::mVLC = nullptr;   // shared VLC instance

// VLC prepares to render a video frame.
void* videoVlcLock(void* data, void** p_pixels)
{
	struct VideoContext* c = (struct VideoContext*)data;   // VLC callback context

	int frame = (c->surfaceId ^ 1);   // NOLINT(bugprone-signed-bitwise): surfaceId is 0 or 1

	c->mutexes[frame].lock();         // reserve the back buffer
	c->hasFrame[frame] = false;       // frame is being written
	*p_pixels = c->surfaces[frame];   // VLC writes here
	return nullptr;                   // Picture identifier, not needed here.
}

// VLC just rendered a video frame.
void videoVlcUnlock(void* data, void* /*id*/, void* const* /*p_pixels*/)
{
	struct VideoContext* c = (struct VideoContext*)data;

	int frame = (c->surfaceId ^ 1);   // NOLINT(bugprone-signed-bitwise): surfaceId is 0 or 1

	c->surfaceId = frame;        // publish the new frame
	c->hasFrame[frame] = true;   // frame is ready
	c->mutexes[frame].unlock();
}

// VLC wants to display a video frame.
void videoVlcDisplay(void* data, void* id)
{
	if (data == nullptr)   // no context
		return;

	struct VideoContext* c = (struct VideoContext*)data;
	if (c->component != nullptr && !c->component->isPlaying() && c->component->isWaitingForVideoToStart())   // first frame
		c->component->onVideoStarted();
}

VideoVlcComponent::VideoVlcComponent(Window* window)
    : VideoComponent(window),
      mMedia(nullptr), mMediaPlayer(nullptr),
      mContext(nullptr), mTopLeftCrop(0.0f, 0.0f), mBottomRightCrop(1.0f, 1.0f)
{
	mIsParsing = false;         // media metadata not parsed yet
	mSaturation = 1.0f;         // neutral saturation
	mElapsed = 0;               // playback timer
	mColorShift = 0xFFFFFFFF;   // no tint
	mLinearSmooth = false;      // nearest filtering

	mLoops = -1;
	mCurrentLoop = 0;

	// Get an empty texture for rendering the video
	mTexture = nullptr;                              // texture is created when the video starts
	mEffect = VideoVlcFlags::VideoVlcEffect::BUMP;   // default transition

	// Make sure VLC has been initialised
	init();   // create the VLC instance
}

void videoVlcReleaseAsync(VideoContext* ctx, libvlc_media_player_t* p_mi)
{
	if (p_mi == nullptr)   // nothing to release
		return;

	ctx->component = nullptr;   // stop frame callbacks

	std::thread([p_mi, ctx]()
	    {			
			libvlc_media_player_release(p_mi);   // release off the UI thread
			if (ctx) delete ctx; })
	    .detach();
}

VideoVlcComponent::~VideoVlcComponent()
{
	stopVideo();
}
