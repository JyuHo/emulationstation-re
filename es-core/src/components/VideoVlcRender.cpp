#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"
#include "components/RustCanvas.h"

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

void VideoVlcComponent::setTexture(const std::shared_ptr<TextureResource>& texture)
{
	mTexture = texture;
	es_film_set_texture(state(), TextureResource::handle(texture));
}

void VideoVlcComponent::updateTexture()
{
	const int frame = mContext->surfaceId;
	if (!mContext->hasFrame[frame])
		return;

	if (mTexture == nullptr)
	{
		setTexture(TextureResource::get("", false, mLinearSmooth));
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
	const bool plays = es_vlc_plays(mFilm->playback.isPlaying, mContext != nullptr, mIsParsing);
	const bool loaded = !plays && mTexture != nullptr && mTexture->isLoaded();
	if (!es_vlc_render_allowed(plays, mTexture != nullptr, !mVideoPath.empty(), mPlayingVideoPath == mVideoPath, loaded))
		return;

	EsWidgetCanvas canvas = rustCanvas(this);
	canvas.clip = [](void* component, bool isOn)
	{ isOn ? video(component)->beginCustomClipRect() : video(component)->endCustomClipRect(); };

	const Transform4x4f place = parentTrans * getTransform();
	if (!es_film_is_seen(state(), rustNumbers(place), &canvas))
		return;

	if (plays)
		updateTexture();

	const bool isAnimated = hasStoryBoard() && isStoryBoardRunning();
	const bool hasScale = isAnimated && mConfig.startDelay > 0 && currentStoryBoardHasProperty("scale");
	const bool hasOpacity = isAnimated ? currentStoryBoardHasProperty("opacity") : false;
	mFilm->hasEffect = es_vlc_has_effect(mConfig.startDelay, isAnimated, hasScale);
	mFilm->hasOwnOpacity = es_vlc_has_own_opacity(isAnimated, hasOpacity);
	getTransform();   // up to date: the first picture gives the size
	if (es_film_draw(state(), rustNumbers(parentTrans), &canvas))
		Renderer::bindTexture(0);
}
