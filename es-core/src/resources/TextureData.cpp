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

