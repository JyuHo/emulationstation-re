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

void VideoVlcComponent::updateVertices()
{
	if (!mTexture)
		return;

	const Vector2i pixels = mTexture->getSize();
	const Vector2f texture(static_cast<float>(pixels.x()), static_cast<float>(pixels.y()));
	es_film_update_corners(state(), &texture.x());
	updateRoundCorners();
}

void VideoVlcComponent::setRoundCorners(float value)
{
	if (mFilm->roundCorners == value)
		return;

	VideoComponent::setRoundCorners(value);
	updateRoundCorners();
}

void VideoVlcComponent::updateRoundCorners()
{
	const bool supports = mFilm->roundCorners > 0 && Renderer::shaderSupportsCornerSize(mCustomShader.path);
	es_film_update_cut(state(), es_round_corners_cut(mFilm->roundCorners, supports));
}
