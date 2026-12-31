#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"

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

Vector2f VideoVlcComponent::getSize() const
{
	Vector2f size;
	es_film_shown_size(state(), &size.x());
	return size;
}

void VideoVlcComponent::setTarget(float width, float height, bool isMax, bool isMin)
{
	if (mSize.x() != 0 && mSize.y() != 0 && mFilm->isMax == isMax && mFilm->isMin == isMin && getTargetSize() == Vector2f(width, height))
		return;

	mFilm->target[0] = width;
	mFilm->target[1] = height;
	mFilm->isMax = isMax;
	mFilm->isMin = isMin;
	mSize = Vector2f(width, height);
	mStaticImage.setMaxSize(width, height);
	resize();
}

void VideoVlcComponent::setResize(float width, float height)
{
	setTarget(width, height, false, false);
}

void VideoVlcComponent::setMaxSize(float width, float height)
{
	setTarget(width, height, true, false);
}

void VideoVlcComponent::setMinSize(float width, float height)
{
	setTarget(width, height, false, true);
}

void VideoVlcComponent::onVideoStarted()
{
	VideoComponent::onVideoStarted();
	resize();
}

void VideoVlcComponent::resize()
{
	if (!es_vlc_resize_needed(mTexture != nullptr, mVideoWidth, mVideoHeight))
		return;

	const Vector2f video(static_cast<float>(mVideoWidth), static_cast<float>(mVideoHeight));

	es_film_resize(state(), &video.x());
	mTexture->rasterizeAt(Math::rasterSize(mSize.x()), Math::rasterSize(mSize.y()));
	onSizeChanged();
}

void VideoVlcComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();   // NOLINT(bugprone-parent-virtual-call): intentionally skip VideoComponent
	updateVertices();
}

void VideoVlcComponent::onPaddingChanged()
{
	GuiComponent::onPaddingChanged();
	resize();
	updateVertices();
}
