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
#include <memory>
#include <new>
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

// The size an SVG is drawn at: the last rasterizeAt request, else its own size grown to fit
// maxSize, keeping its aspect ratio
static Vector2f svgSourceSize(float svgWidth, float svgHeight, Vector2f scalableMinimumSize, const MaxSizeInfo& maxSize)
{
	float sourceWidth = svgWidth;
	float sourceHeight = svgHeight;

	if (!scalableMinimumSize.empty())
		sourceHeight = scalableMinimumSize.y();
	else if (!maxSize.empty() && sourceWidth < maxSize.x() && sourceHeight < maxSize.y())
		sourceHeight = ImageIO::adjustPictureSizeF(sourceWidth, sourceHeight, maxSize.x(), maxSize.y(), maxSize.externalZoom()).y();
	else
		return Vector2f(sourceWidth, sourceHeight);

	sourceWidth = (sourceHeight * svgWidth) / svgHeight;   // FCA : Always compute width using source aspect ratio
	return Vector2f(sourceWidth, sourceHeight);
}

// The pixels an SVG is rasterized to: the source size, fit in maxSize and never larger than the screen
static Vector2i svgRasterSize(float svgWidth, float svgHeight, Vector2f source, const MaxSizeInfo& maxSize)
{
	size_t width = (size_t)Math::round(source.x());
	size_t height = (size_t)Math::round(source.y());

	if (width == 0)
		width = (size_t)Math::round(((float)height / svgHeight) * svgWidth);
	else if (height == 0)
		height = (size_t)Math::round(((float)width / svgWidth) * svgHeight);

	if (!maxSize.empty() && (width > maxSize.x() || height > maxSize.y()))
	{
		auto displaySize = Vector2i((int)Math::round(maxSize.x()), (int)Math::round(maxSize.y()));
		Vector2i sz = ImageIO::adjustPictureSize(Vector2i(width, height), displaySize, maxSize.externalZoom());
		if (sz.x() == displaySize.x())
		{
			width = sz.x();
			height = Math::round((width * svgHeight) / svgWidth);
		}
		else
		{
			height = sz.y();
			width = Math::round((height * svgWidth) / svgHeight);
		}
	}

	const size_t screenWidth = (size_t)Renderer::getScreenWidth();
	const size_t screenHeight = (size_t)Renderer::getScreenHeight();
	if (screenWidth > 0 && screenHeight > 0 && (width > screenWidth || height > screenHeight))
	{
		const double ratio = std::min((double)screenWidth / (double)width, (double)screenHeight / (double)height);
		width = std::max<size_t>(1, (size_t)Math::round((float)(width * ratio)));
		height = std::max<size_t>(1, (size_t)Math::round((float)(height * ratio)));
	}

	return Vector2i((int)width, (int)height);
}

bool TextureData::initSVGFromMemory(const unsigned char* fileData, size_t length)
{
	// Parsing and rasterizing hold only the load lock: mMutex is taken to read the requested
	// sizes, then to publish the pixels
	std::lock_guard<std::mutex> imageLoadLock(mImageLoadMutex);
	if (isLoaded())
		return true;

	// nsvgParse expects a modifiable, null-terminated string
	std::unique_ptr<char[]> copy(new (std::nothrow) char[length + 1]);
	if (!copy)
		return false;

	memcpy(copy.get(), fileData, length);
	copy[length] = '\0';

	std::unique_ptr<NSVGimage, decltype(&nsvgDelete)> svgImage(nsvgParse(copy.get(), "px", DPI), nsvgDelete);
	if (!svgImage)
	{
		LOG(LogError) << "Error parsing SVG image.";
		return false;
	}

	if (svgImage->width == 0 || svgImage->height == 0)
		return false;

	Vector2f scalableMinimumSize;
	MaxSizeInfo maxSize = MaxSizeInfo::Empty;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		if (mDataRGBA || mTextureID != 0)
			return true;

		scalableMinimumSize = mScalableMinimumSize;
		maxSize = mMaxSize;
	}

	const Vector2f source = svgSourceSize(svgImage->width, svgImage->height, scalableMinimumSize, maxSize);
	const Vector2i size = svgRasterSize(svgImage->width, svgImage->height, source, maxSize);
	const size_t width = size.x();
	const size_t height = size.y();
	if (width == 0 || height == 0)
	{
		LOG(LogError) << "Error parsing SVG image size.";
		return false;
	}

	std::unique_ptr<unsigned char[]> dataRGBA(new (std::nothrow) unsigned char[width * height * 4]);
	if (!dataRGBA)
		return false;

	double scale = ((float)((int)height)) / svgImage->height;
	double scaleV = ((float)((int)width)) / svgImage->width;
	if (scaleV < scale)
		scale = scaleV;

	std::unique_ptr<NSVGrasterizer, decltype(&nsvgDeleteRasterizer)> rast(nsvgCreateRasterizer(), nsvgDeleteRasterizer);
	if (!rast)
		return false;

	nsvgRasterize(rast.get(), svgImage.get(), 0, 0, scale, dataRGBA.get(), (int)width, (int)height, (int)width * 4);
	ImageIO::flipPixelsVert(dataRGBA.get(), width, height);

	LOG(LogDebug) << "TextureData::initSVGFromMemory " << mPath << " rasterized at " << width << "x" << height
	              << " (intrinsic " << svgImage->width << "x" << svgImage->height << ", maxSize " << maxSize.x() << "x" << maxSize.y() << ")";

	std::lock_guard<std::mutex> lock(mMutex);
	if (mDataRGBA || mTextureID != 0)
		return true;

	// a newer rasterizeAt request stays for the next load
	mPhysicalSize = source;
	if (mScalableMinimumSize == scalableMinimumSize && mMaxSize.size() == maxSize.size() && mMaxSize.externalZoom() == maxSize.externalZoom())
		mScalableMinimumSize = mPhysicalSize;
	mSize = Vector2i(width, height);
	mDataRGBA = dataRGBA.release();
	return true;
}

bool TextureData::initImageFromMemory(const unsigned char* fileData, size_t length, int subImageIndex)
{
	if (length == 0)
		return false;

	// Decoding holds only the load lock, with the requested bounds read once
	std::lock_guard<std::mutex> imageLoadLock(mImageLoadMutex);

	// Don't load images greater than screen resolution
	MaxSizeInfo maxSize(Renderer::getScreenWidth(), Renderer::getScreenHeight(), false);
	{
		std::lock_guard<std::mutex> lock(mMutex);
		if (mDataRGBA || mTextureID != 0)
			return true;

		if (OPTIMIZEVRAM && !mMaxSize.empty() && mMaxSize.x() < maxSize.x() && mMaxSize.y() < maxSize.y())
			maxSize = mMaxSize;
	}

	size_t width, height;
	Vector2i size;
	Vector2i physicalSize;
	std::unique_ptr<unsigned char[]> imageRGBA(ImageIO::loadFromMemoryRGBA32((const unsigned char*)(fileData), length, width, height, &maxSize, &physicalSize, &size, subImageIndex));
	if (!imageRGBA)
	{
		LOG(LogError) << "Could not initialize texture from memory, invalid data!  (file path: " << mPath << ", data ptr: " << (size_t)fileData << ", reported size: " << length << ")";
		return false;
	}

	std::lock_guard<std::mutex> lock(mMutex);
	if (mDataRGBA || mTextureID != 0)
		return true;

	mPhysicalSize = Vector2f(physicalSize.x(), physicalSize.y());
	mSize = size.empty() ? physicalSize : size;
	mScalable = false;
	mIsExternalDataRGBA = false;
	mDataRGBA = imageRGBA.release();
	return true;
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
