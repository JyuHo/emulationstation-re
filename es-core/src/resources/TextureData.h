#pragma once
#ifndef ES_CORE_RESOURCES_TEXTURE_DATA_H
#define ES_CORE_RESOURCES_TEXTURE_DATA_H

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>
#include "ImageIO.h"
#include "TextureDataManager.h"

// Rasterization and VRAM policy shared by the TextureData translation units.
#define DPI 96
#define OPTIMIZEVRAM Settings::getInstance()->getBool("OptimizeVRAM")

class TextureResource;

// Decodes PDF pages when the optional PDF backend is available. The texture
// cache only calls it for files with a .pdf extension.
class IPdfHandler
{
  public:
	virtual std::string extractPdfPage(const std::string& fileName, int page, int dpi) = 0;   // the picture of the page, empty if it cannot be read
};

// Decoded pixel buffer for one image, plus the GPU texture uploaded from it.
// The manager moves instances between RAM and VRAM; the mutex protects the
// buffer because unloading can happen on the texture manager thread.
class TextureData
{
  public:
	static IPdfHandler* PdfHandler;

	TextureData(bool tile, bool linear);
	~TextureData();

	// These functions populate mDataRGBA but do not upload the texture to VRAM

	//!!!! Needs to be canonical path. Caller should check for duplicates before calling this
	void initFromPath(const std::string& path);
	bool initSVGFromMemory(const unsigned char* fileData, size_t length);
	bool initImageFromMemory(const unsigned char* fileData, size_t length, int subImageIndex = -1);
	bool initFromRGBA(unsigned char* dataRGBA, size_t width, size_t height, bool copyData = true);

	// Read the data into memory if necessary
	bool load();
	bool loadFromCbz();
	bool loadFromPdf(int pageIndex = 1);
	bool loadFromVideo();

	bool isLoaded();

	// A picture that cannot be read is asked again at every frame: it is only tried again after a while
	void delayNextTry()
	{
		mNextTry = std::chrono::steady_clock::now() + std::chrono::seconds(5);
	}
	bool isDelayed() const
	{
		return std::chrono::steady_clock::now() < mNextTry.load();
	}

	// Releases RAM and VRAM once a decode in progress is over: false if nothing was loaded
	bool unload();

	// Upload the texture to VRAM if necessary and bind. Returns true if bound ok or
	// false if either not loaded
	bool uploadAndBind();

	// Release the texture from VRAM
	void releaseVRAM();

	// Release the texture from conventional RAM
	void releaseRAM();

	// Get the amount of memory used by this texture.
	size_t getMemoryUsage(MemoryUsageType type = MemoryUsageType::Allocated);

	Vector2i getSize() const
	{
		std::unique_lock<std::mutex> lock(mMutex);
		return mSize;
	}
	Vector2f getPhysicalSize() const
	{
		std::unique_lock<std::mutex> lock(mMutex);
		return mPhysicalSize;
	}

	bool rasterizeAt(float width, float height);

	bool tiled()
	{
		return mTile;
	}

	void setMaxSize(const MaxSizeInfo& maxSize);
	bool isMaxSizeValid();

	inline const std::string& getPath()
	{
		return mPath;
	};

	bool updateFromExternalRGBA(unsigned char* dataRGBA, size_t width, size_t height);

	inline bool isRequired()
	{
		return mRequired;
	};
	void setRequired(bool value)
	{
		mRequired = value;
	};

	inline bool isDynamic()
	{
		return mDynamic;
	};
	void setDynamic(bool value)
	{
		mDynamic = value;
	};

	inline bool isReloadable()
	{
		return mReloadable;
	};

	bool isScalable()
	{
		std::unique_lock<std::mutex> lock(mMutex);
		return mScalable;
	}
	void setScalable(bool value)
	{
		std::unique_lock<std::mutex> lock(mMutex);
		mScalable = value;
	}

  private:
	bool needsMipmaps() const;   // it takes them with it on the card

	bool mRequired;

	mutable std::mutex mMutex;
	// Held while an image decodes, outside mMutex: rendering and VRAM cleanup do not wait for it
	std::mutex mImageLoadMutex;
	bool mTile;
	bool mLinear;
	std::string mPath;
	unsigned int mTextureID;
	unsigned char* mDataRGBA;
	bool mReloadable;
	bool mDynamic;
	bool mMipmapped;

	MaxSizeInfo mMaxSize;

	Vector2i mSize;
	Vector2f mPhysicalSize;

	bool mScalable;
	Vector2f mScalableMinimumSize;

	bool mIsExternalDataRGBA;
	std::atomic<std::chrono::steady_clock::time_point> mNextTry{};
};

#endif   // ES_CORE_RESOURCES_TEXTURE_DATA_H
