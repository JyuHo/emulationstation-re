#include "resources/TextureData.h"

#include "math/Misc.h"
#include "renderers/Renderer.h"
#include "resources/ResourceManager.h"
#include "ImageIO.h"
#include "Log.h"
#include <nanosvg/nanosvg.h>
#include <nanosvg/nanosvgrast.h>
#include <string.h>
#include <algorithm>
#include <vlc/vlc.h>

#include "Settings.h"
#include "utils/ZipFile.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringListLock.h"
#include "Paths.h"

IPdfHandler* TextureData::PdfHandler = nullptr;

TextureData::TextureData(bool tile, bool linear)
    : mTile(tile), mLinear(linear), mTextureID(0), mDataRGBA(nullptr), mReloadable(false), mDynamic(true), mMipmapped(false),
      mMaxSize(MaxSizeInfo::Empty),
      mSize(Vector2i::Zero()), mPhysicalSize(Vector2f::Zero()), mScalable(false)
{
	mIsExternalDataRGBA = false;
	mRequired = false;
}

TextureData::~TextureData()
{
	releaseVRAM();
	releaseRAM();
}

size_t TextureData::getMemoryUsage(MemoryUsageType type)
{
	std::unique_lock<std::mutex> lock(mMutex);

	const size_t width = mSize.x() > 0 ? static_cast<size_t>(mSize.x()) : 0;
	const size_t height = mSize.y() > 0 ? static_cast<size_t>(mSize.y()) : 0;
	const size_t baseSize = width * height * 4;

	bool accountForMipmaps = mMipmapped;
	if (type == MemoryUsageType::Estimated && !accountForMipmaps)
	{
		accountForMipmaps = mReloadable && !mIsExternalDataRGBA && mLinear && !mTile &&
		    !Utils::FileSystem::isVideo(mPath) && (mSize.x() >= 256 || mSize.y() >= 256);
	}

	size_t textureSize = baseSize;
	if (accountForMipmaps && width > 0 && height > 0)
	{
		textureSize = 0;
		size_t levelWidth = width;
		size_t levelHeight = height;
		while (true)
		{
			textureSize += levelWidth * levelHeight * 4;
			if (levelWidth == 1 && levelHeight == 1)
				break;
			levelWidth = std::max<size_t>(1, levelWidth / 2);
			levelHeight = std::max<size_t>(1, levelHeight / 2);
		}
	}

	if (type == MemoryUsageType::RAM)
		return mDataRGBA != nullptr ? baseSize : 0;
	if (type == MemoryUsageType::VRAM)
		return mTextureID != 0 ? textureSize : 0;
	if (type == MemoryUsageType::Estimated)
		return textureSize;
	return mTextureID != 0 ? textureSize : (mDataRGBA != nullptr ? baseSize : 0);
}

bool TextureData::isLoaded()
{
	std::unique_lock<std::mutex> lock(mMutex);
	if (mDataRGBA || (mTextureID != 0))
		return true;

	return false;
}

bool TextureData::uploadAndBind()
{
	// See if it's already been uploaded
	std::unique_lock<std::mutex> lock(mMutex);

	if (mTextureID != 0)
		Renderer::bindTexture(mTextureID);
	else
	{
		// Make sure we're ready to upload
		if (mSize.empty() || mDataRGBA == nullptr)
		{
			Renderer::bindTexture(mTextureID);
			return false;
		}

		// Mipmaps reduce 4K artwork minification cost and aliasing, but add about 33%
		// VRAM. Restrict them to stable, path-backed linear artwork that will not be
		// updated every frame (video/external pixels, fonts, and render targets never enter here).
		const bool useMipmaps = mReloadable && !mIsExternalDataRGBA && mLinear && !mTile &&
		    !Utils::FileSystem::isVideo(mPath) && (mSize.x() >= 256 || mSize.y() >= 256);
		mTextureID = useMipmaps
		    ? Renderer::createMipmappedTexture(Renderer::Texture::RGBA, mLinear, mTile, mSize.x(), mSize.y(), mDataRGBA)
		    : Renderer::createTexture(Renderer::Texture::RGBA, mLinear, mTile, mSize.x(), mSize.y(), mDataRGBA);
		if (mTextureID == 0)
			return false;
		mMipmapped = useMipmaps;

		if (mDataRGBA != nullptr && !mIsExternalDataRGBA)
			delete[] mDataRGBA;

		mDataRGBA = nullptr;
	}

	return true;
}

bool TextureData::unload()
{
	std::lock_guard<std::mutex> loadLock(mImageLoadMutex);
	if (!isLoaded())
		return false;

	releaseVRAM();
	releaseRAM();
	return true;
}

void TextureData::releaseVRAM()
{
	std::unique_lock<std::mutex> lock(mMutex);
	if (mTextureID != 0)
	{
		Renderer::destroyTexture(mTextureID);
		mTextureID = 0;
		mMipmapped = false;
	}
}

void TextureData::releaseRAM()
{
	std::unique_lock<std::mutex> lock(mMutex);

	if (mDataRGBA != nullptr && !mIsExternalDataRGBA)
		delete[] mDataRGBA;

	mDataRGBA = 0;
}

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
