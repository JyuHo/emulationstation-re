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

void TextureData::initFromPath(const std::string& path)
{
	// Just set the path. It will be loaded later
	mPath = path;
	// Only textures with paths are reloadable
	mReloadable = true;
}

bool TextureData::initSVGFromMemory(const unsigned char* fileData, size_t length)
{
	// If already initialised then don't read again
	std::unique_lock<std::mutex> lock(mMutex);
	if (mDataRGBA || (mTextureID != 0))
		return true;

	// nsvgParse excepts a modifiable, null-terminated string
	char* copy = (char*)malloc(length + 1);
	if (copy == NULL)   // NOLINT
		return false;

	memcpy(copy, fileData, length);
	copy[length] = '\0';

	NSVGimage* svgImage = nsvgParse(copy, "px", DPI);
	free(copy);
	if (!svgImage)
	{
		LOG(LogError) << "Error parsing SVG image.";
		return false;
	}

	if (svgImage->width == 0 || svgImage->height == 0)
	{
		nsvgDelete(svgImage);
		return false;
	}

	float sourceWidth = svgImage->width;     // NOLINT
	float sourceHeight = svgImage->height;   // NOLINT

	if (mScalableMinimumSize.empty())
	{
		sourceWidth = svgImage->width;
		sourceHeight = svgImage->height;

		if (!mMaxSize.empty() && sourceWidth < mMaxSize.x() && sourceHeight < mMaxSize.y())
		{
			auto sz = ImageIO::adjustPictureSizeF(sourceWidth, sourceHeight, mMaxSize.x(), mMaxSize.y(), mMaxSize.externalZoom());
			sourceHeight = sz.y();
			sourceWidth = (sourceHeight * svgImage->width) / svgImage->height;   // FCA : Always compute width using source aspect ratio
		}
	}
	else
	{
		sourceHeight = mScalableMinimumSize.y();
		sourceWidth = (sourceHeight * svgImage->width) / svgImage->height;   // FCA : Always compute width using source aspect ratio
	}

	mScalableMinimumSize = Vector2f(sourceWidth, sourceHeight);
	mPhysicalSize = Vector2f(sourceWidth, sourceHeight);

	size_t width = (size_t)Math::round(sourceWidth);
	size_t height = (size_t)Math::round(sourceHeight);

	if (width == 0)
	{
		// auto scale width to keep aspect
		width = (size_t)Math::round(((float)height / svgImage->height) * svgImage->width);
	}
	else if (height == 0)
	{
		// auto scale height to keep aspect
		height = (size_t)Math::round(((float)width / svgImage->width) * svgImage->height);
	}

	if (!mMaxSize.empty() && (width > mMaxSize.x() || height > mMaxSize.y()))
	{
		auto imageSize = Vector2i(width, height);
		auto displaySize = Vector2i((int)Math::round(mMaxSize.x()), (int)Math::round(mMaxSize.y()));

		Vector2i sz = ImageIO::adjustPictureSize(imageSize, displaySize, mMaxSize.externalZoom());
		if (sz.x() == displaySize.x())
		{
			width = sz.x();
			height = Math::round((width * svgImage->height) / svgImage->width);
		}
		else
		{
			height = sz.y();
			width = Math::round((height * svgImage->width) / svgImage->height);
		}
	}

	// Never rasterize an SVG larger than the screen
	const size_t screenWidth = (size_t)Renderer::getScreenWidth();
	const size_t screenHeight = (size_t)Renderer::getScreenHeight();
	if (screenWidth > 0 && screenHeight > 0 && (width > screenWidth || height > screenHeight))
	{
		const double ratio = std::min((double)screenWidth / (double)width, (double)screenHeight / (double)height);
		width = std::max<size_t>(1, (size_t)Math::round((float)(width * ratio)));
		height = std::max<size_t>(1, (size_t)Math::round((float)(height * ratio)));
	}

	LOG(LogDebug) << "TextureData::initSVGFromMemory " << mPath << " rasterized at " << width << "x" << height
	              << " (intrinsic " << svgImage->width << "x" << svgImage->height << ", maxSize " << mMaxSize.x() << "x" << mMaxSize.y() << ")";

	mSize = Vector2i(width, height);

	if (width * height <= 0)
	{
		LOG(LogError) << "Error parsing SVG image size.";
		return false;
	}

	unsigned char* dataRGBA = new unsigned char[width * height * 4];

	double scale = ((float)((int)height)) / svgImage->height;
	double scaleV = ((float)((int)width)) / svgImage->width;
	if (scaleV < scale)
		scale = scaleV;

	NSVGrasterizer* rast = nsvgCreateRasterizer();
	nsvgRasterize(rast, svgImage, 0, 0, scale, dataRGBA, (int)width, (int)height, (int)width * 4);
	nsvgDeleteRasterizer(rast);
	nsvgDelete(svgImage);

	ImageIO::flipPixelsVert(dataRGBA, width, height);

	mDataRGBA = dataRGBA;

	return true;
}

bool TextureData::initImageFromMemory(const unsigned char* fileData, size_t length, int subImageIndex)
{
	if (length == 0)
		return false;

	// If already initialised then don't read again
	if (isLoaded())
		return true;

	// Don't load images greater than screen resolution
	MaxSizeInfo maxSize(Renderer::getScreenWidth(), Renderer::getScreenHeight(), false);
	if (OPTIMIZEVRAM && !mMaxSize.empty() && mMaxSize.x() < maxSize.x() && mMaxSize.y() < maxSize.y())
		maxSize = mMaxSize;

	size_t width, height;
	Vector2i size;
	Vector2i physicalSize;
	unsigned char* imageRGBA = ImageIO::loadFromMemoryRGBA32((const unsigned char*)(fileData), length, width, height, &maxSize, &physicalSize, &size, subImageIndex);

	mPhysicalSize = Vector2f(physicalSize.x(), physicalSize.y());
	mSize = size.empty() ? physicalSize : size;
	mScalable = false;

	if (imageRGBA == nullptr)
	{
		LOG(LogError) << "Could not initialize texture from memory, invalid data!  (file path: " << mPath << ", data ptr: " << (size_t)fileData << ", reported size: " << length << ")";
		return false;
	}

	return initFromRGBA(imageRGBA, width, height, false);
}

bool TextureData::initFromRGBA(unsigned char* dataRGBA, size_t width, size_t height, bool copyData)
{
	// If already initialised then don't read again
	std::unique_lock<std::mutex> lock(mMutex);

	if (mIsExternalDataRGBA)
	{
		mIsExternalDataRGBA = false;
		mDataRGBA = nullptr;
	}

	if (mDataRGBA)
		return true;

	if (copyData)
	{
		// Take a copy
		mDataRGBA = new unsigned char[width * height * 4];
		memcpy(mDataRGBA, dataRGBA, width * height * 4);
	}
	else
		mDataRGBA = dataRGBA;

	mSize = Vector2i(width, height);

	if (copyData)
		mPhysicalSize = Vector2f(mSize.x(), mSize.y());

	return true;
}

bool TextureData::updateFromExternalRGBA(unsigned char* dataRGBA, size_t width, size_t height)
{
	std::unique_lock<std::mutex> lock(mMutex);

	if (!mIsExternalDataRGBA && mDataRGBA != nullptr)
		delete[] mDataRGBA;

	const bool dimensionsChanged = mSize.x() != static_cast<int>(width) || mSize.y() != static_cast<int>(height);

	mIsExternalDataRGBA = true;
	mDataRGBA = dataRGBA;
	mSize = Vector2i(width, height);
	mPhysicalSize = Vector2f(width, height);

	if (mTextureID != 0)
	{
		if (dimensionsChanged || mMipmapped)
		{
			Renderer::destroyTexture(mTextureID);
			mTextureID = Renderer::createTexture(Renderer::Texture::RGBA, mLinear, mTile, width, height, mDataRGBA);
			mMipmapped = false;
		}
		else
			Renderer::updateTexture(mTextureID, Renderer::Texture::RGBA, 0, 0, width, height, mDataRGBA);
	}

	return true;
}

// Avoid multiple extraction in the same file at the same time
