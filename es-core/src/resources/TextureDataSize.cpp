// The size a texture is decoded at.
//
// Components ask for the size they display a texture at: setMaxSize() before the
// decode, rasterizeAt() once the texture is in use. With OptimizeVRAM, bitmaps
// decode no larger than the largest request; SVGs always rasterize at the
// requested size. A larger request on a loaded texture reloads it, outside the
// lock. Before the first decode, a request only raises the pending size, and a
// smaller one never replaces a larger one: the decode thread reads it once, under
// the lock (see initImageFromMemory and initSVGFromMemory).
//
// The rules are in Rust: rust/es-utils/src/textures.rs.
#include "resources/TextureData.h"
#include "renderers/Renderer.h"
#include "ImageIO.h"
#include "es_rust.h"
#include "Log.h"
#include "Settings.h"

static EsPictureLimit limitOf(const MaxSizeInfo& maxSize)
{
	return { maxSize.x(), maxSize.y(), maxSize.externalZoom() };
}

void TextureData::setMaxSize(const MaxSizeInfo& maxSize)
{
	std::unique_lock<std::mutex> lock(mMutex);

	// Always record the display size, even without OptimizeVRAM: SVG needs it to pick its raster size
	if (es_texture_takes_limit({ mPhysicalSize.x(), mPhysicalSize.y() }, limitOf(mMaxSize), limitOf(maxSize)))
		mMaxSize = maxSize;
}

bool TextureData::isMaxSizeValid()
{
	std::unique_lock<std::mutex> lock(mMutex);

	return !OPTIMIZEVRAM || es_texture_has_enough_pixels({ mSize.x(), mSize.y() }, { mPhysicalSize.x(), mPhysicalSize.y() }, limitOf(mMaxSize));
}

bool TextureData::rasterizeAt(float width, float height)
{
	std::unique_lock<std::mutex> lock(mMutex);

	const bool loaded = mDataRGBA || mTextureID != 0;
	if (mScalable)
	{
		// An SVG can receive a request before its first pixels are ready, or one that is larger than the SVG loaded
		const Vector2f size = loaded ? mPhysicalSize : mScalableMinimumSize;
		EsArea next = { mScalableMinimumSize.x(), mScalableMinimumSize.y() };
		if (!es_texture_grow_drawing({ size.x(), size.y() }, { width, height }, &next))
			return false;

		mScalableMinimumSize = Vector2f(next.width, next.height);
	}
	else
	{
		EsPictureLimit limit = limitOf(mMaxSize);
		const EsPixels screen = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
		if (!OPTIMIZEVRAM || !es_texture_grow_picture({ mSize.x(), mSize.y() }, { mPhysicalSize.x(), mPhysicalSize.y() }, { width, height }, screen, &limit))
			return false;

		mMaxSize = MaxSizeInfo(limit.width, limit.height, limit.covers);
	}

	// The first decode will use it
	if (!loaded)
		return true;

	LOG(LogDebug) << "Requested image size too small. Reloading image from (" << mSize.x() << ", " << mSize.y() << ") to (" << width << ", " << height << ")";

	lock.unlock();
	releaseVRAM();
	releaseRAM();
	load();

	return isLoaded();
}
