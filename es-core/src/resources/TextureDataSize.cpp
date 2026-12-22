// The size a texture is decoded at.
//
// Components ask for the size they display a texture at: setMaxSize() before the
// decode, rasterizeAt() once the texture is in use. With OptimizeVRAM, bitmaps
// decode no larger than the largest request; SVGs always rasterize at the
// requested size. A larger request on a loaded texture reloads it, outside the
// lock. Before the first decode, a request only raises the pending size, and a
// smaller one never replaces a larger one: the decode thread reads it once, under
// the lock (see initImageFromMemory and initSVGFromMemory).
#include "resources/TextureData.h"
#include "math/Misc.h"
#include "renderers/Renderer.h"
#include "ImageIO.h"
#include "Log.h"
#include "Settings.h"

void TextureData::setMaxSize(const MaxSizeInfo& maxSize)
{
	std::unique_lock<std::mutex> lock(mMutex);

	// Always record the display size: SVG needs it to pick its raster size.
	// Bitmap usage of mMaxSize stays gated by OptimizeVRAM (initImageFromMemory, loadFromPdf, rasterizeAt).
	// if (!OPTIMIZEVRAM)
	//	return;

	if (mPhysicalSize.empty())
	{
		// Keep a larger pending request while the source size is unknown.
		if (mMaxSize.empty() || maxSize.x() > mMaxSize.x() || maxSize.y() > mMaxSize.y() || maxSize.externalZoom() != mMaxSize.externalZoom())
			mMaxSize = maxSize;
	}
	else
	{
		auto imageSize = Vector2i((int)Math::round(mPhysicalSize.x()), Math::round(mPhysicalSize.y()));

		Vector2i value = ImageIO::adjustPictureSize(imageSize, Vector2i(mMaxSize.x(), mMaxSize.y()), mMaxSize.externalZoom());
		Vector2i newVal = ImageIO::adjustPictureSize(imageSize, Vector2i(maxSize.x(), maxSize.y()), maxSize.externalZoom());

		if (newVal.x() > value.x() || newVal.y() > value.y())
			mMaxSize = maxSize;
	}
}

bool TextureData::isMaxSizeValid()
{
	std::unique_lock<std::mutex> lock(mMutex);

	if (!OPTIMIZEVRAM)
		return true;

	if (mSize.empty() || mPhysicalSize.empty())
		return true;

	if (mMaxSize.empty())
		return true;

	if ((int)Math::round(mPhysicalSize.x()) == mSize.x() && (int)Math::round(mPhysicalSize.y()) == mSize.y())
		return true;

	if ((int)mMaxSize.x() <= mSize.x() || (int)mMaxSize.y() <= mSize.y())
		return true;

	if (mPhysicalSize.x() <= mSize.x() || mPhysicalSize.y() <= mSize.y())
		return true;

	return false;
}

bool TextureData::rasterizeAt(float width, float height)
{
	std::unique_lock<std::mutex> lock(mMutex);

	int h = (int)Math::round(height);
	int w = (int)Math::round(width);

	// An SVG can receive a resize request before its first pixels are ready
	if (mScalable)
	{
		// a pending request can be larger than the SVG actually loaded
		const bool loaded = mDataRGBA || mTextureID != 0;
		const Vector2f size = loaded ? mPhysicalSize : mScalableMinimumSize;
		if ((int)Math::round(size.y()) < h && (int)Math::round(size.x()) != w)
		{
			if (height >= mScalableMinimumSize.y())
				mScalableMinimumSize = Vector2f(width, height);

			if (!loaded)
				return true;

			LOG(LogDebug) << "Requested SVG image size too small. Reloading image from (" << size.x() << ", " << size.y() << ") to (" << width << ", " << height << ")";

			lock.unlock();
			releaseVRAM();
			releaseRAM();
			load();

			return isLoaded();
		}
	}
	else if (!mMaxSize.empty() && h < Renderer::getScreenHeight() && w < Renderer::getScreenWidth() && OPTIMIZEVRAM)
	{
		// before the first decode, only the requested bounds are known
		if (mSize.empty())
		{
			if (w <= mMaxSize.x() || h <= mMaxSize.y())
				return false;

			mMaxSize = MaxSizeInfo(w, h, mMaxSize.externalZoom());
			return true;
		}

		if (mSize.y() < h && mSize.x() < w && (int)Math::round(mPhysicalSize.y()) >= h && (int)Math::round(mPhysicalSize.x()) > w)
		{
			LOG(LogDebug) << "Requested PNG/JPG image size too small. Reloading image from (" << mSize.x() << ", " << mSize.y() << ") to (" << width << ", " << height << ")";

			mMaxSize = MaxSizeInfo(w, h, mMaxSize.externalZoom());

			if (!mDataRGBA && mTextureID == 0)
				return true;

			lock.unlock();
			releaseVRAM();
			releaseRAM();
			load();

			return isLoaded();
		}
	}

	return false;
}
