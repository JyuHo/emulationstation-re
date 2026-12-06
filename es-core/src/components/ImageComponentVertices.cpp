#include "resources/TextureResource.h"

// Image geometry for ImageComponent.
//
// Target size, padding, cropping and flip flags are combined here
// before the textured quad is sent to the renderer. Keeping the math
// in one place avoids duplicating aspect-ratio rules in callers.
//
// resize() updates the concrete size, updateVertices() rebuilds the
// quad and recalcLayout() forwards size changes to children.
//
// Callers should set the target size through setResize/setMaxSize or

#include "Log.h"
#include "Settings.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "playlists/AnimatedGifPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "utils/StringUtil.h"

void ImageComponent::updateVertices()
{
	if (!mTexture || mTexture->getSize() == Vector2i::Zero())
		// if (mTexture == nullptr || !mTexture->isLoaded())
		return;

	Vector2f topLeft = mSize * mTopLeftCrop;
	Vector2f bottomRight = mSize * mBottomRightCrop;

	Vector2f paddingOffset;

	if (mPadding != Vector4f::Zero())
	{
		paddingOffset = mPadding.xy() - (mPadding.xy() + mPadding.zw()) * mOrigin;
		topLeft += paddingOffset;
		bottomRight += paddingOffset;
	}

	const float px = mTexture->isTiled() ? mSize.x() / getTextureSize().x() : 1.0f;
	const float py = mTexture->isTiled() ? mSize.y() / getTextureSize().y() : 1.0f;
	const unsigned int color = Renderer::convertColor(mColorShift);
	const unsigned int colorEnd = Renderer::convertColor(mColorShiftEnd);

	mVertices[0] = {
		{ topLeft.x(), topLeft.y() },
		{ mTopLeftCrop.x(), py - mTopLeftCrop.y() }, color
	};

	mVertices[1] = {
		{ topLeft.x(), bottomRight.y() },
		{ mTopLeftCrop.x(), 1.0f - mBottomRightCrop.y() }, mColorGradientHorizontal ? colorEnd : color
	};

	mVertices[2] = {
		{ bottomRight.x(), topLeft.y() },
		{ mBottomRightCrop.x() * px, py - mTopLeftCrop.y() }, mColorGradientHorizontal ? color : colorEnd
	};

	mVertices[3] = {
		{ bottomRight.x(), bottomRight.y() },
		{ mBottomRightCrop.x() * px, 1.0f - mBottomRightCrop.y() }, color
	};

	// Fix vertices for min Target
	if (mTargetIsMin)
	{
		auto targetSize = mTargetSize - mPadding.xy() - mPadding.zw();
		Vector2f targetSizePos = (mSize - targetSize) * mOrigin + paddingOffset;

		float x = targetSizePos.x();
		float y = targetSizePos.y();
		float r = x + targetSize.x();
		float b = y + targetSize.y();

		mVertices[0].pos[0] = x;
		mVertices[0].pos[1] = y;

		mVertices[1].pos[0] = x;
		mVertices[1].pos[1] = b;

		mVertices[2].pos[0] = r;
		mVertices[2].pos[1] = y;

		mVertices[3].pos[0] = r;
		mVertices[3].pos[1] = b;
	}

	if (mTexture && mTexture->isScalable())
	{
		// For SVG images we need to round vertices in order to be precisely aligned
		for (int i = 0; i < 4; ++i)
			mVertices[i].pos.round();
	}

	if (mFlipX)
	{
		for (int i = 0; i < 4; ++i)
			mVertices[i].tex[0] = px - mVertices[i].tex[0];
	}

	if (mFlipY)
	{
		for (int i = 0; i < 4; ++i)
			mVertices[i].tex[1] = py - mVertices[i].tex[1];
	}

	updateColors();
	updateRoundCorners();
}
