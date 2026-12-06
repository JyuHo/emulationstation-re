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

void ImageComponent::resize()
{
	if (!mTexture || mTexture->getSize() == Vector2i::Zero())   // !mTexture->isLoaded())
		return;

	const Vector2f textureSize = mTexture->getPhysicalSize();
	if (textureSize == Vector2f::Zero())
		return;

	auto targetSize = mTargetSize - mPadding.xy() - mPadding.zw();

	if (mTexture->isTiled())
	{
		uncrop();
		mSize = targetSize;
	}
	else
	{
		// SVG rasterization is determined by height (see SVGResource.cpp), and rasterization is done in terms of pixels
		// if rounding is off enough in the rasterization step (for images with extreme aspect ratios), it can cause cutoff when the aspect ratio breaks
		// so, we always make sure the resultant height is an integer to make sure cutoff doesn't happen, and scale width from that
		// (you'll see this scattered throughout the function)
		// this is probably not the best way, so if you're familiar with this problem and have a better solution, please make a pull request!

		if (mTargetIsMax)
		{
			uncrop();
			mSize = textureSize;

			Vector2f resizeScale((targetSize.x() / mSize.x()), (targetSize.y() / mSize.y()));

			if (resizeScale.x() < resizeScale.y())
			{
				mSize[0] *= resizeScale.x();   // this will be mTargetSize.x(). We can't exceed it, nor be lower than it.
				// we need to make sure we're not creating an image larger than max size
				// mSize[1] = Math::min(Math::round(mSize[1] *= resizeScale.x()), mTargetSize.y());
				mSize[1] = Math::min(mSize[1] *= resizeScale.x(), targetSize.y());
			}
			else
			{
				// mSize[1] = Math::round(mSize[1] * resizeScale.y()); // this will be mTargetSize.y(). We can't exceed it.
				mSize[1] = mSize[1] * resizeScale.y();   // this will be mTargetSize.y(). We can't exceed it.

				// for SVG rasterization, always calculate width from rounded height (see comment above)
				// we need to make sure we're not creating an image larger than max size
				mSize[0] = Math::min((mSize[1] / textureSize.y()) * textureSize.x(), targetSize.x());
			}
		}
		else if (mTargetIsMin)
		{
			// mSize = ImageIO::getPictureMinSize(textureSize, mTargetSize);
			mSize = textureSize;

			Vector2f resizeScale((targetSize.x() / mSize.x()), (targetSize.y() / mSize.y()));

			if (resizeScale.x() > resizeScale.y())
			{
				mSize[0] *= resizeScale.x();
				mSize[1] *= resizeScale.x();

				float cropPercent = (mSize.y() - targetSize.y()) / (mSize.y() * 2);
				crop(0, cropPercent, 0, cropPercent);
			}
			else
			{
				mSize[0] *= resizeScale.y();
				mSize[1] *= resizeScale.y();

				float cropPercent = (mSize.x() - targetSize.x()) / (mSize.x() * 2);
				crop(cropPercent, 0, cropPercent, 0);
			}

			// for SVG rasterization, always calculate width from rounded height (see comment above)
			// we need to make sure we're not creating an image smaller than min size
			// mSize[1] = Math::max(Math::round(mSize[1]), mTargetSize.y());
			// mSize[0] = Math::max((mSize[1] / textureSize.y()) * textureSize.x(), mTargetSize.x());
		}
		else
		{
			uncrop();
			// if both components are set, we just stretch
			// if no components are set, we don't resize at all
			mSize = targetSize == Vector2f::Zero() ? textureSize : targetSize;

			// if only one component is set, we resize in a way that maintains aspect ratio
			// for SVG rasterization, we always calculate width from rounded height (see comment above)
			if (!targetSize.x() && targetSize.y())
			{
				// mSize[1] = Math::round(mTargetSize.y());
				mSize[1] = targetSize.y();
				mSize[0] = (mSize.y() / textureSize.y()) * textureSize.x();
			}
			else if (targetSize.x() && !targetSize.y())
			{
				// mSize[1] = Math::round((mTargetSize.x() / textureSize.x()) * textureSize.y());
				mSize[1] = (targetSize.x() / textureSize.x()) * textureSize.y();
				mSize[0] = (mSize.y() / textureSize.y()) * textureSize.x();
			}
		}
	}

	// mSize[0] = Math::round(mSize.x());
	// mSize[1] = Math::round(mSize.y());
	// mTexture->rasterizeAt((size_t)mSize.x(), (size_t)mSize.y());

	mTexture->rasterizeAt((size_t)Math::round(mSize.x()), (size_t)Math::round(mSize.y()));
	onSizeChanged();
}
