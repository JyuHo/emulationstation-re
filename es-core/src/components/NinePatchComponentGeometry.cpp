#include "components/NinePatchComponent.h"
#include "es_rust.h"

#include "resources/TextureResource.h"
#include "Log.h"
#include "renderers/Renderer.h"
#include "ThemeData.h"

unsigned int NinePatchComponent::getShownColor(unsigned int color) const
{
	if (mAnimateTiming > 0)
		color = Renderer::mixColors(color, mAnimateColor, es_frame_pulse(mTimer, mAnimateTiming));

	return es_color_fade(color, getOpacity() / 255.0f);
}

void NinePatchComponent::updateColors()
{
	if (mPostProcessTextureId != (unsigned int)-1)
	{
		Renderer::destroyTexture(mPostProcessTextureId);
		mPostProcessTextureId = -1;
	}

	if (mVertices == nullptr)
		return;

	const unsigned int edgeColor = Renderer::convertColor(getShownColor(mEdgeColor));
	const unsigned int centerColor = Renderer::convertColor(getShownColor(mCenterColor));

	for (int i = 0; i < 6 * 9; i++)
		mVertices[i].col = i / 6 == 4 ? centerColor : edgeColor;
}

void NinePatchComponent::buildVertices()
{
	if (mTexture == nullptr || !mTexture->isLoaded())
		return;

	if (mVertices != NULL)   // NOLINT
		delete[] mVertices;

	if (mTexture->getSize() == Vector2i::Zero())
	{
		mVertices = NULL;   // NOLINT
		LOG(LogWarning) << "NinePatchComponent missing texture!";
		return;
	}

	mVertices = new Renderer::Vertex[6 * 9];

	const Vector2f texSize = Vector2f((float)mTexture->getSize().x(), (float)mTexture->getSize().y());
	if (texSize.x() <= 0 || texSize.y() <= 0)
		return;

	EsImageCorner parts[9][4];
	es_frame_parts(&mSize.x(), &mCornerSize.x(), &mPadding.x(), &texSize.x(), parts);

	Renderer::Vertex* vertex = mVertices;
	for (const auto& part : parts)
	{
		// The first and the last corners are there twice, so that the parts are drawn as a single strip
		for (int i : { 0, 0, 1, 2, 3, 3 })
			*vertex++ = { { part[i].place[0], part[i].place[1] }, { part[i].texture[0], part[i].texture[1] }, 0 };
	}

	updateColors();
}
