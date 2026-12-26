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

void VideoVlcComponent::setColorShift(unsigned int color)
{
	mColorShift = color;
}

void VideoVlcComponent::updateVertices()
{
	if (!mTexture)
		return;

	const Vector2i pixels = mTexture->getSize();
	const Vector2f textureSize(static_cast<float>(pixels.x()), static_cast<float>(pixels.y()));
	const EsImage image = getImage();
	EsImageCorner corners[4];
	es_image_corners(&image, &textureSize.x(), corners);
	for (int i = 0; i < 4; ++i)
		mVertices[i] = { { corners[i].place[0], corners[i].place[1] }, { corners[i].texture[0], corners[i].texture[1] }, 0 };

	updateColors();
	updateRoundCorners();
}

void VideoVlcComponent::updateColors()
{
	float opacity = (getOpacity() / 255.0f) * es_video_opacity(mPlayback.fade);

	if (hasStoryBoard() && currentStoryBoardHasProperty("opacity") && isStoryBoardRunning())
		opacity = (getOpacity() / 255.0f);

	unsigned int color = Renderer::convertColor(es_color_fade(mColorShift, opacity));

	mVertices[0].col = color;
	mVertices[1].col = color;
	mVertices[2].col = color;
	mVertices[3].col = color;
}

void VideoVlcComponent::setRoundCorners(float value)
{
	if (mRoundCorners == value)
		return;

	VideoComponent::setRoundCorners(value);
	updateRoundCorners();
}

void VideoVlcComponent::updateRoundCorners()
{
	if (mRoundCorners <= 0 || Renderer::shaderSupportsCornerSize(mCustomShader.path))
	{
		mRoundCornerStencil.clear();
		return;
	}

	EsImage image = getImage();
	std::fill(std::begin(image.padding), std::end(image.padding), 0.0f);   // the corners do not follow the padding
	float place[4];
	es_image_rounded(&image, place);
	const float radius = es_image_radius(mRoundCorners, place[2], place[3]);
	mRoundCornerStencil = Renderer::createRoundRect(place[0], place[1], place[2], place[3], radius);
}
