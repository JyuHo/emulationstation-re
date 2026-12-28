#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"
#include "components/RustCanvas.h"
#include "components/RustPicture.h"

#include "AudioManager.h"
#include "ImageIO.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "es_rust.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_timer.h>
#include <vlc/libvlc_version.h>
#include <vlc/vlc.h>

#include <cmath>

namespace
{
	VideoVlcComponent* video(void* component)
	{
		return static_cast<VideoVlcComponent*>(static_cast<RustComponent*>(component));
	}
}   // namespace

bool VideoVlcComponent::bindTexture()
{
	return mTexture != nullptr && mTexture->bind();
}

void VideoVlcComponent::updateTexture()
{
	const int frame = mContext->surfaceId;
	if (!mContext->hasFrame[frame])
		return;

	if (mTexture == nullptr)
	{
		mTexture = TextureResource::get("", false, mLinearSmooth);
		resize();
	}

	const std::scoped_lock lock(mContext->mutexes[frame]);
	mTexture->updateFromExternalPixels(mContext->surfaces[frame], mVideoWidth, mVideoHeight);
	mContext->hasFrame[frame] = false;
	mElapsed = 0;
}

void VideoVlcComponent::render(const Transform4x4f& parentTrans)
{
	if (!isShowing() || !isVisible())
		return;

	VideoComponent::render(parentTrans);

	// Once it is stopped (hidden, screensaver...), its last picture stays
	const bool plays = mFilm->playback.isPlaying && mContext != nullptr && !mIsParsing;
	if (!plays && (mTexture == nullptr || mVideoPath.empty() || mPlayingVideoPath != mVideoPath || !mTexture->isLoaded()))
		return;

	EsWidgetCanvas canvas = rustCanvas(this);
	canvas.picture = [](void* component, const EsWidgetVertex* vertices, const EsPictureLook* look)
	{ drawRustPicture(vertices, *look, video(component)->mCustomShader); };
	canvas.clip = [](void* component, bool isOn)
	{ isOn ? video(component)->beginCustomClipRect() : video(component)->endCustomClipRect(); };

	const Transform4x4f place = parentTrans * getTransform();
	if (!es_film_is_seen(state(), rustNumbers(place), &canvas))
		return;

	if (plays)
		updateTexture();

	const bool isAnimated = hasStoryBoard() && isStoryBoardRunning();
	mFilm->hasEffect = mConfig.startDelay > 0 && !(isAnimated && currentStoryBoardHasProperty("scale"));
	mFilm->hasOwnOpacity = isAnimated && currentStoryBoardHasProperty("opacity");
	getTransform();   // up to date: the first picture gives the size
	if (es_film_draw(state(), rustNumbers(parentTrans), &canvas))
		Renderer::bindTexture(0);
}
