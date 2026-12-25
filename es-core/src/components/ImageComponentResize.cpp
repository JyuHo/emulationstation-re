#include "resources/TextureResource.h"
#include "es_rust.h"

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

	EsImage image = getImage();
	image.isTiled = mTexture->isTiled();
	es_image_resize(&image, &textureSize.x());
	mSize = Vector2f(image.size[0], image.size[1]);
	mTopLeftCrop = Vector2f(image.cropStart[0], image.cropStart[1]);
	mBottomRightCrop = Vector2f(image.cropEnd[0], image.cropEnd[1]);

	mTexture->rasterizeAt(Math::rasterSize(mSize.x()), Math::rasterSize(mSize.y()));
	onSizeChanged();
}

// Without what only the texture knows: asking it can wait for the end of its loading
EsImage ImageComponent::getImage() const
{
	return {
		.size = { mSize.x(), mSize.y() },
		.target = { mTargetSize.x(), mTargetSize.y() },
		.padding = { mPadding.x(), mPadding.y(), mPadding.z(), mPadding.w() },
		.origin = { mOrigin.x(), mOrigin.y() },
		.cropStart = { mTopLeftCrop.x(), mTopLeftCrop.y() },
		.cropEnd = { mBottomRightCrop.x(), mBottomRightCrop.y() },
		.isMax = mTargetIsMax,
		.isMin = mTargetIsMin,
		.isTiled = false,
		.isDrawing = false,
		.flipsX = mFlipX,
		.flipsY = mFlipY,
		.startsAtTop = false,
	};
}
