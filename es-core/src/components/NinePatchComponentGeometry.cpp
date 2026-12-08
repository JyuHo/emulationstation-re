#include "components/NinePatchComponent.h"

#include "resources/TextureResource.h"
#include "Log.h"
#include "renderers/Renderer.h"
#include "ThemeData.h"

void NinePatchComponent::updateColors()
{
	if (mPostProcessTextureId != (unsigned int)-1)
	{
		Renderer::destroyTexture(mPostProcessTextureId);
		mPostProcessTextureId = -1;
	}

	if (mVertices == nullptr)
		return;

	float opacity = getOpacity() / 255.0;

	unsigned int e = mEdgeColor;
	unsigned int c = mCenterColor;

	if (mAnimateTiming > 0)
	{
		float percent = std::abs(mAnimateTiming - mTimer) / mAnimateTiming;
		e = Renderer::mixColors(e, mAnimateColor, percent);
		c = Renderer::mixColors(e, mAnimateColor, percent);
	}

	const unsigned int edgeColor = Renderer::convertColor((e & 0xFFFFFF00) | (unsigned char)((e & 0xFF) * opacity));     // NOLINT
	const unsigned int centerColor = Renderer::convertColor((c & 0xFFFFFF00) | (unsigned char)((c & 0xFF) * opacity));   // NOLINT

	for (int i = 0; i < 6 * 9; i++)
		mVertices[i].col = edgeColor;

	for (int i = 0; i < 6; i++)
		mVertices[(4 * 6) + i].col = centerColor;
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

	const float imgSizeX[3] = { mCornerSize.x(), mSize.x() - mCornerSize.x() * 2 - mPadding.x() - mPadding.z(), mCornerSize.x() };
	const float imgSizeY[3] = { mCornerSize.y(), mSize.y() - mCornerSize.y() * 2 - mPadding.y() - mPadding.w(), mCornerSize.y() };
	const float imgPosX[3] = { mPadding.x(), mPadding.y() + imgSizeX[0], mPadding.x() + imgSizeX[0] + imgSizeX[1] };
	const float imgPosY[3] = { mPadding.x(), mPadding.y() + imgSizeY[0], mPadding.y() + imgSizeY[0] + imgSizeY[1] };

	// the "1 +" in posY and "-" in sizeY is to deal with texture coordinates having a bottom left corner origin vs. verticies having a top left origin
	const float texSizeX[3] = { mCornerSize.x() / texSize.x(), (texSize.x() - mCornerSize.x() * 2) / texSize.x(), mCornerSize.x() / texSize.x() };
	const float texSizeY[3] = { -mCornerSize.y() / texSize.y(), -(texSize.y() - mCornerSize.y() * 2) / texSize.y(), -mCornerSize.y() / texSize.y() };
	const float texPosX[3] = { 0, texSizeX[0], texSizeX[0] + texSizeX[1] };
	const float texPosY[3] = { 1, 1 + texSizeY[0], 1 + texSizeY[0] + texSizeY[1] };

	int v = 0;
	for (int slice = 0; slice < 9; slice++)
	{
		const int sliceX = slice % 3;
		const int sliceY = slice / 3;
		const Vector2f imgPos = Vector2f(imgPosX[sliceX], imgPosY[sliceY]);
		const Vector2f imgSize = Vector2f(imgSizeX[sliceX], imgSizeY[sliceY]);
		const Vector2f texPos = Vector2f(texPosX[sliceX], texPosY[sliceY]);
		const Vector2f texSize = Vector2f(texSizeX[sliceX], texSizeY[sliceY]);

		mVertices[v + 1] = { { imgPos.x(), imgPos.y() }, { texPos.x(), texPos.y() }, 0 };
		mVertices[v + 2] = { { imgPos.x(), imgPos.y() + imgSize.y() }, { texPos.x(), texPos.y() + texSize.y() }, 0 };
		mVertices[v + 3] = { { imgPos.x() + imgSize.x(), imgPos.y() }, { texPos.x() + texSize.x(), texPos.y() }, 0 };
		mVertices[v + 4] = { { imgPos.x() + imgSize.x(), imgPos.y() + imgSize.y() }, { texPos.x() + texSize.x(), texPos.y() + texSize.y() }, 0 };

		// round vertices
		// for(int i = 1; i < 5; ++i)
		//	mVertices[v + i].pos.round();

		// make duplicates of first and last vertex so this can be rendered as a triangle strip
		mVertices[v + 0] = mVertices[v + 1];
		mVertices[v + 5] = mVertices[v + 4];

		v += 6;
	}

	updateColors();
}
