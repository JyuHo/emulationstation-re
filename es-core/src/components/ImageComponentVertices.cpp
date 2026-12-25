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

void ImageComponent::updateVertices()
{
	if (!mTexture || mTexture->getSize() == Vector2i::Zero())
		// if (mTexture == nullptr || !mTexture->isLoaded())
		return;

	const Vector2i pixels = getTextureSize();
	const Vector2f textureSize(static_cast<float>(pixels.x()), static_cast<float>(pixels.y()));
	EsImage image = getImage();
	image.isTiled = mTexture->isTiled();
	image.isDrawing = mTexture->isScalable();
	EsImageCorner corners[4];
	es_image_corners(&image, &textureSize.x(), corners);
	for (int i = 0; i < 4; ++i)
		mVertices[i] = { { corners[i].place[0], corners[i].place[1] }, { corners[i].texture[0], corners[i].texture[1] }, 0 };

	updateColors();
	updateRoundCorners();
}
